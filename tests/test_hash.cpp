#include "../src/index/extendible_hash.h"

#include <gtest/gtest.h>

#include <fstream>
#include <sstream>
#include <string>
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

struct TinyRun {
    int global_depth = 0;
    int buckets = 0;
    int splits = 0;
    int doublings = 0;
    long long gets_found = 0;
};

bool RunTinyHash(ExtendibleHash& index, TinyRun& result) {
    std::ifstream input("traces/idx_tiny_hash.ops");
    if (!input) return false;

    std::string line;
    while (std::getline(input, line)) {
        const std::size_t first = line.find_first_not_of(" \t\r");
        if (first == std::string::npos || line[first] == '#') continue;
        std::istringstream row(line);
        char operation;
        long long key;
        if (!(row >> operation >> key)) return false;
        if (operation == 'I') index.Insert(key);
        else if (operation == 'G') result.gets_found += index.Get(key) ? 1 : 0;
        else if (operation == 'D') index.Delete(key);
        else return false;
    }

    result.global_depth = index.GlobalDepth();
    result.buckets = index.Buckets();
    result.splits = index.Splits();
    result.doublings = index.Doublings();
    return true;
}

bool ReadExpectedAccesses(std::vector<std::pair<PageId, bool>>& expected) {
    std::ifstream input("expected/idx_tiny_hash_page_accesses.txt");
    if (!input) return false;

    std::string line;
    while (std::getline(input, line)) {
        const std::size_t first = line.find_first_not_of(" \t\r");
        if (first == std::string::npos || line[first] == '#') continue;
        std::istringstream row(line);
        PageId page;
        char mode;
        if (!(row >> page >> mode) || (mode != 'R' && mode != 'W')) return false;
        expected.emplace_back(page, mode == 'W');
    }
    return true;
}

} // namespace

TEST(ExtendibleHash, TinyTraceMatchesStructureAndPageAccesses) {
    RecordingSink sink;
    ExtendibleHash index(sink);
    TinyRun result;

    ASSERT_TRUE(RunTinyHash(index, result));
    std::vector<std::pair<PageId, bool>> expected;
    ASSERT_TRUE(ReadExpectedAccesses(expected));

    EXPECT_EQ(result.global_depth, 3);
    EXPECT_EQ(result.buckets, 4);
    EXPECT_EQ(result.splits, 2);
    EXPECT_EQ(result.doublings, 2);
    EXPECT_EQ(result.gets_found, 1);
    EXPECT_EQ(sink.accesses.size(), 30u);
    EXPECT_EQ(sink.accesses, expected);
}

TEST(ExtendibleHash, DuplicateInsertAndDeleteDoNotSplitOrMerge) {
    RecordingSink sink;
    ExtendibleHash index(sink);

    index.Insert(4);
    index.Insert(4);
    EXPECT_TRUE(index.Get(4));
    index.Delete(4);
    EXPECT_FALSE(index.Get(4));
    EXPECT_EQ(index.GlobalDepth(), 1);
    EXPECT_EQ(index.Buckets(), 2);
    EXPECT_EQ(index.Splits(), 0);
    EXPECT_EQ(index.Doublings(), 0);
}
