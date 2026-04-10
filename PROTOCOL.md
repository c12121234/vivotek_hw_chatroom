# WebSocket JSON 通訊協定規範

> 版本：v0.1
> 對應 PLAN.md Sprint 1 — T0

## 1. 總則

- 傳輸層：WebSocket（TCP 之上），純文字 frame
- 訊息格式：JSON，統一四欄位結構
- 編碼：UTF-8
- 欄位命名風格：`snake_case`

## 2. 訊息結構

所有 Client↔Server 訊息皆為以下固定結構：

```json
{
  "type":  "<string>",
  "room":  "<string>",
  "user":  "<string>",
  "value": "<string>"
}
```

| 欄位    | 型別   | 說明 |
|---------|--------|------|
| `type`  | string | 訊息類型，決定此訊息的語義 |
| `room`  | string | 房間 ID（6 位數字），無關時填空字串 `""` |
| `user`  | string | 使用者名稱，無關時填空字串 `""` |
| `value` | string | 承載內容，依 `type` 不同而有不同語義 |

## 3. 限制

| 項目 | 限制 | 說明 |
|------|------|------|
| username 長度 | 1 ~ 16 字元 | 空字串或超過 16 字元視為無效 |
| 訊息文字長度 | 1 ~ 64 字元 | `type: msg` 時 `value` 的長度限制 |
| Room ID 格式 | 6 位數字 | 取 timestamp 最後六位，由 Server 產生（buffer 大小 8 bytes，含 `\0` + 對齊） |
| JSON 最大大小 | 64 KB | Mongoose `MG_MAX_RECV_SIZE` 編譯期限制 |

## 4. 訊息類型總覽

| type | 方向 | 用途 |
|------|------|------|
| `room_create` | Client→Server / Server→Client | 建立聊天室 |
| `room_join`   | Client→Server / Server→Client | 加入聊天室 |
| `room_leave`  | Server→Client | 離開聊天室通知（廣播） |
| `msg`         | Client→Server / Server→Client | 聊天訊息 |
| `keep_alive`  | Client→Server / Server→Client | 心跳偵測 |
| `error`       | Server→Client | 通用錯誤回應 |

## 5. 訊息詳細定義

### 5.1 room_create — 建立聊天室

#### Client → Server（請求）

```json
{ "type": "room_create", "room": "", "user": "alice", "value": "create_req" }
```

- `room`：空字串（尚未建立）
- `user`：使用者名稱
- `value`：固定填 `"create_req"`

#### Server → Client（成功）

```json
{ "type": "room_create", "room": "345678", "user": "alice", "value": "create_ok" }
```

- `room`：Server 產生的 6 位 Room ID
- `value`：`"create_ok"`

#### Server → Client（失敗）

```json
{ "type": "room_create", "room": "", "user": "alice", "value": "create_fail" }
```

- `value`：`"create_fail"`（未預期的內部錯誤）

```json
{ "type": "room_create", "room": "", "user": "", "value": "create_fail_invalid_name" }
```

- `value`：`"create_fail_invalid_name"`（username 為空或超過 16 字元）

---

### 5.2 room_join — 加入聊天室

#### Client → Server（請求）

```json
{ "type": "room_join", "room": "345678", "user": "bob", "value": "join_req" }
```

- `room`：欲加入的 Room ID
- `user`：使用者名稱
- `value`：固定填 `"join_req"`

#### Server → Client（成功 — 回覆請求者）

```json
{ "type": "room_join", "room": "345678", "user": "bob", "value": "join_ok" }
```

#### Server → 同房間其他人（廣播通知）

```json
{ "type": "room_join", "room": "345678", "user": "bob", "value": "join_ok" }
```

> 同一格式廣播給房間內所有其他成員，讓前端顯示「bob 加入了房間」。

#### Server → Client（失敗）

| value | 原因 |
|-------|------|
| `"join_fail"` | 房間不存在 |
| `"join_fail_invalid_name"` | username 為空或超過 16 字元 |
| `"join_fail_reuse_name"` | username 與房間內已有成員重複 |

```json
{ "type": "room_join", "room": "345678", "user": "bob", "value": "join_fail" }
```

---

### 5.3 room_leave — 離開聊天室（Server 廣播）

此訊息僅由 Server 發出，廣播給同房間其他成員。

#### 使用者主動離開

```json
{ "type": "room_leave", "room": "345678", "user": "bob", "value": "user_leave" }
```

#### 心跳逾時被踢

```json
{ "type": "room_leave", "room": "345678", "user": "bob", "value": "timeout_leave" }
```

---

### 5.4 msg — 聊天訊息

#### Client → Server（發送）

```json
{ "type": "msg", "room": "345678", "user": "alice", "value": "hi everyone" }
```

- `value`：聊天文字，長度 1 ~ 64 字元

#### Server → 同房間所有人（廣播）

```json
{ "type": "msg", "room": "345678", "user": "alice", "value": "hi everyone" }
```

> Server 收到後原樣廣播給同房間所有在線成員（含發送者）。

---

### 5.5 keep_alive — 心跳

#### Client → Server

```json
{ "type": "keep_alive", "room": "", "user": "", "value": "ping" }
```

#### Server → Client

```json
{ "type": "keep_alive", "room": "", "user": "", "value": "pong" }
```

> Client 定期發送（建議每 30 秒），Server 收到立即回 pong。
> Server 若超過 60 秒未收到某連線的 ping，觸發 `timeout_leave` 並關閉連線（2 倍間隔，可容許掉一次 keep_alive）。
> room / user 不需填寫，Server 透過 WebSocket 連線本身辨識身份。

---

### 5.6 error — 通用錯誤

Server 對畸形 JSON 或未知 type 回傳此訊息。

```json
{ "type": "error", "room": "", "user": "", "value": "invalid_json" }
```

```json
{ "type": "error", "room": "", "user": "", "value": "unknown_type" }
```

| value | 觸發條件 |
|-------|----------|
| `"invalid_json"` | 無法解析為合法 JSON，或缺少必要欄位，或欄位型別錯誤 |
| `"unknown_type"` | `type` 欄位不在已定義的類型列表中 |

---

## 6. 狀態碼速查表

| value 值 | 方向 | 說明 |
|----------|------|------|
| `create_req` | C→S | 請求建立房間 |
| `create_ok` | S→C | 建立成功 |
| `create_fail` | S→C | 建立失敗（內部錯誤） |
| `create_fail_invalid_name` | S→C | 建立失敗（username 無效） |
| `join_req` | C→S | 請求加入房間 |
| `join_ok` | S→C | 加入成功 |
| `join_fail` | S→C | 加入失敗（房間不存在） |
| `join_fail_invalid_name` | S→C | 加入失敗（username 無效） |
| `join_fail_reuse_name` | S→C | 加入失敗（username 重複） |
| `user_leave` | S→C | 使用者主動離開 |
| `timeout_leave` | S→C | 心跳逾時離開 |
| `ping` | C→S | 心跳請求 |
| `pong` | S→C | 心跳回應 |
| `invalid_json` | S→C | 畸形 JSON |
| `unknown_type` | S→C | 未知 type |

## 7. 時序圖

### 7.1 建立房間

```
Client                          Server
  |  -- room_create/create_req -->  |
  |                                 |  (產生 Room ID, 建立房間)
  |  <-- room_create/create_ok --   |
```

### 7.2 加入房間

```
Client B                        Server                        Client A (已在房間)
  |  -- room_join/join_req -->     |                              |
  |                                |  (驗證房間、名稱)             |
  |  <-- room_join/join_ok --      |                              |
  |                                |  -- room_join/join_ok -->    |  (廣播: B 加入)
```

### 7.3 聊天訊息

```
Client A                        Server                        Client B
  |  -- msg/"hello" ---------->    |                              |
  |                                |  -- msg/"hello" -->          |  (廣播給同房間所有人)
  |  <-- msg/"hello" ----------    |                              |
```

### 7.4 離開房間

```
Client B (斷線)                 Server                        Client A
  |  ---- 連線中斷 ---->           |                              |
  |                                |  (偵測到斷線/timeout)         |
  |                                |  -- room_leave/xxx_leave --> |  (廣播)
```

### 7.5 心跳

```
Client                          Server
  |  -- keep_alive/ping -------->  |
  |  <-- keep_alive/pong --------  |
  |          ... 每 30 秒 ...       |
```

## 8. 前端斷線處理

- 當 `ws.onclose` 觸發時，前端顯示「連線已中斷，請重新整理頁面」提示
- **不實作自動重連**（重連牽涉房間狀態恢復、username 釋放等邊界情況，超出 MVP 範圍）
- 使用者手動重新整理頁面即可恢復

## 9. 設計決策紀錄

| # | 決策 | 理由 |
|---|------|------|
| D1 | 訊息廣播含發送者（echo back） | 前端統一從 `ws.onmessage` 渲染，避免雙路徑邏輯；保證所有人看到的訊息順序一致 |
| D2 | `room_create` 成功後建立者自動加入房間 | 不需額外發 `room_join`，減少一次 round trip |
| D3 | `keep_alive` 不帶 room / user | Server 透過 WebSocket 連線本身辨識身份，JSON 無需冗餘資訊 |
| D4 | 前端斷線僅提示，不自動重連 | 自動重連需 20-30 分鐘實作，超出 1 小時 Sprint 範圍 |
| D5 | Room ID 為 timestamp 最後六位 | 簡單、不需外部 lib、衝突機率在 demo 情境下可忽略 |
