# 專案名稱：聊天室系統

## 1. 專案概述 (Overview)
簡述專案的背景、目的與一句話定位。
- **專案代號**：vivotek_hw_chatroom
- **負責人**：（待填）
- **起訖日期**：YYYY-MM-DD ~ YYYY-MM-DD
- **版本**：v0.1

## 2. 背景與動機 (Background)
- 本專案為 **面試展示用途**，目的是讓面試官觀察面試者與 AI 協力開發的過程與決策方式。
- 因此交付重點不在「完整產品」，而在於 **1 小時內可運行、可 demo、決策有跡可循** 的 MVP。
- 開發節奏採 **Agile Scrum**，但實際只會跑 **1 個 Sprint**，所有範圍必須能在該 Sprint 內收斂。

## 3. 目標 (Goals)
### 3.1 主要目標
- 可在 x86 平台執行的多對多語音聊天室原型
- 以 1 小時內可完成的範圍為目標，不需追求完整產品化

### 3.2 非目標 (Non-Goals)
明確列出「這次不做」的事，避免範圍蔓延。
- 不實作語音通話功能（UDP / WebRTC 僅作為「未來方向」於文件中提及）
- 不開發 Native / Electron App Client，Client 端僅以網頁呈現概念
- 不做使用者註冊、登入、密碼管理
- 不做訊息持久化（資料庫、歷史訊息查詢）
- 不追求生產級的安全性、效能、擴充性

## 4. 範圍 (Scope)
| 項目 | 包含 | 不包含 |
|------|------|--------|
| 前端 | 單頁 HTML + Vanilla JS（lobby + chatroom 兩 view）、WebSocket client、前端輸入驗證 | React / Vue 等框架、外部 CSS lib、多 HTML 檔 |
| 後端 | C server（Mongoose WebSocket + HTTP）、房間管理、JSON 協定編解碼、單元測試 | 資料庫、訊息持久化、帳號系統、語音傳輸（本 Sprint） |

### 4.1 平台限制 (Platform Constraints)
- **CPU 架構**：僅支援 **x86 / x86_64**，不支援 ARM、RISC-V 等其他架構。
- **作業系統**：需跨多種 x86 作業系統（如 Windows、Linux 各發行版），程式碼與相依套件須具備跨 OS 可攜性。
- **建置工具**：統一以 **CMake** 作為專案管理與建置系統，禁止使用 OS 專屬的 build script（如僅限 Visual Studio `.sln` 或僅限 Makefile）。
  - 最低 CMake 版本：3.20 以上（建議）
  - 須提供 `CMakeLists.txt` 於專案根目錄
  - 鼓勵使用 `CMakePresets.json` 管理不同 OS / 編譯器的建置設定
  - 第三方相依建議透過 `FetchContent`、`find_package` 或 vcpkg / Conan 等套件管理器整合
  - 須能在常見編譯器上順利編譯：MSVC、GCC、Clang

## 5. 系統架構 (Architecture)

### 5.1 系統分塊
- **Client（前端）**：以 **網頁** 實作，HTML + JavaScript，透過瀏覽器原生 `WebSocket` API 與後端溝通。
- **Server（後端）**：以 **C (C11)** 實作，提供 WebSocket endpoint 處理聊天室訊息廣播，並可同時 serve 靜態網頁檔。

### 5.2 通訊協定
- **現階段（MVP）**：WebSocket（TCP 之上）傳輸 **JSON 文字訊息**，統一四欄位結構（詳見 `PROTOCOL.md`），例如：
  ```json
  { "type": "msg", "room": "345678", "user": "alice", "value": "hi" }
  ```
- **未來方向（不在此 Sprint 範圍）**：語音功能將以 **WebRTC**（瀏覽器情境）或 **原生 App + UDP**（桌面情境）實作。WebRTC 框架整合複雜度高，無法在 1 小時 Sprint 內完成，故僅列為後續方向。

### 5.3 技術選型 (Tech Stack)
| 層級 | 選用 | 理由 |
|------|------|------|
| 前端 | 純 HTML + Vanilla JS | 零建置、瀏覽器直接打開即可 demo |
| 後端語言 | **C (C11)** | 符合職缺技能要求；測試層為 C++（GTest 是 C++ lib） |
| WebSocket Library | **Mongoose (Cesanta)** | 見 5.4 評估 |
| JSON Library | **cJSON** | 單檔 `cJSON.c/h`、零依賴、MIT、與 Mongoose 同等級 drop-in，無套件管理器負擔 |
| 訊息格式 | **JSON（透過 cJSON 編解碼）** | DevTools 可讀、字元安全、AI 寫前端最快、面試觀感最佳 |
| 建置系統 | CMake (>= 3.20) | 跨 x86 OS、符合 4.1 限制 |
| 單元測試框架 | **Google Test (gtest)** | 業界標準、CMake `FetchContent` 整合容易、跨 x86 OS 支援 |

### 5.4 WebSocket Library 評估
> 已排除：**Boost.Beast**（需 Boost，編譯重）、**websocketpp**（需 Boost、維護停滯）、**uWebSockets**（C++17 + 額外相依，1 小時內 build 風險高）。

| 候選 | 優點 | 缺點 | 1 小時 MVP 適合度 |
|------|------|------|------------------|
| **Mongoose (Cesanta)** | 單檔 `mongoose.c/h`、零依賴、Win/Linux 全支援、**內建 HTTP server 可直接 serve 網頁 client**、CMake 整合一行搞定 | 授權為 GPLv2 / 商業雙授權（面試 demo 無影響） | ⭐⭐⭐⭐⭐ |
| **wsServer** | 純 C、API 極簡、專為 WebSocket 設計 | Windows 支援較弱、需另外處理靜態檔案 server、CMake 需自行撰寫 | ⭐⭐⭐ |

**結論**：選用 **Mongoose**。決定性理由是「**單一 binary 同時提供 WebSocket 與網頁靜態檔**」，可讓面試 demo 流程簡化為「啟動 server → 瀏覽器打開 → 開多分頁互傳」一條龍。

### 5.5 架構圖

```mermaid
graph LR
  subgraph Browser
    C1[Web Client Tab 1]
    C2[Web Client Tab 2]
    C3[Web Client Tab N]
  end
  subgraph "C Server (Mongoose)"
    H[HTTP: serve static html/js]
    W[WebSocket: chat broadcast]
  end
  C1 -- WebSocket --> W
  C2 -- WebSocket --> W
  C3 -- WebSocket --> W
  C1 -. HTTP GET .-> H
```

### 5.6 後端模組分層 (Backend Module Layout)
為了支援單元測試與職責分離，後端 **必須** 拆分為「純邏輯 library」與「網路 IO 執行檔」兩層。本專案後端以 **C (C11)** 撰寫，測試層則為 **C++ (C++17)**（因 GTest 是 C++ lib），兩者透過 `extern "C"` 介面銜接。

#### 5.6.1 專案目錄結構
```
vivotek_hw_chatroom/
├── CMakeLists.txt              ← 根 CMake
├── PLAN.md
├── CLAUDE.md
├── .gitignore                  ← 忽略 build/
│
├── include/                    ← public headers（給 server + tests 共用）
│   ├── chatroom_manager.h
│   └── protocol.h
│
├── src/                        ← C 原始碼
│   ├── chatroom_manager.c      ← 房間生命週期、成員管理
│   ├── protocol.c              ← JSON 訊息編解碼（內部使用 cJSON）、錯誤碼定義
│   └── main.c                  ← Mongoose event handler → chatroom_lib 轉發
│
├── web/                        ← 前端靜態檔（Mongoose serve 此目錄）
│   └── index.html              ← 含 inline JS 或搭配 main.js
│
├── third_party/                ← 第三方單檔 lib（直接 commit，不透過套件管理器）
│   ├── mongoose.c
│   ├── mongoose.h
│   ├── cJSON.c
│   └── cJSON.h
│
├── tests/                      ← Google Test（C++）
│   ├── CMakeLists.txt
│   ├── test_chatroom_manager.cpp
│   └── test_protocol.cpp
│
└── build/                      ← CMake out-of-source build（gitignore，不 commit）
    └── ...                     ← cmake -B build 自動產生
```

#### 目錄規範
| 目錄 | 用途 | 是否 commit |
|------|------|-------------|
| `include/` | C public header（`.h`），被 `src/` 與 `tests/` 共用 | ✅ |
| `src/` | C 原始碼（`.c`），僅含 server 後端程式碼 | ✅ |
| `web/` | 前端靜態檔（HTML/JS），Mongoose `root_dir` 指向此目錄 | ✅ |
| `third_party/` | Mongoose + cJSON 單檔 drop-in 原始碼 | ✅ |
| `tests/` | GTest C++ 測試檔 + 子 CMakeLists.txt | ✅ |
| `build/` | CMake 建置輸出（含執行檔、`.o`、測試 binary） | ❌ gitignore |

> 💡 **`web/` 不放在 `src/` 下**：`src/` 是 C 原始碼給 compiler 用、`web/` 是靜態資源給 Mongoose HTTP serve 用，分開可避免 CMake glob / IDE 索引混淆。
>
> 💡 **`build/` 不手動建立**：統一用 `cmake -B build` 自動產生，不管 Windows / Linux 同一套指令。

#### CMake 建置標準流程
```bash
cmake -B build -DCMAKE_BUILD_TYPE=Debug    # 設定
cmake --build build                         # 編譯
cd build && ctest --output-on-failure       # 跑測試
```

#### CMake targets 對應
```
chatroom_lib (static library, C)     ← 純 C 邏輯，不依賴 Mongoose
├── src/chatroom_manager.c
└── src/protocol.c

chatroom_server (executable, C)      ← 唯一依賴 Mongoose 之處
└── src/main.c

chatroom_tests (executable, C++)     ← Google Test，只 link chatroom_lib
├── tests/test_chatroom_manager.cpp
└── tests/test_protocol.cpp
```

#### 模組職責
| 模組 | 職責 | 是否依賴 Mongoose | 是否依賴 cJSON |
|------|------|------------------|----------------|
| `chatroom_manager` | `create_room` / `join_room` / `leave_room` / `get_members`、username 驗證（空字串、超長、房內重複）、回傳成功或錯誤碼 | ❌ | ❌ |
| `protocol` | Client/Server 雙向 JSON 訊息的編解碼（含 `room_create`/`room_join`/`room_leave`/`msg`/`keep_alive`/`error` 六種 type）、錯誤碼列舉 | ❌ | ✅（隔離於 protocol.c 內部）|
| `main.c` | Mongoose event handler、把 socket 訊息轉成 protocol 物件、呼叫 chatroom_manager、廣播回 client、keep_alive 心跳回應與 timeout 偵測 | ✅ | 間接（透過 protocol） |

#### C / C++ 混合注意事項
由於 GTest（C++）需要 link C 寫的 `chatroom_lib`，**所有 public header 必須加上 `extern "C"` 守衛**：

```c
// chatroom_manager.h
#ifndef CHATROOM_MANAGER_H
#define CHATROOM_MANAGER_H

#ifdef __cplusplus
extern "C" {
#endif

typedef enum {
    CHATROOM_OK = 0,
    CHATROOM_ERR_ROOM_NOT_FOUND,
    CHATROOM_ERR_INVALID_NAME,
} chatroom_result_t;

/* ... API 宣告 ... */

#ifdef __cplusplus
}
#endif
#endif
```

**C header 命名禁用清單**（避免 C++ 編譯器在 include 時報錯）：
`class` / `new` / `delete` / `template` / `namespace` / `this` / `virtual` / `operator` / `public` / `private` / `protected` / `friend` / `typename`

#### CMake 結構（示意）
```cmake
cmake_minimum_required(VERSION 3.20)
project(vivotek_hw_chatroom LANGUAGES C CXX)
set(CMAKE_C_STANDARD 11)
set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)

# MSVC: 原始碼與執行字集統一為 UTF-8（避免中文字串字面值亂碼）
if(MSVC)
    add_compile_options(/utf-8)
endif()

# Windows: 防止 GTest 覆蓋專案的 CRT 設定
set(gtest_force_shared_crt ON CACHE BOOL "" FORCE)

# 第三方單檔 lib
add_library(mongoose third_party/mongoose.c)
add_library(cjson    third_party/cJSON.c)

# 核心邏輯 (C)
add_library(chatroom_lib
    src/chatroom_manager.c
    src/protocol.c
)
target_include_directories(chatroom_lib PUBLIC include)
target_link_libraries(chatroom_lib PRIVATE cjson)

# Server (C)
add_executable(chatroom_server src/main.c)
target_link_libraries(chatroom_server PRIVATE chatroom_lib mongoose)

# 測試 (C++)
enable_testing()
add_subdirectory(tests)   # tests 內 link chatroom_lib + GTest::gtest_main
```

> ⚠️ 此結構必須在 Sprint 第一個任務 (T1) 就決定好，事後重構 CMake 成本高。

#### Defensive Coding 規範（防止惡意輸入造成 server crash）
為確保 server 對惡意 / 畸形輸入的韌性，所有後端程式碼必須遵守以下規範：

| # | 規範 | 防範對象 |
|---|------|---------|
| 1 | `cJSON_Parse` 回傳 NULL 時立即 return error，**不可** 對 NULL 物件操作 | 非 JSON 輸入造成 NULL deref |
| 2 | 每次 `cJSON_GetObjectItem` 後必須以 `cJSON_IsString` / `cJSON_IsNumber` 驗證型別，再存取 `valuestring` / `valueint` | 缺欄位 / 錯型別造成 NULL deref |
| 3 | 一律使用 `snprintf`，**禁用** `strcpy` / `strcat` / `sprintf` / `gets` | Buffer overflow |
| 4 | 在 `main.c` 設定 Mongoose `mgr.max_recv_size = 64 * 1024;`（或更小） | 超大 frame 造成 OOM |
| 5 | **永遠不要** 把使用者輸入當 format string：必寫 `printf("%s", user_input)` | Format string injection |
| 6 | Debug build 啟用 AddressSanitizer（CMake 中設定）並讓 `ctest` 自動偵測 | Memory leak / overflow / use-after-free |
| 7 | cJSON 物件 parse 後必須對應呼叫 `cJSON_Delete`，所有錯誤路徑亦同 | Memory leak |
| 8 | 可選：`#define CJSON_NESTING_LIMIT 32` 限制 JSON 巢狀深度 | 深層巢狀造成 stack overflow |

> 💡 編譯時建議啟用 `-Wformat-security -Wall -Wextra`（GCC/Clang）或 `/W4`（MSVC），讓 compiler 在 build 階段就抓出大部分違規。

## 6. 功能需求 (Features / Requirements)

### 6.1 核心需求 (Must Have)
- [ ] **F1：建立 / 加入聊天室**
  使用者可以自行建立新的聊天室，或輸入聊天室名稱 / ID 加入既有的聊天室。
- [ ] **F2：多人同時在線文字聊天**
  同一個聊天室需支援多位使用者同時在線收發 **文字訊息**。
  - 測試方式：可於本機透過多分頁 / 多視窗 / 多個 client 程序模擬多位使用者同時連線。
  - 訊息需即時廣播給聊天室內所有在線成員。

### 6.2 延伸需求 (Nice to Have)
- [ ] F3：訊息歷史查詢
- [ ] F4：使用者註冊與登入
- [ ] F5：設備事件通知整合

### 6.3 前端範圍 (Frontend Scope)
為控制 1 小時 Sprint 內可完成的範圍，網頁前端在概念上區分為 **兩個頁面（view）**：登入頁與聊天室頁。

> 📌 **實作方式**：兩個 view **必須整合在單一 `index.html`** 中，透過 JavaScript 切換 `display` 來顯示對應 view，**不可** 拆分為兩個獨立 HTML 檔。
>
> **理由**：
> - WebSocket 連線可一路沿用，避免跳頁重連造成的時序問題
> - `username` / `roomId` 等狀態可直接存於 JS 變數，無需 query string / `localStorage` 傳遞
> - Mongoose 只需 serve 單一 `index.html`，路由設定最簡
> - 對使用者體驗無實質差異，但可顯著降低 1 小時 Sprint 內的踩坑風險
>
> **結構示意**：
> ```html
> <div id="lobby-view">    <!-- 登入頁 --> </div>
> <div id="chatroom-view" style="display:none"> <!-- 聊天室頁 --> </div>
> ```

#### Page 1：登入頁 (Lobby Page)
- 提供兩個按鈕：
  - **「建立聊天室」**
    - 須輸入：使用者名稱
    - 進入房間後，由 Server 以 **timestamp** 產生唯一的「房名代號 (Room ID)」並回傳給使用者
    - 顯示房名代號於聊天室頁，方便使用者分享
  - **「加入聊天室」**
    - 須輸入：使用者名稱、欲加入的房名代號
    - Server 驗證房名是否存在後才允許進入

#### Page 2：聊天室頁 (Chatroom Page)
- 顯示目前所在房名代號
- 顯示訊息列表（即時更新）
- 提供訊息輸入框與送出按鈕
- 訊息廣播給同房間所有在線使用者

> 🔒 **XSS 防護**：訊息渲染**必須使用 `element.textContent = msg.text`**，**禁用** `innerHTML`。否則攻擊者可送出 `<img src=x onerror=...>` 在其他使用者瀏覽器執行任意 JS。此規則對 username、room id、訊息內容皆適用。

#### 6.3.1 錯誤防護機制 (Validation & Error Handling)
| 情境 | 處理方式 |
|------|----------|
| 使用者名稱為空（建立 / 加入皆同） | **前端即時阻止送出**，並顯示提示訊息要求使用者輸入名稱 |
| 加入聊天室時房名代號為空 | 前端即時阻止送出，並顯示提示訊息 |
| 加入聊天室時房名代號不存在 | Client 呼叫 Server API 後，**Server 回傳錯誤值**；Client 判斷該錯誤值後顯示「房間名錯誤 / 找不到房間」提示 |

#### 6.3.2 頁面流程 (User Flow)
```mermaid
flowchart LR
  A[Lobby Page] -- 點「建立聊天室」 --> B[輸入使用者名稱]
  B --> C{名稱是否為空?}
  C -- 是 --> B2[前端提示: 請輸入名稱]
  B2 --> B
  C -- 否 --> D[Server 產生 Room ID]
  D --> R[Chatroom Page]

  A -- 點「加入聊天室」 --> E[輸入名稱 + 房名代號]
  E --> F{名稱或代號是否為空?}
  F -- 是 --> E2[前端提示: 欄位不可空]
  E2 --> E
  F -- 否 --> G[呼叫 Server API 加入房間]
  G --> H{房間存在?}
  H -- 否 --> E3[提示: 房間名錯誤]
  E3 --> E
  H -- 是 --> R
```

### 6.4 測試需求 (Testing Requirements)
為確保核心邏輯可靠性，使用 **Google Test** 對 `chatroom_lib` 進行單元測試。**只測純邏輯，不測網路層**（網路層由現場多分頁 demo 作為整合驗證）。

#### 必測案例 (Must-Have Test Cases)
| # | 測試對象 | 案例 | 對應需求 |
|---|---------|------|----------|
| UT1 | `chatroom_create_room` | 連續建立兩間房，回傳的 Room ID 必須相異 | F1 房名唯一性 |
| UT2 | `chatroom_join_room` | 加入存在的房間應成功，且 `chatroom_get_members` 包含該 user | F1 加入流程 |
| UT3 | `chatroom_join_room` | 加入不存在的房間應回傳 `CHATROOM_ERR_ROOM_NOT_FOUND` 錯誤碼 | 6.3.1 錯誤防護 |
| UT4 | `chatroom_leave_room` | 離開房間後 `chatroom_get_members` 不應再包含該 user | 連線斷開清理 |
| UT5 | `protocol_parse_client_msg` | 對合法 / 非法 / 空字串 JSON 的行為皆需穩定（不 crash） | Protocol 韌性 |
| UT6 | `protocol_parse_client_msg` | **惡意輸入測試**：缺欄位 (`{}`)、錯型別 (`{"user":42}`)、超長字串、深層巢狀、純垃圾位元組皆須回傳錯誤碼且不 crash | Defensive coding 驗證 |
| UT7 | `chatroom_manager` | username 驗證：空字串 / 超過 16 字元應回傳 `INVALID_NAME` 錯誤碼 | PROTOCOL 3. 限制 |
| UT8 | `chatroom_manager` | 同房間 username 重複應回傳 `REUSE_NAME` 錯誤碼 | PROTOCOL 5.2 `join_fail_reuse_name` |
| UT9 | `protocol_parse_client_msg` | 未知 type 欄位應回傳 `UNKNOWN_TYPE` 錯誤碼 | PROTOCOL 5.6 `error` |

#### 不在測試範圍 (Out of Scope)
- WebSocket 連線 / Mongoose event handling（需 mock，1 小時內 CP 值低）
- HTTP 靜態檔 serve（Mongoose 內建功能）
- 前端 JS 行為（由人眼 + 多分頁 demo 驗證）
- 並發 / 壓力測試

#### 測試執行
- 透過 `ctest` 在 build 目錄執行：`ctest --output-on-failure`
- 開發過程中**邊寫邊測**（不是事後驗收用），讓核心邏輯有即時保護網

## 7. 里程碑與時程 (Milestones / Sprint Plan)

採 Agile Scrum，本專案僅執行 **1 個 Sprint（時長約 1 小時）**。

### Sprint 1 — Chatroom MVP (~60 min)
| # | 任務 | 負責 | 預估 | 產出 |
|---|------|------|------|------|
| T0 | **共同對齊**：訂 PROTOCOL（JSON schema、錯誤碼）、確認 lib/exe/tests CMake 結構 | 共同 | 5 min | `PROTOCOL.md` |
| T1 | CMake 骨架（lib + exe + tests 三層）、引入 Mongoose 單檔、`FetchContent` 拉 GTest、產出一個 hello test | AI | 10 min | `ctest` 可跑通空殼測試 |
| T2 | 後端純邏輯：`ChatRoomManager`（CreateRoom / JoinRoom / LeaveRoom / GetMembers）+ `protocol` 編解碼 | 人 | 15 min | UT1~UT9 全綠 |
| T3 | 後端網路層：`main.c` 串接 Mongoose event → `chatroom_manager`，含 HTTP serve 靜態檔 | 人 | 10 min | 多 client 可互通 |
| T4 | 前端：單頁 `index.html` + `main.js`（lobby/chatroom 兩 view 切換、WebSocket、錯誤防護） | AI | 並行於 T2/T3 | 可發送 / 接收訊息 |
| T5 | 整合測試：多分頁 demo、bug 修正 | 共同 | 10 min | F1 + F2 通過驗收 |
| T6 | Buffer：補測試案例、demo 流程演練 | 共同 | 10 min | 可現場演示 |

> 💡 T2/T3（後端）與 T4（前端）以 PROTOCOL 為契約並行進行，AI 完成 T4 後若有空閒可協助 review 或補測試。

### Sprint Goal
> 在 1 小時內交付一個可在 x86 平台（Windows / Linux）以 CMake 編譯、Google Test 全綠，並能以瀏覽器多分頁互傳文字訊息的聊天室 MVP。

## 8. 任務分工 (Responsibilities)

本專案為「人 + AI」協作模式，分工如下：

| 成員 | 角色 | 負責項目 |
|------|------|----------|
| **人（面試者）** | 後端設計與實作主導 | 後端架構決策（lib/exe 拆分）、`ChatRoomManager` 與 `protocol` 模組設計與實作、錯誤碼定義、Sprint backlog 守門、demo 主導 |
| **AI** | Boilerplate 與前端產出 | ① 網頁前端（HTML + Vanilla JS，禁止外部 lib / CDN）<br>② CMake 骨架（lib / exe / tests 三層結構）<br>③ Mongoose 單檔整合與 build 設定<br>④ Google Test 透過 `FetchContent` 整合，產出 sample test<br>⑤ 依人類 review 反饋微調 |
| **共同** | 對齊與整合 | T0 訂定 PROTOCOL（JSON schema + 錯誤碼）、T5 整合測試、T6 demo 演練 |

### 8.1 協作原則
- **介面契約優先**：Sprint 第一個任務 T0 必須先把 WebSocket JSON 協定釘死，前後端才能並行。
- **AI 產出必須由人類 review**：特別檢查是否偷加外部依賴、是否遵守單頁切換 view、是否處理 `ws.onclose`。
- **判斷性決策不外包**：房名生成策略、資料結構選擇、錯誤碼定義由人類決定。
- **AI 的閒置時間用於補強**：T4 完成後若有空閒，AI 協助補單元測試或文件。

## 9. 風險與對策 (Risks)
| 風險 | 影響 | 對策 |
|------|------|------|
| 1 小時 Sprint 範圍過大，做不完 | 高 | 嚴格守 Sprint backlog，多房間做不完就退回單一 hard-coded 房間 |
| C/C++ WebSocket lib 跨 OS 編譯踩坑 | 中 | 選用單檔零依賴的 Mongoose，降低 build 風險 |
| 瀏覽器無法直接收發 raw UDP，影響「未來語音」方向 | 中 | 文件中明示語音階段須改用 WebRTC 或改為原生 / Electron App Client |
| 面試現場環境差異（OS、編譯器） | 中 | CMake + 跨平台 lib，事先在 Win/Linux 各驗證一次 |
| Demo 流程出錯 | 中 | T6 預留 buffer 時段做端到端演練 |
| 後端未拆分 lib/exe，導致 GTest 無法 link 核心邏輯 | 高 | T0 明訂 CMake 結構為 lib + exe + tests 三層 |
| GTest `FetchContent` 首次下載失敗（網路 / 防火牆） | 中 | 面試前先在本機 build 過一次，cache 預先 populate |
| Windows MSVC 與 GTest CRT 設定衝突 | 中 | CMake 中設定 `set(gtest_force_shared_crt ON CACHE BOOL "" FORCE)` |
| 為了測試過度設計，反而做不完主功能 | 中 | 嚴格守 6.4 必測案例 UT1~UT9，不擴張測試範圍（UT7~UT9 為 PROTOCOL 衍生的必要驗證） |
| AI 與後端介面對不上（JSON 欄位、錯誤碼） | 高 | T0 先寫 PROTOCOL，AI 與人類皆嚴格遵守 |
| AI 偷偷引入外部 lib / CDN | 中 | Prompt 明寫禁止 + review 時搜尋 `<script src` 與 `import` |
| C header 未加 `extern "C"`，C++ 測試 link 失敗 | 高 | T0 提供 header 範本，所有 public header 一律加守衛 |
| C header 用了 C++ 保留字（如 `class`、`new`） | 中 | 命名規範禁用清單寫在 5.6，code review 時檢查 |
| cJSON 物件未呼叫 `cJSON_Delete` 造成 leak | 中 | Debug build 開 ASan，`ctest` 自動偵測；每個 parse 路徑都要對應 delete |
| C 字串記憶體所有權不清（誰負責 free）| 中 | API 設計時明訂回傳指標的所有權（內部 buffer vs 呼叫者 free）|
| Mongoose / cJSON header 在 C++ 環境下編譯警告或錯誤 | 低 | 兩者皆為主流 lib，已驗證可在 C++ TU 中 include；必要時包 `extern "C"` |
| 未檢查 cJSON 欄位類型造成 NULL deref，使 server 被一條畸形訊息打掛 | 高 | 5.6 Defensive Coding 規範第 1、2 條；UT6 自動驗證 |
| Mongoose 未限制 frame 大小，攻擊者送超大訊息造成 OOM | 中 | 5.6 第 4 條：`mgr.max_recv_size = 64KB` |
| 前端用 `innerHTML` 渲染訊息造成 XSS | 中 | 6.3 明訂：訊息渲染一律 `textContent`，code review 搜尋 `innerHTML` |
| Format string injection（誤把 user 輸入當 printf format） | 中 | 5.6 第 5 條 + 編譯時開 `-Wformat-security` |

## 10. 驗收標準 (Acceptance Criteria)
- [ ] CMake 可在 Windows (MSVC) 與 Linux (GCC/Clang) 上成功編譯，零 error
- [ ] `ctest --output-on-failure` 全部通過（UT1~UT9）
- [ ] 啟動 `chatroom_server` 後，瀏覽器打開 `http://localhost:<port>/` 可看到聊天室頁面
- [ ] 可透過 Lobby 頁建立新聊天室，取得 Room ID
- [ ] 第二個分頁可透過 Room ID 加入同一聊天室
- [ ] 兩個分頁可互傳文字訊息，訊息即時廣播
- [ ] 輸入空使用者名稱時，前端阻止送出並提示
- [ ] 輸入不存在的 Room ID 時，顯示「房間名錯誤」提示
- [ ] 送出畸形 JSON / 缺欄位 / 錯型別，server 不 crash

## 11. 相關資源 (References)
- Mongoose 官方文件：https://mongoose.ws/documentation/
- cJSON GitHub：https://github.com/DaveGamble/cJSON
- Google Test 官方文件：https://google.github.io/googletest/
- 後端設計與 WebSocket 協定 schema：詳見 [`PROTOCOL.md`](PROTOCOL.md)
