#include "bplus_tree.hpp"
#include <gtest/gtest.h>

TEST(BPlusTree, TinyStructureAndLazyDelete) {
    BPlusTree tree;
    for (int i = 1; i <= 17; ++i) tree.insert(i);
    EXPECT_TRUE(tree.get(9));
    EXPECT_EQ(tree.range(5, 12), (std::vector<int>{5, 6, 7, 8, 9, 10, 11, 12}));
    EXPECT_TRUE(tree.erase(6));
    EXPECT_FALSE(tree.get(6));
    auto s = tree.stats();
    EXPECT_EQ(s.height, 3);
    EXPECT_EQ(s.nodes, 9);
    EXPECT_EQ(s.leaf_splits, 5);
    EXPECT_EQ(s.internal_splits, 1);
    EXPECT_EQ(s.gets_found, 1);
    EXPECT_EQ(s.range_keys, 8);
    EXPECT_EQ(s.accesses, 56);
}

TEST(BPlusTree, DuplicatesAndEmptyLeaves) {
    BPlusTree tree;
    for (int i = 0; i < 30; ++i) tree.insert(i);
    tree.insert(5);
    for (int i = 0; i < 20; ++i) EXPECT_TRUE(tree.erase(i));
    EXPECT_FALSE(tree.erase(5));
    EXPECT_EQ(tree.range(0, 29), (std::vector<int>{20,21,22,23,24,25,26,27,28,29}));
    tree.insert(5);
    EXPECT_TRUE(tree.get(5));
}
