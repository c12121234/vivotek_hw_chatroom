# Chatroom MVP

WebSocket multi-user chatroom built with C (Mongoose + cJSON) backend and vanilla JS frontend. Designed as a 1-hour sprint demo.

## Features

- Create / join rooms by 6-digit Room ID
- Real-time text broadcast to all members in the same room
- Keep-alive heartbeat with timeout detection
- Single-page frontend (lobby + chatroom view switching)

## Build & Run

```bash
cmake -B build -DCMAKE_BUILD_TYPE=Debug
# MinGW 使用者需指定 generator: cmake -B build -G "MinGW Makefiles" -DCMAKE_BUILD_TYPE=Debug
cmake --build build
cd build && ctest --output-on-failure   # 29 tests
cd ..
./build/chatroom_server                 # http://localhost:8080 (須從專案根目錄啟動，server 以 web/ 為靜態檔根目錄)
```

## Project Structure

```
include/          Public headers (protocol.h, chatroom_manager.h)
src/              C source (chatroom_manager.c, protocol.c, main.c)
web/              Frontend (index.html)
tests/            Google Test (C++)
third_party/      Mongoose + cJSON (single-file drop-in)
```

## Tech Stack

| Layer    | Choice                     |
|----------|----------------------------|
| Backend  | C11, Mongoose, cJSON       |
| Frontend | HTML + Vanilla JS          |
| Build    | CMake >= 3.20              |
| Test     | Google Test (FetchContent)  |

## Protocol

All messages are JSON with 4 string fields: `type`, `room`, `user`, `value`. See [PROTOCOL.md](PROTOCOL.md) for details.
