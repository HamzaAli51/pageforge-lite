#include "buffer_pool.h"
#include "index/extendible_hash.h"
#include "policy.h"

#if __has_include("index/bplus_tree.h")
#include "index/bplus_tree.h"
#define PAGEFORGE_HAS_BPLUS_TREE 1
#else
#define PAGEFORGE_HAS_BPLUS_TREE 0
#endif

#include <cstdio>
#include <cstdlib>
#include <fstream>
#include <iostream>
#include <memory>
#include <sstream>
#include <string>
#include <vector>

namespace {

struct Operation {
    char kind;
    long long first;
    long long second = 0;
};

class IndexSink : public PageSink {
public:
    IndexSink(BufferPool& pool, bool dump) : pool_(pool), dump_(dump) {}

    void Access(PageId page, bool write) override {
        ++accesses_;
        if (dump_) {
            std::cout << page << (write ? " W\n" : " R\n");
        }
        pool_.Access(page, write);
    }

    long long Accesses() const { return accesses_; }

private:
    BufferPool& pool_;
    bool dump_;
    long long accesses_ = 0;
};

bool ReadOperations(const std::string& path, std::vector<Operation>& operations) {
    std::ifstream input(path);
    if (!input) {
        std::cerr << "cannot read operations file: " << path << '\n';
        return false;
    }

    std::string line;
    std::size_t line_number = 0;
    while (std::getline(input, line)) {
        ++line_number;
        const std::size_t first_char = line.find_first_not_of(" \t\r");
        if (first_char == std::string::npos || line[first_char] == '#') continue;

        std::istringstream row(line);
        Operation op{};
        if (!(row >> op.kind)) {
            std::cerr << "invalid operation at line " << line_number << '\n';
            return false;
        }

        if (op.kind == 'S') {
            if (!(row >> op.first >> op.second)) {
                std::cerr << "range operation needs two keys at line " << line_number << '\n';
                return false;
            }
        } else if (op.kind == 'I' || op.kind == 'G' || op.kind == 'D') {
            if (!(row >> op.first)) {
                std::cerr << "operation needs a key at line " << line_number << '\n';
                return false;
            }
        } else {
            std::cerr << "unknown operation at line " << line_number << '\n';
            return false;
        }

        std::string extra;
        if (row >> extra) {
            std::cerr << "unexpected extra value at line " << line_number << '\n';
            return false;
        }
        operations.push_back(op);
    }
    return true;
}

bool HasRangeOperations(const std::vector<Operation>& operations) {
    for (const Operation& op : operations) {
        if (op.kind == 'S') return true;
    }
    return false;
}

void PrintBufferStats(const std::string& policy_name, std::size_t frames,
                      const Stats& stats) {
    const long long total = stats.hits + stats.misses;
    const double ratio = total == 0
        ? 0.0
        : static_cast<double>(stats.hits) / static_cast<double>(total);
    std::printf("%s,%zu,%lld,%lld,%lld,%lld,%.4f\n", policy_name.c_str(), frames,
                stats.hits, stats.misses, stats.evictions, stats.writebacks, ratio);
}

bool ParseFrames(const char* value, std::size_t& frames) {
    if (value[0] == '-') return false;
    char* end = nullptr;
    const unsigned long long parsed = std::strtoull(value, &end, 10);
    if (value[0] == '\0' || end == value || *end != '\0' || parsed == 0 ||
        parsed > static_cast<unsigned long long>(static_cast<std::size_t>(-1))) {
        return false;
    }
    frames = static_cast<std::size_t>(parsed);
    return true;
}

} // namespace

int main(int argc, char** argv) {
    if (argc != 5 && argc != 6) {
        std::cerr << "usage: index_sim <ops_file> <hash|btree> <frames> <policy> [--dump]\n";
        return 1;
    }

    const std::string index_name = argv[2];
    const std::string policy_name = argv[4];
    const bool dump = argc == 6 && std::string(argv[5]) == "--dump";
    if (argc == 6 && !dump) {
        std::cerr << "unknown option: " << argv[5] << '\n';
        return 1;
    }
    if (index_name != "hash" && index_name != "btree") {
        std::cerr << "index must be 'hash' or 'btree'\n";
        return 1;
    }

    std::size_t frames = 0;
    if (!ParseFrames(argv[3], frames)) {
        std::cerr << "frames must be a positive integer\n";
        return 1;
    }

    std::vector<Operation> operations;
    if (!ReadOperations(argv[1], operations)) return 1;
    if (index_name == "hash" && HasRangeOperations(operations)) {
        std::cerr << "range scans are supported only by the B+tree\n";
        return 1;
    }

    std::unique_ptr<Policy> policy = MakePolicy(policy_name, frames);
    if (!policy) {
        std::cerr << "unknown policy: " << policy_name << '\n';
        return 1;
    }

    BufferPool pool(frames, std::move(policy));
    IndexSink sink(pool, dump);

    if (index_name == "hash") {
        ExtendibleHash index(sink);
        long long gets_found = 0;
        for (const Operation& op : operations) {
            if (op.kind == 'I') index.Insert(op.first);
            else if (op.kind == 'G') gets_found += index.Get(op.first) ? 1 : 0;
            else if (op.kind == 'D') index.Delete(op.first);
        }
        std::cout << "hash," << index.GlobalDepth() << ',' << index.Buckets() << ','
                  << index.Splits() << ',' << index.Doublings() << ',' << gets_found
                  << ',' << sink.Accesses() << '\n';
    } else {
#if PAGEFORGE_HAS_BPLUS_TREE
        BPlusTree index(sink);
        long long gets_found = 0;
        long long range_keys = 0;
        for (const Operation& op : operations) {
            if (op.kind == 'I') index.Insert(op.first);
            else if (op.kind == 'G') gets_found += index.Get(op.first) ? 1 : 0;
            else if (op.kind == 'D') index.Delete(op.first);
            else if (op.kind == 'S') range_keys += index.Range(op.first, op.second);
        }
        std::cout << "btree," << index.Height() << ',' << index.Nodes() << ','
                  << index.LeafSplits() << ',' << index.InternalSplits() << ','
                  << gets_found << ',' << range_keys << ',' << sink.Accesses() << '\n';
#else
        std::cerr << "B+tree support is unavailable: src/index/bplus_tree.h was not found\n";
        return 1;
#endif
    }

    PrintBufferStats(policy_name, frames, pool.stats());
    return 0;
}
