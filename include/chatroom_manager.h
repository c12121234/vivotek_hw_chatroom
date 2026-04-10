/**
 * @file chatroom_manager.h
 * @brief 聊天室管理介面 — 房間生命週期與成員管理
 *
 * 純邏輯模組，不依賴 Mongoose 或 cJSON。
 * 內部使用固定大小陣列，不做動態記憶體配置。
 */

#ifndef CHATROOM_MANAGER_H
#define CHATROOM_MANAGER_H

#ifdef __cplusplus
extern "C" {
#endif

#include <stddef.h>
#include "protocol.h" /* PROTOCOL_ROOM_SIZE, PROTOCOL_USER_SIZE */

/*============================================================================
 * Constants
 *============================================================================*/

#define MAX_ROOMS             8
#define MAX_MEMBERS_PER_ROOM  8

/*============================================================================
 * Enums
 *============================================================================*/

/** chatroom 層錯誤碼（僅涵蓋房間邏輯錯誤，解析錯誤由 protocol 管理） */
typedef enum {
    CHATROOM_OK = 0,
    CHATROOM_ERR_ROOM_NOT_FOUND,     /* 指定的 Room ID 不存在 */
    CHATROOM_ERR_ROOM_FULL,          /* 房間已達 MAX_MEMBERS_PER_ROOM 上限 */
    CHATROOM_ERR_MAX_ROOMS,          /* 已達 MAX_ROOMS 上限，無法再建立 */
    CHATROOM_ERR_INVALID_NAME,       /* username 為空或超過 16 字元 */
    CHATROOM_ERR_REUSE_NAME,         /* username 與房間內已有成員重複 */
    CHATROOM_ERR_USER_NOT_IN_ROOM    /* 該 user 不在指定房間內（leave 時） */
} chatroom_result_t;

/*============================================================================
 * Structs
 *============================================================================*/

/** 單一房間 */
typedef struct {
    char room_id[PROTOCOL_ROOM_SIZE];                        /* 6 位 Room ID + '\0' */
    char members[MAX_MEMBERS_PER_ROOM][PROTOCOL_USER_SIZE];  /* 成員 username 列表 */
    int  member_count;                                       /* 目前成員數 */
} chatroom_t;

/** 全域房間管理器（單一實例） */
typedef struct {
    chatroom_t rooms[MAX_ROOMS];  /* 房間陣列 */
    int        room_count;        /* 目前房間數 */
} chatroom_manager_t;

/*============================================================================
 * Functions
 *============================================================================*/

/**
 * 初始化房間管理器，將所有狀態歸零。
 * 必須在使用其他 API 之前呼叫一次。
 *
 * @param mgr  房間管理器實例
 */
void chatroom_init(chatroom_manager_t* mgr);

/**
 * 建立新房間，內部自動產生 Room ID（timestamp 最後六位）。
 * 建立者自動加入為第一位成員。
 *
 * @param mgr          房間管理器
 * @param username     建立者名稱（1~16 字元）
 * @param room_id_out  [out] 產生的 Room ID，呼叫者提供至少 PROTOCOL_ROOM_SIZE 的 buffer
 * @return             CHATROOM_OK / CHATROOM_ERR_MAX_ROOMS / CHATROOM_ERR_INVALID_NAME
 */
chatroom_result_t chatroom_create_room(chatroom_manager_t* mgr,
                                       const char* username,
                                       char* room_id_out);

/**
 * 加入既有房間。
 *
 * @param mgr       房間管理器
 * @param room_id   欲加入的 Room ID
 * @param username  使用者名稱（1~16 字元）
 * @return          CHATROOM_OK / CHATROOM_ERR_ROOM_NOT_FOUND /
 *                  CHATROOM_ERR_ROOM_FULL / CHATROOM_ERR_INVALID_NAME /
 *                  CHATROOM_ERR_REUSE_NAME
 */
chatroom_result_t chatroom_join_room(chatroom_manager_t* mgr,
                                     const char* room_id,
                                     const char* username);

/**
 * 離開房間。若離開後房間無成員，房間自動銷毀。
 *
 * @param mgr       房間管理器
 * @param room_id   所在房間的 Room ID
 * @param username  使用者名稱
 * @return          CHATROOM_OK / CHATROOM_ERR_ROOM_NOT_FOUND /
 *                  CHATROOM_ERR_USER_NOT_IN_ROOM
 */
chatroom_result_t chatroom_leave_room(chatroom_manager_t* mgr,
                                      const char* room_id,
                                      const char* username);

/**
 * 取得指定房間的成員列表（唯讀）。
 *
 * 回傳內部陣列的 const 指標，呼叫者不可修改。
 * 指標在下次 join/leave/create 操作前保持有效。
 *
 * @param mgr        房間管理器
 * @param room_id    Room ID
 * @param count_out  [out] 成員數量
 * @return           成員 username 陣列的指標，房間不存在時回傳 NULL 且 *count_out = 0
 */
const char (*chatroom_get_members(const chatroom_manager_t* mgr,
                                  const char* room_id,
                                  int* count_out))[PROTOCOL_USER_SIZE];

#ifdef __cplusplus
}
#endif

#endif /* CHATROOM_MANAGER_H */
