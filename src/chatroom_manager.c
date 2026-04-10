#include "chatroom_manager.h"
#include <string.h>
#include <stdio.h>
#include <time.h>

/* ---- internal helpers ---- */

static int validate_username(const char* username) {
    if (username == NULL) return 0;
    size_t len = strlen(username);
    return (len >= 1 && len <= 16);
}

static chatroom_t* find_room(chatroom_manager_t* mgr, const char* room_id) {
    for (int i = 0; i < mgr->room_count; ++i) {
        if (strcmp(mgr->rooms[i].room_id, room_id) == 0) {
            return &mgr->rooms[i];
        }
    }
    return NULL;
}

static const chatroom_t* find_room_const(const chatroom_manager_t* mgr,
                                         const char* room_id) {
    for (int i = 0; i < mgr->room_count; ++i) {
        if (strcmp(mgr->rooms[i].room_id, room_id) == 0) {
            return &mgr->rooms[i];
        }
    }
    return NULL;
}

static void remove_room(chatroom_manager_t* mgr, int index) {
    mgr->rooms[index] = mgr->rooms[mgr->room_count - 1];
    --mgr->room_count;
}

/* ---- public API ---- */

void chatroom_init(chatroom_manager_t* mgr) {
    memset(mgr, 0, sizeof(*mgr));
}

chatroom_result_t chatroom_create_room(chatroom_manager_t* mgr,
                                       const char* username,
                                       char* room_id_out) {
    if (!validate_username(username))
        return CHATROOM_ERR_INVALID_NAME;

    if (mgr->room_count >= MAX_ROOMS)
        return CHATROOM_ERR_MAX_ROOMS;

    /* generate 6-digit room id from timestamp, avoid collision */
    static long last_ms = 0;
    struct timespec ts;
    timespec_get(&ts, TIME_UTC);
    long ms = ts.tv_sec * 1000 + ts.tv_nsec / 1000000;
    if (ms <= last_ms) ms = last_ms + 1;
    last_ms = ms;
    int last6 = (int)(ms % 1000000);
    snprintf(room_id_out, PROTOCOL_ROOM_SIZE, "%06d", last6);

    /* init room */
    chatroom_t* room = &mgr->rooms[mgr->room_count];
    memset(room, 0, sizeof(*room));
    snprintf(room->room_id, PROTOCOL_ROOM_SIZE, "%s", room_id_out);

    /* creator auto-joins as first member */
    snprintf(room->members[0], PROTOCOL_USER_SIZE, "%s", username);
    room->member_count = 1;

    ++mgr->room_count;
    return CHATROOM_OK;
}

chatroom_result_t chatroom_join_room(chatroom_manager_t* mgr,
                                     const char* room_id,
                                     const char* username) {
    if (!validate_username(username))
        return CHATROOM_ERR_INVALID_NAME;

    chatroom_t* room = find_room(mgr, room_id);
    if (room == NULL)
        return CHATROOM_ERR_ROOM_NOT_FOUND;

    /* check duplicate username */
    for (int i = 0; i < room->member_count; ++i) {
        if (strcmp(room->members[i], username) == 0)
            return CHATROOM_ERR_REUSE_NAME;
    }

    if (room->member_count >= MAX_MEMBERS_PER_ROOM)
        return CHATROOM_ERR_ROOM_FULL;

    snprintf(room->members[room->member_count], PROTOCOL_USER_SIZE,
             "%s", username);
    ++room->member_count;
    return CHATROOM_OK;
}

chatroom_result_t chatroom_leave_room(chatroom_manager_t* mgr,
                                      const char* room_id,
                                      const char* username) {
    chatroom_t* room = find_room(mgr, room_id);
    if (room == NULL)
        return CHATROOM_ERR_ROOM_NOT_FOUND;

    /* find member */
    int found = -1;
    for (int i = 0; i < room->member_count; ++i) {
        if (strcmp(room->members[i], username) == 0) {
            found = i;
            break;
        }
    }
    if (found < 0)
        return CHATROOM_ERR_USER_NOT_IN_ROOM;

    /* swap-remove member */
    room->members[found][0] = '\0';
    if (found < room->member_count - 1) {
        memcpy(room->members[found],
               room->members[room->member_count - 1],
               PROTOCOL_USER_SIZE);
        room->members[room->member_count - 1][0] = '\0';
    }
    --room->member_count;

    /* destroy room if empty */
    if (room->member_count == 0) {
        int index = (int)(room - mgr->rooms);
        remove_room(mgr, index);
    }

    return CHATROOM_OK;
}

const char (*chatroom_get_members(const chatroom_manager_t* mgr,
                                  const char* room_id,
                                  int* count_out))[PROTOCOL_USER_SIZE] {
    const chatroom_t* room = find_room_const(mgr, room_id);
    if (room == NULL) {
        *count_out = 0;
        return NULL;
    }
    *count_out = room->member_count;
    return (const char (*)[PROTOCOL_USER_SIZE])room->members;
}
