#include "index/bplus_tree.h"
#include <gtest/gtest.h>
#include <algorithm>
#include <random>
#include <set>
#include <utility>
#include <vector>

namespace {
class RecordingSink : public PageSink {
public:
    std::vector<std::pair<PageId, bool>> accesses;
    void Access(PageId page, bool write) override {
        accesses.emplace_back(page, write);
    }
};
}

TEST(BPlusTree, TinyTraceStructureAndAccesses) {
    RecordingSink sink;
    BPlusTree tree(sink);
    EXPECT_TRUE(sink.accesses.empty());
    for (int key = 1; key <= 17; ++key) tree.Insert(key);
    EXPECT_TRUE(tree.Get(9));
    EXPECT_EQ(tree.Range(5, 12), 8);
    tree.Delete(6);
    EXPECT_FALSE(tree.Get(6));
    EXPECT_EQ(tree.Height(), 3);
    EXPECT_EQ(tree.Nodes(), 9);
    EXPECT_EQ(tree.LeafSplits(), 5);
    EXPECT_EQ(tree.InternalSplits(), 1);
    EXPECT_EQ(sink.accesses.size(), 56u);
    EXPECT_EQ(sink.accesses.front(), std::make_pair(PageId{1}, true));
    EXPECT_EQ(sink.accesses.back(), std::make_pair(PageId{2}, false));
}

TEST(BPlusTree, LazyDeleteAndReinsert) {
    RecordingSink sink;
    BPlusTree tree(sink);
    for (long long key = 0; key < 40; ++key) tree.Insert(key);
    int nodes = tree.Nodes();
    for (long long key = 0; key < 40; ++key) tree.Delete(key);
    EXPECT_EQ(tree.Nodes(), nodes);
    EXPECT_EQ(tree.Range(-100, 100), 0);
    tree.Insert(5);
    tree.Insert(5);
    EXPECT_TRUE(tree.Get(5));
    EXPECT_EQ(tree.Range(5, 5), 1);
}

TEST(BPlusTree, MatchesSetWithMixedOperations) {
    RecordingSink sink;
    BPlusTree tree(sink);
    std::set<long long> reference;
    std::mt19937 random(12345);
    for (int i = 0; i < 5000; ++i) {
        long long key = static_cast<long long>(random() % 2000) - 1000;
        switch (random() % 4) {
        case 0:
            tree.Insert(key);
            reference.insert(key);
            break;
        case 1:
            tree.Delete(key);
            reference.erase(key);
            break;
        case 2:
            EXPECT_EQ(tree.Get(key), reference.count(key) != 0);
            break;
        default:
            long long hi = key + 20;
            EXPECT_EQ(tree.Range(key, hi),
                      std::distance(reference.lower_bound(key), reference.upper_bound(hi)));
        }
    }
}
