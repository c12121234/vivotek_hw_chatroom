/**
 * @file protocol.h
 * @brief WebSocket JSON 訊息編解碼介面
 *
 * 負責 Client/Server 雙向 JSON 訊息的解析與組裝。
 * 內部使用 cJSON，但不對外暴露 cJSON 依賴。
 * 詳細協定規範請參考 PROTOCOL.md。
 */

#ifndef PROTOCOL_H
#define PROTOCOL_H

#ifdef __cplusplus
extern "C" {
#endif

#include <stddef.h>

/*============================================================================
 * Constants
 *============================================================================*/

#define PROTOCOL_ROOM_SIZE   8    /* 6 位 Room ID + '\0'，對齊到 8 */
#define PROTOCOL_USER_SIZE   17   /* 16 字元 username + '\0' */
#define PROTOCOL_TEXT_SIZE   65   /* 64 字元聊天文字 + '\0' */

/*============================================================================
 * Enums
 *============================================================================*/

/** 訊息類型，對應 JSON "type" 欄位 */
typedef enum {
    MSG_TYPE_MSG = 0,        /* 聊天訊息 */
    MSG_TYPE_ROOM_CREATE,    /* 建立聊天室 */
    MSG_TYPE_ROOM_JOIN,      /* 加入聊天室 */
    MSG_TYPE_ROOM_LEAVE,     /* 離開聊天室（僅 Server→Client） */
    MSG_TYPE_KEEP_ALIVE,     /* 心跳 */
    MSG_TYPE_ERROR           /* 通用錯誤（僅 Server→Client） */
} msg_type_t;

/** 訊息狀態碼，對應 JSON "value" 欄位（type != MSG 時使用） */
typedef enum {
    /* room_create */
    MSG_STATUS_CREATE_REQ = 0,
    MSG_STATUS_CREATE_OK,
    MSG_STATUS_CREATE_FAIL,
    MSG_STATUS_CREATE_FAIL_INVALID_NAME,

    /* room_join */
    MSG_STATUS_JOIN_REQ,
    MSG_STATUS_JOIN_OK,
    MSG_STATUS_JOIN_FAIL,
    MSG_STATUS_JOIN_FAIL_INVALID_NAME,
    MSG_STATUS_JOIN_FAIL_REUSE_NAME,

    /* room_leave */
    MSG_STATUS_USER_LEAVE,
    MSG_STATUS_TIMEOUT_LEAVE,

    /* keep_alive */
    MSG_STATUS_PING,
    MSG_STATUS_PONG,

    /* error */
    MSG_STATUS_INVALID_JSON,
    MSG_STATUS_UNKNOWN_TYPE
} msg_status_t;

/**
 * protocol 層錯誤碼（僅涵蓋解析錯誤，chatroom 邏輯錯誤由 chatroom_manager 管理）。
 *
 * parse 函式只接受 Client→Server 方向的合法組合：
 *
 *   | type          | 合法 value   |
 *   |---------------|--------------|
 *   | room_create   | create_req   |
 *   | room_join     | join_req     |
 *   | msg           | （任意文字） |
 *   | keep_alive    | ping         |
 *
 * 其餘 type（room_leave / error）或不匹配的 type-value 組合
 * 一律視為違反協定，回傳 PROTOCOL_ERR_UNKNOWN_STATUS。
 */
typedef enum {
    PROTOCOL_OK = 0,              /* 解析成功 */
    PROTOCOL_ERR_NULL_INPUT,      /* 輸入指標為 NULL 或長度為 0 */
    PROTOCOL_ERR_INVALID_JSON,    /* 無法解析為合法 JSON */
    PROTOCOL_ERR_MISSING_FIELD,   /* 缺少必要欄位（type/room/user/value） */
    PROTOCOL_ERR_WRONG_TYPE,      /* 欄位型別不是 string */
    PROTOCOL_ERR_UNKNOWN_TYPE,    /* type 欄位值不在已知 Client→Server 類型中 */
    PROTOCOL_ERR_UNKNOWN_STATUS,  /* type-value 組合不符合協定規範 */
    PROTOCOL_ERR_TEXT_TOO_LONG,   /* 聊天文字超過 64 字元 */
    PROTOCOL_ERR_BUILD_FAIL       /* 組裝 JSON 失敗（記憶體不足等） */
} protocol_result_t;

/*============================================================================
 * Structs
 *============================================================================*/

/** value 欄位的 union：依 msg_type_t 決定使用哪個成員 */
typedef union {
    msg_status_t status;              /* type != MSG_TYPE_MSG 時使用 */
    char text[PROTOCOL_TEXT_SIZE];    /* type == MSG_TYPE_MSG 時使用 */
} msg_payload_t;

/**
 * 解析後的訊息結構，對應 PROTOCOL.md 的四欄位 JSON。
 *
 * 使用方式：
 *   - 先檢查 type
 *   - type == MSG_TYPE_MSG  → 讀 payload.text
 *   - type != MSG_TYPE_MSG  → 讀 payload.status
 */
typedef struct {
    msg_type_t   type;
    char         room[PROTOCOL_ROOM_SIZE];
    char         user[PROTOCOL_USER_SIZE];
    msg_payload_t payload;
} protocol_msg_t;

/*============================================================================
 * Functions
 *============================================================================*/

/**
 * 解析 Client→Server 方向的 JSON 字串為 protocol_msg_t。
 *
 * 僅接受 Client 合法送出的 type：room_create / room_join / msg / keep_alive。
 * Server-only type（room_leave / error）會被拒絕為 PROTOCOL_ERR_UNKNOWN_TYPE。
 * type 與 value 的組合不匹配時回傳 PROTOCOL_ERR_UNKNOWN_STATUS。
 *
 * @param json     JSON 字串（不要求 null-terminated，以 len 為準）
 * @param len      JSON 字串長度（bytes）
 * @param out      [out] 解析結果，成功時填入；失敗時內容未定義
 * @return         PROTOCOL_OK 表示成功，其餘為錯誤碼
 *
 * @note 呼叫者負責提供 out 的記憶體（stack 或 heap 皆可）。
 */
protocol_result_t protocol_parse_client_msg(const char* json, size_t len,
                                            protocol_msg_t* out);

/**
 * 將 protocol_msg_t 組裝為 JSON 字串，寫入呼叫者提供的 buffer。
 *
 * @param msg      要組裝的訊息
 * @param out      [out] 輸出 buffer，寫入 null-terminated JSON 字串
 * @param out_len  buffer 大小（bytes），建議至少 256
 * @return         PROTOCOL_OK 表示成功，PROTOCOL_ERR_BUILD_FAIL 表示失敗
 *
 * @note 呼叫者負責 out buffer 的分配與釋放。
 */
protocol_result_t protocol_build_response(const protocol_msg_t* msg,
                                          char* out, size_t out_len);

#ifdef __cplusplus
}
#endif

#endif /* PROTOCOL_H */
