#include "protocol.h"
#include "cJSON.h"
#include <string.h>
#include <stdio.h>
#include <stdlib.h>

/* ---- string ↔ enum lookup tables ---- */

static const char* type_strings[] = {
    "msg",          /* MSG_TYPE_MSG          */
    "room_create",  /* MSG_TYPE_ROOM_CREATE  */
    "room_join",    /* MSG_TYPE_ROOM_JOIN    */
    "room_leave",   /* MSG_TYPE_ROOM_LEAVE   */
    "keep_alive",   /* MSG_TYPE_KEEP_ALIVE   */
    "error"         /* MSG_TYPE_ERROR        */
};
static const int type_count = sizeof(type_strings) / sizeof(type_strings[0]);

static const char* status_strings[] = {
    "create_req",               /* MSG_STATUS_CREATE_REQ              */
    "create_ok",                /* MSG_STATUS_CREATE_OK               */
    "create_fail",              /* MSG_STATUS_CREATE_FAIL             */
    "create_fail_invalid_name", /* MSG_STATUS_CREATE_FAIL_INVALID_NAME*/
    "join_req",                 /* MSG_STATUS_JOIN_REQ                */
    "join_ok",                  /* MSG_STATUS_JOIN_OK                 */
    "join_fail",                /* MSG_STATUS_JOIN_FAIL               */
    "join_fail_invalid_name",   /* MSG_STATUS_JOIN_FAIL_INVALID_NAME  */
    "join_fail_reuse_name",     /* MSG_STATUS_JOIN_FAIL_REUSE_NAME    */
    "user_leave",               /* MSG_STATUS_USER_LEAVE              */
    "timeout_leave",            /* MSG_STATUS_TIMEOUT_LEAVE           */
    "ping",                     /* MSG_STATUS_PING                    */
    "pong",                     /* MSG_STATUS_PONG                    */
    "invalid_json",             /* MSG_STATUS_INVALID_JSON            */
    "unknown_type"              /* MSG_STATUS_UNKNOWN_TYPE            */
};
static const int status_count = sizeof(status_strings) / sizeof(status_strings[0]);

/* ---- helpers ---- */

static int type_from_string(const char* s, msg_type_t* out) {
    for (int i = 0; i < type_count; ++i) {
        if (strcmp(s, type_strings[i]) == 0) {
            *out = (msg_type_t)i;
            return 1;
        }
    }
    return 0;
}

static int status_from_string(const char* s, msg_status_t* out) {
    for (int i = 0; i < status_count; ++i) {
        if (strcmp(s, status_strings[i]) == 0) {
            *out = (msg_status_t)i;
            return 1;
        }
    }
    return 0;
}

/**
 * Validate that the parsed type is a Client→Server type
 * and that the value field matches expected status for that type.
 */
static protocol_result_t validate_client_msg(const protocol_msg_t* msg,
                                             const char* value_str) {
    switch (msg->type) {
    case MSG_TYPE_ROOM_CREATE:
        if (msg->payload.status != MSG_STATUS_CREATE_REQ)
            return PROTOCOL_ERR_UNKNOWN_STATUS;
        break;
    case MSG_TYPE_ROOM_JOIN:
        if (msg->payload.status != MSG_STATUS_JOIN_REQ)
            return PROTOCOL_ERR_UNKNOWN_STATUS;
        break;
    case MSG_TYPE_KEEP_ALIVE:
        if (msg->payload.status != MSG_STATUS_PING)
            return PROTOCOL_ERR_UNKNOWN_STATUS;
        break;
    case MSG_TYPE_MSG:
        /* value is free text, already stored in payload.text */
        (void)value_str;
        break;
    case MSG_TYPE_ROOM_LEAVE: /* fall through — server-only types */
    case MSG_TYPE_ERROR:
        return PROTOCOL_ERR_UNKNOWN_TYPE;
    default:
        return PROTOCOL_ERR_UNKNOWN_TYPE;
    }
    return PROTOCOL_OK;
}

/* ---- public API ---- */

protocol_result_t protocol_parse_client_msg(const char* json, size_t len,
                                            protocol_msg_t* out) {
    if (json == NULL || len == 0)
        return PROTOCOL_ERR_NULL_INPUT;

    /* cJSON_Parse needs null-terminated string; copy if needed */
    char stack_buf[512];
    char* buf = stack_buf;
    if (len >= sizeof(stack_buf)) {
        buf = (char*)malloc(len + 1);
        if (buf == NULL)
            return PROTOCOL_ERR_INVALID_JSON;
    }
    memcpy(buf, json, len);
    buf[len] = '\0';

    cJSON* root = cJSON_Parse(buf);
    if (buf != stack_buf) free(buf);

    if (root == NULL)
        return PROTOCOL_ERR_INVALID_JSON;

    /* extract 4 fields */
    cJSON* j_type  = cJSON_GetObjectItem(root, "type");
    cJSON* j_room  = cJSON_GetObjectItem(root, "room");
    cJSON* j_user  = cJSON_GetObjectItem(root, "user");
    cJSON* j_value = cJSON_GetObjectItem(root, "value");

    if (j_type == NULL || j_room == NULL ||
        j_user == NULL || j_value == NULL) {
        cJSON_Delete(root);
        return PROTOCOL_ERR_MISSING_FIELD;
    }

    if (!cJSON_IsString(j_type) || !cJSON_IsString(j_room) ||
        !cJSON_IsString(j_user) || !cJSON_IsString(j_value)) {
        cJSON_Delete(root);
        return PROTOCOL_ERR_WRONG_TYPE;
    }

    const char* type_str  = j_type->valuestring;
    const char* room_str  = j_room->valuestring;
    const char* user_str  = j_user->valuestring;
    const char* value_str = j_value->valuestring;

    /* parse type */
    msg_type_t msg_type;
    if (!type_from_string(type_str, &msg_type)) {
        cJSON_Delete(root);
        return PROTOCOL_ERR_UNKNOWN_TYPE;
    }

    /* fill output struct */
    memset(out, 0, sizeof(*out));
    out->type = msg_type;
    snprintf(out->room, PROTOCOL_ROOM_SIZE, "%s", room_str);
    snprintf(out->user, PROTOCOL_USER_SIZE, "%s", user_str);

    /* parse value: status enum or free text */
    if (msg_type == MSG_TYPE_MSG) {
        if (strlen(value_str) > 64) {
            cJSON_Delete(root);
            return PROTOCOL_ERR_TEXT_TOO_LONG;
        }
        snprintf(out->payload.text, PROTOCOL_TEXT_SIZE, "%s", value_str);
    } else {
        msg_status_t status;
        if (!status_from_string(value_str, &status)) {
            cJSON_Delete(root);
            return PROTOCOL_ERR_UNKNOWN_STATUS;
        }
        out->payload.status = status;
    }

    /* validate client→server constraints */
    protocol_result_t rc = validate_client_msg(out, value_str);
    cJSON_Delete(root);
    return rc;
}

protocol_result_t protocol_build_response(const protocol_msg_t* msg,
                                          char* out, size_t out_len) {
    cJSON* root = cJSON_CreateObject();
    if (root == NULL)
        return PROTOCOL_ERR_BUILD_FAIL;

    /* type */
    if ((int)msg->type < 0 || (int)msg->type >= type_count) {
        cJSON_Delete(root);
        return PROTOCOL_ERR_BUILD_FAIL;
    }
    cJSON_AddStringToObject(root, "type", type_strings[msg->type]);
    cJSON_AddStringToObject(root, "room", msg->room);
    cJSON_AddStringToObject(root, "user", msg->user);

    /* value */
    if (msg->type == MSG_TYPE_MSG) {
        cJSON_AddStringToObject(root, "value", msg->payload.text);
    } else {
        if ((int)msg->payload.status < 0 ||
            (int)msg->payload.status >= status_count) {
            cJSON_Delete(root);
            return PROTOCOL_ERR_BUILD_FAIL;
        }
        cJSON_AddStringToObject(root, "value",
                                status_strings[msg->payload.status]);
    }

    char* json_str = cJSON_PrintUnformatted(root);
    cJSON_Delete(root);

    if (json_str == NULL)
        return PROTOCOL_ERR_BUILD_FAIL;

    size_t json_len = strlen(json_str);
    if (json_len >= out_len) {
        cJSON_free(json_str);
        return PROTOCOL_ERR_BUILD_FAIL;
    }

    memcpy(out, json_str, json_len + 1);
    cJSON_free(json_str);
    return PROTOCOL_OK;
}
