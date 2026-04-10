#include <gtest/gtest.h>
#include <cstring>

extern "C" {
#include "chatroom_manager.h"
}

class ChatroomManagerTest : public ::testing::Test {
protected:
    chatroom_manager_t mgr;
    void SetUp() override { chatroom_init(&mgr); }
};

/* UT1: consecutive rooms get different IDs */
TEST_F(ChatroomManagerTest, CreateTwoRoomsUniqueId) {
    char id1[PROTOCOL_ROOM_SIZE], id2[PROTOCOL_ROOM_SIZE];
    EXPECT_EQ(chatroom_create_room(&mgr, "alice", id1), CHATROOM_OK);
    EXPECT_EQ(chatroom_create_room(&mgr, "bob",   id2), CHATROOM_OK);
    EXPECT_STRNE(id1, id2);
    EXPECT_EQ(mgr.room_count, 2);
}

/* UT2: join existing room, member appears in get_members */
TEST_F(ChatroomManagerTest, JoinRoomSuccess) {
    char id[PROTOCOL_ROOM_SIZE];
    ASSERT_EQ(chatroom_create_room(&mgr, "alice", id), CHATROOM_OK);
    EXPECT_EQ(chatroom_join_room(&mgr, id, "bob"), CHATROOM_OK);

    int count = 0;
    auto members = chatroom_get_members(&mgr, id, &count);
    EXPECT_EQ(count, 2);
    ASSERT_NE(members, nullptr);

    bool found_alice = false, found_bob = false;
    for (int i = 0; i < count; ++i) {
        if (std::strcmp(members[i], "alice") == 0) found_alice = true;
        if (std::strcmp(members[i], "bob")   == 0) found_bob = true;
    }
    EXPECT_TRUE(found_alice);
    EXPECT_TRUE(found_bob);
}

/* UT3: join non-existent room returns ROOM_NOT_FOUND */
TEST_F(ChatroomManagerTest, JoinNonExistentRoom) {
    EXPECT_EQ(chatroom_join_room(&mgr, "999999", "bob"),
              CHATROOM_ERR_ROOM_NOT_FOUND);
}

/* UT4: leave room, member no longer in get_members */
TEST_F(ChatroomManagerTest, LeaveRoomSuccess) {
    char id[PROTOCOL_ROOM_SIZE];
    ASSERT_EQ(chatroom_create_room(&mgr, "alice", id), CHATROOM_OK);
    ASSERT_EQ(chatroom_join_room(&mgr, id, "bob"), CHATROOM_OK);
    EXPECT_EQ(chatroom_leave_room(&mgr, id, "bob"), CHATROOM_OK);

    int count = 0;
    auto members = chatroom_get_members(&mgr, id, &count);
    EXPECT_EQ(count, 1);
    ASSERT_NE(members, nullptr);
    EXPECT_STREQ(members[0], "alice");
}

/* UT4 supplement: room destroyed when last member leaves */
TEST_F(ChatroomManagerTest, RoomDestroyedWhenEmpty) {
    char id[PROTOCOL_ROOM_SIZE];
    ASSERT_EQ(chatroom_create_room(&mgr, "alice", id), CHATROOM_OK);
    EXPECT_EQ(mgr.room_count, 1);
    EXPECT_EQ(chatroom_leave_room(&mgr, id, "alice"), CHATROOM_OK);
    EXPECT_EQ(mgr.room_count, 0);
}

/* UT7: empty username returns INVALID_NAME */
TEST_F(ChatroomManagerTest, CreateEmptyUsername) {
    char id[PROTOCOL_ROOM_SIZE];
    EXPECT_EQ(chatroom_create_room(&mgr, "", id), CHATROOM_ERR_INVALID_NAME);
}

/* UT7: username over 16 chars returns INVALID_NAME */
TEST_F(ChatroomManagerTest, CreateTooLongUsername) {
    char id[PROTOCOL_ROOM_SIZE];
    EXPECT_EQ(chatroom_create_room(&mgr, "12345678901234567", id),
              CHATROOM_ERR_INVALID_NAME);
}

/* UT7: join with invalid username */
TEST_F(ChatroomManagerTest, JoinEmptyUsername) {
    char id[PROTOCOL_ROOM_SIZE];
    ASSERT_EQ(chatroom_create_room(&mgr, "alice", id), CHATROOM_OK);
    EXPECT_EQ(chatroom_join_room(&mgr, id, ""), CHATROOM_ERR_INVALID_NAME);
}

/* UT8: duplicate username in same room returns REUSE_NAME */
TEST_F(ChatroomManagerTest, JoinDuplicateUsername) {
    char id[PROTOCOL_ROOM_SIZE];
    ASSERT_EQ(chatroom_create_room(&mgr, "alice", id), CHATROOM_OK);
    EXPECT_EQ(chatroom_join_room(&mgr, id, "alice"), CHATROOM_ERR_REUSE_NAME);
}

/* leave non-existent room */
TEST_F(ChatroomManagerTest, LeaveNonExistentRoom) {
    EXPECT_EQ(chatroom_leave_room(&mgr, "999999", "alice"),
              CHATROOM_ERR_ROOM_NOT_FOUND);
}

/* leave room user not in */
TEST_F(ChatroomManagerTest, LeaveUserNotInRoom) {
    char id[PROTOCOL_ROOM_SIZE];
    ASSERT_EQ(chatroom_create_room(&mgr, "alice", id), CHATROOM_OK);
    EXPECT_EQ(chatroom_leave_room(&mgr, id, "bob"),
              CHATROOM_ERR_USER_NOT_IN_ROOM);
}

/* get_members on non-existent room returns NULL */
TEST_F(ChatroomManagerTest, GetMembersNonExistent) {
    int count = 99;
    auto members = chatroom_get_members(&mgr, "999999", &count);
    EXPECT_EQ(members, nullptr);
    EXPECT_EQ(count, 0);
}
