#include <gtest/gtest.h>
#include <cstring>

extern "C" {
#include "protocol.h"
}

/* ---- UT5: valid / invalid / empty JSON ---- */

TEST(ProtocolParse, ValidRoomCreate) {
    const char* json = R"({"type":"room_create","room":"","user":"alice","value":"create_req"})";
    protocol_msg_t msg;
    EXPECT_EQ(protocol_parse_client_msg(json, std::strlen(json), &msg), PROTOCOL_OK);
    EXPECT_EQ(msg.type, MSG_TYPE_ROOM_CREATE);
    EXPECT_STREQ(msg.user, "alice");
    EXPECT_EQ(msg.payload.status, MSG_STATUS_CREATE_REQ);
}

TEST(ProtocolParse, ValidRoomJoin) {
    const char* json = R"({"type":"room_join","room":"123456","user":"bob","value":"join_req"})";
    protocol_msg_t msg;
    EXPECT_EQ(protocol_parse_client_msg(json, std::strlen(json), &msg), PROTOCOL_OK);
    EXPECT_EQ(msg.type, MSG_TYPE_ROOM_JOIN);
    EXPECT_STREQ(msg.room, "123456");
    EXPECT_EQ(msg.payload.status, MSG_STATUS_JOIN_REQ);
}

TEST(ProtocolParse, ValidMsg) {
    const char* json = R"({"type":"msg","room":"123456","user":"alice","value":"hello"})";
    protocol_msg_t msg;
    EXPECT_EQ(protocol_parse_client_msg(json, std::strlen(json), &msg), PROTOCOL_OK);
    EXPECT_EQ(msg.type, MSG_TYPE_MSG);
    EXPECT_STREQ(msg.payload.text, "hello");
}

TEST(ProtocolParse, ValidKeepAlive) {
    const char* json = R"({"type":"keep_alive","room":"","user":"","value":"ping"})";
    protocol_msg_t msg;
    EXPECT_EQ(protocol_parse_client_msg(json, std::strlen(json), &msg), PROTOCOL_OK);
    EXPECT_EQ(msg.type, MSG_TYPE_KEEP_ALIVE);
    EXPECT_EQ(msg.payload.status, MSG_STATUS_PING);
}

TEST(ProtocolParse, NullInput) {
    protocol_msg_t msg;
    EXPECT_EQ(protocol_parse_client_msg(NULL, 0, &msg), PROTOCOL_ERR_NULL_INPUT);
}

TEST(ProtocolParse, EmptyString) {
    protocol_msg_t msg;
    EXPECT_EQ(protocol_parse_client_msg("", 0, &msg), PROTOCOL_ERR_NULL_INPUT);
}

TEST(ProtocolParse, GarbageBytes) {
    const char* garbage = "\xff\xfe\x00\x01garbage";
    protocol_msg_t msg;
    EXPECT_EQ(protocol_parse_client_msg(garbage, 8, &msg), PROTOCOL_ERR_INVALID_JSON);
}

/* ---- UT6: malicious input ---- */

TEST(ProtocolParse, EmptyObject) {
    const char* json = "{}";
    protocol_msg_t msg;
    EXPECT_EQ(protocol_parse_client_msg(json, std::strlen(json), &msg),
              PROTOCOL_ERR_MISSING_FIELD);
}

TEST(ProtocolParse, WrongFieldType) {
    const char* json = R"({"type":"msg","room":"123456","user":42,"value":"hi"})";
    protocol_msg_t msg;
    EXPECT_EQ(protocol_parse_client_msg(json, std::strlen(json), &msg),
              PROTOCOL_ERR_WRONG_TYPE);
}

TEST(ProtocolParse, TextTooLong) {
    /* 65 chars in value — exceeds 64 limit */
    const char* json = R"({"type":"msg","room":"123456","user":"alice","value":"12345678901234567890123456789012345678901234567890123456789012345"})";
    protocol_msg_t msg;
    EXPECT_EQ(protocol_parse_client_msg(json, std::strlen(json), &msg),
              PROTOCOL_ERR_TEXT_TOO_LONG);
}

/* ---- UT9: unknown type ---- */

TEST(ProtocolParse, UnknownType) {
    const char* json = R"({"type":"foo_bar","room":"","user":"","value":"x"})";
    protocol_msg_t msg;
    EXPECT_EQ(protocol_parse_client_msg(json, std::strlen(json), &msg),
              PROTOCOL_ERR_UNKNOWN_TYPE);
}

/* server-only type from client is rejected */
TEST(ProtocolParse, ServerOnlyTypeRoomLeave) {
    const char* json = R"({"type":"room_leave","room":"123456","user":"bob","value":"user_leave"})";
    protocol_msg_t msg;
    EXPECT_EQ(protocol_parse_client_msg(json, std::strlen(json), &msg),
              PROTOCOL_ERR_UNKNOWN_TYPE);
}

TEST(ProtocolParse, ServerOnlyTypeError) {
    const char* json = R"({"type":"error","room":"","user":"","value":"invalid_json"})";
    protocol_msg_t msg;
    EXPECT_EQ(protocol_parse_client_msg(json, std::strlen(json), &msg),
              PROTOCOL_ERR_UNKNOWN_TYPE);
}

/* mismatched type-value combo */
TEST(ProtocolParse, MismatchedTypeValue) {
    const char* json = R"({"type":"room_create","room":"","user":"alice","value":"join_req"})";
    protocol_msg_t msg;
    EXPECT_EQ(protocol_parse_client_msg(json, std::strlen(json), &msg),
              PROTOCOL_ERR_UNKNOWN_STATUS);
}

/* ---- build_response ---- */

TEST(ProtocolBuild, BuildRoomCreateOk) {
    protocol_msg_t msg;
    memset(&msg, 0, sizeof(msg));
    msg.type = MSG_TYPE_ROOM_CREATE;
    std::snprintf(msg.room, PROTOCOL_ROOM_SIZE, "345678");
    std::snprintf(msg.user, PROTOCOL_USER_SIZE, "alice");
    msg.payload.status = MSG_STATUS_CREATE_OK;

    char buf[256];
    EXPECT_EQ(protocol_build_response(&msg, buf, sizeof(buf)), PROTOCOL_OK);
    EXPECT_NE(std::strstr(buf, "\"room_create\""), nullptr);
    EXPECT_NE(std::strstr(buf, "\"create_ok\""),   nullptr);
    EXPECT_NE(std::strstr(buf, "\"345678\""),       nullptr);
}

TEST(ProtocolBuild, BuildMsgEcho) {
    protocol_msg_t msg;
    memset(&msg, 0, sizeof(msg));
    msg.type = MSG_TYPE_MSG;
    std::snprintf(msg.room, PROTOCOL_ROOM_SIZE, "123456");
    std::snprintf(msg.user, PROTOCOL_USER_SIZE, "bob");
    std::snprintf(msg.payload.text, PROTOCOL_TEXT_SIZE, "hello");

    char buf[256];
    EXPECT_EQ(protocol_build_response(&msg, buf, sizeof(buf)), PROTOCOL_OK);
    EXPECT_NE(std::strstr(buf, "\"hello\""), nullptr);
}

TEST(ProtocolBuild, BufferTooSmall) {
    protocol_msg_t msg;
    memset(&msg, 0, sizeof(msg));
    msg.type = MSG_TYPE_KEEP_ALIVE;
    msg.payload.status = MSG_STATUS_PONG;

    char buf[4];
    EXPECT_EQ(protocol_build_response(&msg, buf, sizeof(buf)),
              PROTOCOL_ERR_BUILD_FAIL);
}
