# 開發筆記 — cJSON & Mongoose API 速查

> 僅列出本專案會用到的 API，完整文件請參考 `third_party/cJSON.h` 與 `third_party/mongoose.h`。

---

## 1. cJSON (v1.7.19)

### 1.1 核心結構

```c
typedef struct cJSON {
    struct cJSON *next;       // 同層下一個（array / object 的 sibling）
    struct cJSON *prev;       // 同層上一個
    struct cJSON *child;      // 子節點（array / object 的第一個 child）
    int    type;              // 節點型別（cJSON_String, cJSON_Number, ...）
    char  *valuestring;       // 字串值（type == cJSON_String 時有效）
    int    valueint;          // 整數值（已棄用，用 cJSON_GetNumberValue）
    double valuedouble;       // 浮點數值
    char  *string;            // 欄位名稱（此節點作為 object member 時的 key）
} cJSON;
```

### 1.2 解析 JSON 字串

```c
// 把 JSON 字串解析成 cJSON tree，失敗回傳 NULL
cJSON *cJSON_Parse(const char *value);

// !! 用完一定要 free，包含所有錯誤路徑 !!
void cJSON_Delete(cJSON *item);
```

**典型用法（protocol.c 解析 client 訊息）**：
```c
cJSON *root = cJSON_Parse(raw_json);
if (root == NULL) {
    // 無效 JSON → 回傳 error
    return PROTOCOL_ERR_INVALID_JSON;
}

// ... 使用 root ...

cJSON_Delete(root);  // 每個 parse 都要對應一個 delete
```

### 1.3 取得欄位值

```c
// 從 object 中取出指定 key 的子節點，找不到回傳 NULL
cJSON *cJSON_GetObjectItem(const cJSON *object, const char *string);

// 型別檢查（回傳 0 或 1），傳入 NULL 安全，會回傳 0
cJSON_bool cJSON_IsString(const cJSON *item);
cJSON_bool cJSON_IsNumber(const cJSON *item);
cJSON_bool cJSON_IsObject(const cJSON *item);

// 取值的安全版本（傳入 NULL 回傳 NULL / NaN）
char  *cJSON_GetStringValue(const cJSON *item);
double cJSON_GetNumberValue(const cJSON *item);
```

**典型用法（從 JSON 取 type 欄位）**：
```c
cJSON *type_item = cJSON_GetObjectItem(root, "type");
if (!cJSON_IsString(type_item)) {
    // 缺欄位或型別錯 → 回傳 error
    cJSON_Delete(root);
    return PROTOCOL_ERR_INVALID_JSON;
}
const char *type_str = type_item->valuestring;
// 或用: const char *type_str = cJSON_GetStringValue(type_item);
```

### 1.4 建立 JSON 並輸出字串

```c
// 建立空 object {}
cJSON *cJSON_CreateObject(void);

// 在 object 中新增 string 欄位，回傳新建的子節點（失敗回傳 NULL）
cJSON *cJSON_AddStringToObject(cJSON *object, const char *name, const char *string);

// 輸出為不帶縮排的 JSON 字串（需要 cJSON_free 或 free 釋放）
char *cJSON_PrintUnformatted(const cJSON *item);

// 釋放 cJSON_Print / cJSON_PrintUnformatted 回傳的字串
void cJSON_free(void *ptr);
```

**典型用法（protocol.c 組裝 server 回應）**：
```c
cJSON *resp = cJSON_CreateObject();
cJSON_AddStringToObject(resp, "type",  "room_create");
cJSON_AddStringToObject(resp, "room",  "345678");
cJSON_AddStringToObject(resp, "user",  "alice");
cJSON_AddStringToObject(resp, "value", "create_ok");

char *json_str = cJSON_PrintUnformatted(resp);
// json_str = {"type":"room_create","room":"345678","user":"alice","value":"create_ok"}

// ... 透過 WebSocket 送出 json_str ...

cJSON_free(json_str);   // 釋放輸出字串
cJSON_Delete(resp);      // 釋放 cJSON tree
```

### 1.5 巢狀深度限制

```c
// 透過 CMakeLists.txt 的 target_compile_definitions 設定，限制巢狀深度為 4（預設 1000）
// 本專案 JSON 格式為單層 object，4 層已足夠
target_compile_definitions(cjson PRIVATE CJSON_NESTING_LIMIT=4)
```

---

## 2. Mongoose (v7.21)

### 2.1 核心結構

```c
struct mg_mgr {
    struct mg_connection *conns;  // 所有 active connection 的 linked list
    struct mg_timer *timers;      // 計時器 linked list
    void *userdata;               // 自訂指標，可存全域狀態
    // ...
};

struct mg_connection {
    struct mg_connection *next;   // linked list 下一個
    struct mg_mgr *mgr;          // 所屬 manager
    unsigned long id;             // 連線唯一 ID（自動遞增）
    void *fn_data;                // event handler 的自訂參數
    char data[MG_DATA_SIZE];      // 可存少量自訂資料（預設 32 bytes）
    unsigned is_websocket : 1;    // 是否為 WebSocket 連線
    unsigned is_closing : 1;      // 正在關閉
    // ...
};

struct mg_str {
    const char *buf;  // 指向字串（不一定以 \0 結尾！）
    size_t len;        // 字串長度
};

struct mg_ws_message {
    struct mg_str data;  // WebSocket 訊息內容
    uint8_t flags;       // 訊息 flags
};
```

> **注意**：`mg_str.buf` 不保證 null-terminated！處理時必須搭配 `mg_str.len` 或手動複製加 `\0`。

### 2.2 Event Loop（main.c 骨架）

```c
void mg_mgr_init(struct mg_mgr *mgr);     // 初始化 manager
void mg_mgr_free(struct mg_mgr *mgr);     // 釋放所有資源
void mg_mgr_poll(struct mg_mgr *mgr, int timeout_ms);  // 跑一次 event loop
```

**典型用法（main.c）**：
```c
struct mg_mgr mgr;
mg_mgr_init(&mgr);

// 啟動 HTTP + WebSocket listener
mg_http_listen(&mgr, "http://0.0.0.0:8080", event_handler, NULL);

// 主迴圈
for (;;) {
    mg_mgr_poll(&mgr, 50);  // 每 50ms 輪詢一次
}

mg_mgr_free(&mgr);
```

### 2.3 事件類型（本專案會用到的）

```c
enum {
    MG_EV_OPEN,      // 連線建立              ev_data: NULL
    MG_EV_POLL,      // 每次 mg_mgr_poll 觸發  ev_data: uint64_t *uptime_millis
    MG_EV_CLOSE,     // 連線關閉              ev_data: NULL
    MG_EV_HTTP_MSG,  // 收到完整 HTTP 請求     ev_data: struct mg_http_message *
    MG_EV_WS_OPEN,   // WebSocket 握手完成     ev_data: struct mg_http_message *
    MG_EV_WS_MSG,    // 收到 WebSocket 訊息    ev_data: struct mg_ws_message *
    MG_EV_WS_CTL,    // WebSocket 控制幀       ev_data: struct mg_ws_message *
};
```

### 2.4 Event Handler 寫法

```c
static void event_handler(struct mg_connection *c, int ev, void *ev_data) {
    if (ev == MG_EV_HTTP_MSG) {
        struct mg_http_message *hm = (struct mg_http_message *) ev_data;

        if (mg_match(hm->uri, mg_str("/ws"), NULL)) {
            // 將 HTTP 連線升級為 WebSocket
            mg_ws_upgrade(c, hm, NULL);
        } else {
            // 靜態檔案服務
            struct mg_http_serve_opts opts = { .root_dir = "web/" };
            mg_http_serve_dir(c, hm, &opts);
        }

    } else if (ev == MG_EV_WS_OPEN) {
        // WebSocket 握手完成，可初始化 client_data
        // c->fn_data 可在此設定

    } else if (ev == MG_EV_WS_MSG) {
        struct mg_ws_message *wm = (struct mg_ws_message *) ev_data;
        // wm->data.buf = 訊息內容（不一定 null-terminated）
        // wm->data.len = 訊息長度
        // → 交給 protocol 解析 → 呼叫 chatroom_manager → 廣播回應

    } else if (ev == MG_EV_CLOSE) {
        // 連線關閉 → leave_room + 廣播 room_leave

    } else if (ev == MG_EV_POLL) {
        // 每次 poll 觸發 → 可檢查 keep_alive timeout
    }
}
```

### 2.5 HTTP 靜態檔服務

```c
struct mg_http_serve_opts {
    const char *root_dir;       // 靜態檔根目錄，例如 "web/"
    const char *ssi_pattern;    // SSI pattern（不需要填 NULL）
    const char *extra_headers;  // 額外 response headers
    const char *mime_types;     // 額外 MIME types
    const char *page404;        // 自訂 404 頁面路徑
};

// 將 HTTP 請求導向靜態目錄
void mg_http_serve_dir(struct mg_connection *c,
                       struct mg_http_message *hm,
                       const struct mg_http_serve_opts *opts);
```

### 2.6 WebSocket 操作

```c
// 將 HTTP 連線升級為 WebSocket（在 MG_EV_HTTP_MSG 中呼叫）
void mg_ws_upgrade(struct mg_connection *c,
                   struct mg_http_message *hm,
                   const char *fmt, ...);  // 額外 headers，不需要填 NULL

// 發送 WebSocket 訊息
// op: WEBSOCKET_OP_TEXT (0x01) 或 WEBSOCKET_OP_BINARY (0x02)
size_t mg_ws_send(struct mg_connection *c, const void *buf, size_t len, int op);

// 用 printf 格式發送 WebSocket 訊息
size_t mg_ws_printf(struct mg_connection *c, int op, const char *fmt, ...);
```

**典型用法（廣播給同房間所有人）**：
```c
// 遍歷所有連線
for (struct mg_connection *t = c->mgr->conns; t != NULL; t = t->next) {
    if (t->is_websocket && /* t 在同一房間 */) {
        mg_ws_send(t, json_str, strlen(json_str), WEBSOCKET_OP_TEXT);
    }
}
```

### 2.7 字串比對

```c
// 建立 mg_str
struct mg_str mg_str(const char *s);               // 從 C 字串建立
struct mg_str mg_str_n(const char *s, size_t n);    // 指定長度

// 比對（支援 glob pattern）
bool mg_match(struct mg_str str, struct mg_str pattern, struct mg_str *caps);

// 比對兩個 mg_str 是否相同
int mg_strcmp(const struct mg_str str1, const struct mg_str str2);
```

### 2.8 計時器

```c
// 新增計時器（回傳 timer 指標）
// flags: MG_TIMER_REPEAT (重複) | MG_TIMER_RUN_NOW (立即執行一次)
struct mg_timer *mg_timer_add(struct mg_mgr *mgr,
                              uint64_t milliseconds,
                              unsigned flags,
                              void (*fn)(void *),
                              void *fn_data);

#define MG_TIMER_REPEAT  1
#define MG_TIMER_RUN_NOW 2
```

> 計時器可用於定期檢查 keep_alive timeout，替代在 `MG_EV_POLL` 中手動計時。

### 2.9 連線自訂資料（fn_data 模式）

用於將 `client_data_t`（username / room_id / last_ping）掛在連線上：

```c
// 方法 1：用 fn_data 指標（需手動 malloc / free）
// 在 MG_EV_WS_OPEN 或 room_create/room_join 成功時：
c->fn_data = malloc(sizeof(client_data_t));

// 在 MG_EV_CLOSE 時：
free(c->fn_data);
c->fn_data = NULL;

// 方法 2：用 c->data[MG_DATA_SIZE]（預設 32 bytes，不需 malloc）
// 適合資料量小的情況，但要注意大小限制
```

**本專案建議用方法 1**，因為 `client_data_t` 含 username(17) + room_id(8) + double(8) = 33 bytes，超過 `MG_DATA_SIZE`（預設 32），用 malloc 較安全。

---

## 3. C 標準庫 — timestamp 取得

用於 `chatroom_create_room` 內部產生 Room ID（timestamp 最後六位）。

```c
#include <time.h>

// 取得自 1970-01-01 00:00:00 UTC 以來的秒數
time_t time(time_t* timer);
```

**典型用法（產生 6 位 Room ID）**：
```c
#include <time.h>
#include <stdio.h>

time_t now = time(NULL);           // 例如 1712345678
int last6 = (int)(now % 1000000);  // 345678
snprintf(room_id, PROTOCOL_ROOM_SIZE, "%06d", last6);
// room_id = "345678"
```

> `%06d`：不足 6 位時左側補零，確保 Room ID 固定 6 位。

若需要更高精度（避免同一秒內建立多間房 ID 碰撞），可用：

```c
#include <time.h>

// POSIX / C11: 取得奈秒級時間
int timespec_get(struct timespec* ts, int base);

struct timespec {
    time_t tv_sec;   // 秒
    long   tv_nsec;  // 奈秒（0 ~ 999999999）
};
```

**高精度用法**：
```c
struct timespec ts;
timespec_get(&ts, TIME_UTC);
// 用毫秒級組合，降低碰撞機率
long ms = ts.tv_sec * 1000 + ts.tv_nsec / 1000000;
int last6 = (int)(ms % 1000000);
snprintf(room_id, PROTOCOL_ROOM_SIZE, "%06d", last6);
```

> `timespec_get` 是 C11 標準，MSVC / GCC / Clang 皆支援，符合 PLAN.md 的跨平台要求。

---

## 4. 注意事項速查

| 項目 | 重點 |
|------|------|
| `cJSON_Parse` 回傳 NULL | 必須檢查，不可對 NULL 操作 |
| `cJSON_GetObjectItem` 找不到 | 回傳 NULL，先用 `cJSON_IsString` 驗型別再取值 |
| `cJSON_Delete` | 每個 `cJSON_Parse` 都要對應一個 `cJSON_Delete`，含錯誤路徑 |
| `cJSON_PrintUnformatted` 回傳值 | 需要 `cJSON_free()` 釋放 |
| `mg_str.buf` | **不保證 null-terminated**，傳給 `cJSON_Parse` 前需複製並加 `\0` |
| `c->fn_data` | 需要在 `MG_EV_CLOSE` 中 free，否則 memory leak |
| `mg_ws_send` | op 用 `WEBSOCKET_OP_TEXT` (1) 發文字訊息 |
| 遍歷所有連線 | `for (struct mg_connection *t = mgr->conns; t != NULL; t = t->next)` |
| `mg_mgr_poll` timeout | 建議 50ms，太大會影響心跳精度 |
