cmake_minimum_required(VERSION 3.20)
project(vivotek_hw_chatroom LANGUAGES C CXX)
set(CMAKE_C_STANDARD 11)
set(CMAKE_C_STANDARD_REQUIRED ON)
set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)

# MSVC: UTF-8 source and execution charset
if(MSVC)
    add_compile_options(/utf-8)
endif()

# Windows: prevent GTest from overriding CRT settings
set(gtest_force_shared_crt ON CACHE BOOL "" FORCE)

# Third-party single-file libs
add_library(mongoose third_party/mongoose.c)
target_include_directories(mongoose PUBLIC third_party)
target_compile_definitions(mongoose PRIVATE MG_MAX_RECV_SIZE=65536)
if(WIN32)
    target_link_libraries(mongoose PRIVATE ws2_32)
endif()

add_library(cjson third_party/cJSON.c)
target_include_directories(cjson PUBLIC third_party)
target_compile_definitions(cjson PRIVATE CJSON_NESTING_LIMIT=4)

# Core logic library (C)
add_library(chatroom_lib
    src/chatroom_manager.c
    src/protocol.c
)
target_include_directories(chatroom_lib PUBLIC include)
target_link_libraries(chatroom_lib PRIVATE cjson)

# Server executable (C)
add_executable(chatroom_server src/main.c)
target_link_libraries(chatroom_server PRIVATE chatroom_lib mongoose)
if(WIN32)
    target_link_libraries(chatroom_server PRIVATE ws2_32)
endif()

# Tests
enable_testing()
add_subdirectory(tests)
