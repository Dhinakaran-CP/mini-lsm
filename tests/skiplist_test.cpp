#include <gtest/gtest.h>
#include "skiplist.h"

TEST(SkipListTest, BasicInsertionAndSearch) {
    SkipList list;
    list.Insert("apple", "pie");
    list.Insert("banana", "shake");
    list.Insert("mango", "sweet");
    list.Insert("orange", "juice");

    std::string val;
    EXPECT_TRUE(list.Search("apple", val));
    EXPECT_EQ(val, "pie");

    EXPECT_TRUE(list.Search("banana", val));
    EXPECT_EQ(val, "shake");

    EXPECT_TRUE(list.Search("mango", val));
    EXPECT_EQ(val, "sweet");

    EXPECT_TRUE(list.Search("orange", val));
    EXPECT_EQ(val, "juice");

    EXPECT_FALSE(list.Search("grape", val)); // Non-existent key
}

TEST(SkipListTest, InPlaceUpdate) {
    SkipList list;
    list.Insert("apple", "pie");
    std::string val;
    EXPECT_TRUE(list.Search("apple", val));
    EXPECT_EQ(val, "pie");

    // Overwrite value
    list.Insert("apple", "cider");
    EXPECT_TRUE(list.Search("apple", val));
    EXPECT_EQ(val, "cider");
}

TEST(SkipListTest, Deletion) {
    SkipList list;
    list.Insert("banana", "shake");

    // First delete must succeed
    EXPECT_TRUE(list.Delete("banana"));

    // Key must not exist anymore
    std::string val;
    EXPECT_FALSE(list.Search("banana", val));

    // Second delete on same key must return false
    EXPECT_FALSE(list.Delete("banana"));
}

int main(int argc, char **argv) {
    ::testing::InitGoogleTest(&argc, argv);
    return RUN_ALL_TESTS();
}
