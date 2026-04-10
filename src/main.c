#include <stdio.h>
#include <string.h>
#include <stdlib.h>
#include "mongoose.h"
#include "protocol.h"
#include "chatroom_manager.h"

#define LISTEN_URL   "http://0.0.0.0:8080"
#define WEB_ROOT     "web/"
#define POLL_MS      50
#define KEEPALIVE_TIMEOUT_MS  60000  /* 60s no ping → kick */

/* per-connection data, attached to c->fn_data */
typedef struct {
    char username[PROTOCOL_USER_SIZE];
    char room_id[PROTOCOL_ROOM_SIZE];
    double last_ping;  /* mg_millis() timestamp of last keep_alive */
} client_data_t;

static chatroom_manager_t g_mgr;

/* ---- helpers ---- */

static double now_ms(void) {
    return (double)mg_millis();
}

static client_data_t* get_client(struct mg_connection* c) {
    return (client_data_t*)c->fn_data;
}

static void send_json(struct mg_connection* c, const protocol_msg_t* msg) {
    char buf[512];
    if (protocol_build_response(msg, buf, sizeof(buf)) == PROTOCOL_OK) {
        mg_ws_send(c, buf, strlen(buf), WEBSOCKET_OP_TEXT);
    }
}

static void send_error(struct mg_connection* c, msg_status_t status) {
    protocol_msg_t resp;
    memset(&resp, 0, sizeof(resp));
    resp.type = MSG_TYPE_ERROR;
    resp.payload.status = status;
    send_json(c, &resp);
}

/* broadcast msg to all websocket connections in the given room */
static void broadcast_room(struct mg_mgr* mgr, const char* room_id,
                           const protocol_msg_t* msg) {
    char buf[512];
    if (protocol_build_response(msg, buf, sizeof(buf)) != PROTOCOL_OK)
        return;
    size_t len = strlen(buf);

    for (struct mg_connection* t = mgr->conns; t != NULL; t = t->next) {
        if (!t->is_websocket) continue;
        client_data_t* cd = get_client(t);
        if (cd == NULL) continue;
        if (strcmp(cd->room_id, room_id) == 0) {
            mg_ws_send(t, buf, len, WEBSOCKET_OP_TEXT);
        }
    }
}

/* ---- message handlers ---- */

static void handle_room_create(struct mg_connection* c, const protocol_msg_t* req) {
    client_data_t* cd = get_client(c);
    protocol_msg_t resp;
    memset(&resp, 0, sizeof(resp));
    resp.type = MSG_TYPE_ROOM_CREATE;
    snprintf(resp.user, PROTOCOL_USER_SIZE, "%s", req->user);

    char room_id[PROTOCOL_ROOM_SIZE];
    chatroom_result_t rc = chatroom_create_room(&g_mgr, req->user, room_id);

    if (rc == CHATROOM_OK) {
        snprintf(resp.room, PROTOCOL_ROOM_SIZE, "%s", room_id);
        resp.payload.status = MSG_STATUS_CREATE_OK;
        /* bind connection to room */
        snprintf(cd->username, PROTOCOL_USER_SIZE, "%s", req->user);
        snprintf(cd->room_id, PROTOCOL_ROOM_SIZE, "%s", room_id);
    } else if (rc == CHATROOM_ERR_INVALID_NAME) {
        resp.payload.status = MSG_STATUS_CREATE_FAIL_INVALID_NAME;
    } else {
        resp.payload.status = MSG_STATUS_CREATE_FAIL;
    }
    send_json(c, &resp);
}

static void handle_room_join(struct mg_connection* c, const protocol_msg_t* req) {
    client_data_t* cd = get_client(c);
    protocol_msg_t resp;
    memset(&resp, 0, sizeof(resp));
    resp.type = MSG_TYPE_ROOM_JOIN;
    snprintf(resp.room, PROTOCOL_ROOM_SIZE, "%s", req->room);
    snprintf(resp.user, PROTOCOL_USER_SIZE, "%s", req->user);

    chatroom_result_t rc = chatroom_join_room(&g_mgr, req->room, req->user);

    if (rc == CHATROOM_OK) {
        resp.payload.status = MSG_STATUS_JOIN_OK;
        /* bind connection to room */
        snprintf(cd->username, PROTOCOL_USER_SIZE, "%s", req->user);
        snprintf(cd->room_id, PROTOCOL_ROOM_SIZE, "%s", req->room);
        /* broadcast join to everyone in room (including joiner) */
        broadcast_room(c->mgr, req->room, &resp);
        return;  /* already sent via broadcast */
    } else if (rc == CHATROOM_ERR_ROOM_NOT_FOUND) {
        resp.payload.status = MSG_STATUS_JOIN_FAIL;
    } else if (rc == CHATROOM_ERR_INVALID_NAME) {
        resp.payload.status = MSG_STATUS_JOIN_FAIL_INVALID_NAME;
    } else if (rc == CHATROOM_ERR_REUSE_NAME) {
        resp.payload.status = MSG_STATUS_JOIN_FAIL_REUSE_NAME;
    } else {
        resp.payload.status = MSG_STATUS_JOIN_FAIL;
    }
    send_json(c, &resp);
}

static void handle_msg(struct mg_connection* c, const protocol_msg_t* req) {
    client_data_t* cd = get_client(c);
    if (cd == NULL || cd->room_id[0] == '\0') return;

    protocol_msg_t resp;
    memset(&resp, 0, sizeof(resp));
    resp.type = MSG_TYPE_MSG;
    snprintf(resp.room, PROTOCOL_ROOM_SIZE, "%s", cd->room_id);
    snprintf(resp.user, PROTOCOL_USER_SIZE, "%s", cd->username);
    snprintf(resp.payload.text, PROTOCOL_TEXT_SIZE, "%s", req->payload.text);

    broadcast_room(c->mgr, cd->room_id, &resp);
}

static void handle_keep_alive(struct mg_connection* c) {
    client_data_t* cd = get_client(c);
    if (cd != NULL) cd->last_ping = now_ms();

    protocol_msg_t resp;
    memset(&resp, 0, sizeof(resp));
    resp.type = MSG_TYPE_KEEP_ALIVE;
    resp.payload.status = MSG_STATUS_PONG;
    send_json(c, &resp);
}

/* clean up when connection closes */
static void handle_close(struct mg_connection* c) {
    client_data_t* cd = get_client(c);
    if (cd == NULL) return;

    if (cd->room_id[0] != '\0' && cd->username[0] != '\0') {
        chatroom_leave_room(&g_mgr, cd->room_id, cd->username);

        /* broadcast leave to remaining members */
        protocol_msg_t resp;
        memset(&resp, 0, sizeof(resp));
        resp.type = MSG_TYPE_ROOM_LEAVE;
        snprintf(resp.room, PROTOCOL_ROOM_SIZE, "%s", cd->room_id);
        snprintf(resp.user, PROTOCOL_USER_SIZE, "%s", cd->username);
        resp.payload.status = MSG_STATUS_USER_LEAVE;
        broadcast_room(c->mgr, cd->room_id, &resp);
    }

    free(cd);
    c->fn_data = NULL;
}

/* check keep_alive timeout on every poll */
static void check_timeout(struct mg_mgr* mgr) {
    double now = now_ms();
    for (struct mg_connection* c = mgr->conns; c != NULL; c = c->next) {
        if (!c->is_websocket) continue;
        client_data_t* cd = get_client(c);
        if (cd == NULL) continue;
        if (cd->last_ping > 0 &&
            (now - cd->last_ping) > KEEPALIVE_TIMEOUT_MS) {
            /* timeout: broadcast leave and close */
            if (cd->room_id[0] != '\0' && cd->username[0] != '\0') {
                chatroom_leave_room(&g_mgr, cd->room_id, cd->username);

                protocol_msg_t resp;
                memset(&resp, 0, sizeof(resp));
                resp.type = MSG_TYPE_ROOM_LEAVE;
                snprintf(resp.room, PROTOCOL_ROOM_SIZE, "%s", cd->room_id);
                snprintf(resp.user, PROTOCOL_USER_SIZE, "%s", cd->username);
                resp.payload.status = MSG_STATUS_TIMEOUT_LEAVE;
                broadcast_room(mgr, cd->room_id, &resp);

                cd->room_id[0] = '\0';  /* prevent double leave in handle_close */
            }
            c->is_closing = 1;
        }
    }
}

/* ---- Mongoose event handler ---- */

static void event_handler(struct mg_connection* c, int ev, void* ev_data) {
    if (ev == MG_EV_HTTP_MSG) {
        struct mg_http_message* hm = (struct mg_http_message*)ev_data;
        if (mg_match(hm->uri, mg_str("/ws"), NULL)) {
            mg_ws_upgrade(c, hm, NULL);
        } else {
            struct mg_http_serve_opts opts = { .root_dir = WEB_ROOT };
            mg_http_serve_dir(c, hm, &opts);
        }

    } else if (ev == MG_EV_WS_OPEN) {
        client_data_t* cd = (client_data_t*)calloc(1, sizeof(client_data_t));
        if (cd != NULL) cd->last_ping = now_ms();
        c->fn_data = cd;

    } else if (ev == MG_EV_WS_MSG) {
        struct mg_ws_message* wm = (struct mg_ws_message*)ev_data;

        protocol_msg_t req;
        protocol_result_t rc = protocol_parse_client_msg(
            wm->data.buf, wm->data.len, &req);

        if (rc == PROTOCOL_ERR_INVALID_JSON || rc == PROTOCOL_ERR_MISSING_FIELD ||
            rc == PROTOCOL_ERR_WRONG_TYPE || rc == PROTOCOL_ERR_NULL_INPUT) {
            send_error(c, MSG_STATUS_INVALID_JSON);
            return;
        }
        if (rc == PROTOCOL_ERR_UNKNOWN_TYPE || rc == PROTOCOL_ERR_UNKNOWN_STATUS) {
            send_error(c, MSG_STATUS_UNKNOWN_TYPE);
            return;
        }
        if (rc != PROTOCOL_OK) {
            send_error(c, MSG_STATUS_INVALID_JSON);
            return;
        }

        switch (req.type) {
        case MSG_TYPE_ROOM_CREATE: handle_room_create(c, &req); break;
        case MSG_TYPE_ROOM_JOIN:   handle_room_join(c, &req);   break;
        case MSG_TYPE_MSG:         handle_msg(c, &req);         break;
        case MSG_TYPE_KEEP_ALIVE:  handle_keep_alive(c);        break;
        default: send_error(c, MSG_STATUS_UNKNOWN_TYPE);        break;
        }

    } else if (ev == MG_EV_CLOSE) {
        if (c->is_websocket) handle_close(c);

    } else if (ev == MG_EV_POLL) {
        check_timeout(c->mgr);
    }
}

/* ---- main ---- */

int main(void) {
    chatroom_init(&g_mgr);

    struct mg_mgr mgr;
    mg_mgr_init(&mgr);

    printf("Starting server on %s\n", LISTEN_URL);
    mg_http_listen(&mgr, LISTEN_URL, event_handler, NULL);

    for (;;) {
        mg_mgr_poll(&mgr, POLL_MS);
    }

    mg_mgr_free(&mgr);
    return 0;
}
