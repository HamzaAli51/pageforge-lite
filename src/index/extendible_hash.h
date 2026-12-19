#pragma once

#include "../page_sink.h"

#include <algorithm>
#include <cstdint>
#include <memory>
#include <unordered_map>
#include <vector>

// A small extendible hash index. Each bucket and the directory has a page ID;
// the PageSink records the page touches made by index operations.
class ExtendibleHash {
    using Key = long long;
    static constexpr std::size_t BucketCapacity = 4;

    struct Bucket {
        int local_depth;
        std::vector<Key> keys;

        explicit Bucket(int depth) : local_depth(depth) {}
    };

    PageSink& sink_;
    int global_depth_ = 1;
    std::vector<PageId> directory_{1, 2};
    std::unordered_map<PageId, std::unique_ptr<Bucket>> buckets_;
    PageId next_page_id_ = 3;
    int splits_ = 0;
    int doublings_ = 0;

    std::size_t DirectoryIndex(Key key) const {
        // Converting to unsigned preserves the low bits for negative keys too.
        const std::uint64_t bits = static_cast<std::uint64_t>(key);
        const std::uint64_t mask = global_depth_ == 64
            ? ~std::uint64_t{0}
            : ((std::uint64_t{1} << global_depth_) - 1);
        return static_cast<std::size_t>(bits & mask);
    }

    Bucket& BucketFor(Key key) {
        return *buckets_.at(directory_.at(DirectoryIndex(key)));
    }

    static bool Contains(const Bucket& bucket, Key key) {
        return std::find(bucket.keys.begin(), bucket.keys.end(), key) != bucket.keys.end();
    }

    void Split(PageId old_page) {
        Bucket& old_bucket = *buckets_.at(old_page);
        const int old_depth = old_bucket.local_depth;

        if (old_depth == global_depth_) {
            const std::size_t old_size = directory_.size();
            directory_.resize(old_size * 2);
            for (std::size_t i = 0; i < old_size; ++i) {
                directory_[i + old_size] = directory_[i];
            }
            ++global_depth_;
            ++doublings_;
        }

        const PageId new_page = next_page_id_++;
        auto new_bucket = std::make_unique<Bucket>(old_depth + 1);
        const std::uint64_t split_bit = std::uint64_t{1} << old_depth;

        auto key = old_bucket.keys.begin();
        while (key != old_bucket.keys.end()) {
            if ((static_cast<std::uint64_t>(*key) & split_bit) != 0) {
                new_bucket->keys.push_back(*key);
                key = old_bucket.keys.erase(key);
            } else {
                ++key;
            }
        }
        old_bucket.local_depth = old_depth + 1;
        buckets_.emplace(new_page, std::move(new_bucket));

        for (std::size_t i = 0; i < directory_.size(); ++i) {
            if (directory_[i] == old_page && (i & split_bit) != 0) {
                directory_[i] = new_page;
            }
        }
        ++splits_;

        // The assignment specifies this write order exactly.
        sink_.Access(old_page, true);
        sink_.Access(new_page, true);
        sink_.Access(0, true);
    }

public:
    explicit ExtendibleHash(PageSink& sink) : sink_(sink) {
        buckets_.emplace(1, std::make_unique<Bucket>(1));
        buckets_.emplace(2, std::make_unique<Bucket>(1));
        // Initial pages are created without generating page accesses.
    }

    void Insert(Key key) {
        for (;;) {
            sink_.Access(0, false);
            const PageId bucket_page = directory_.at(DirectoryIndex(key));
            Bucket& bucket = *buckets_.at(bucket_page);

            if (Contains(bucket, key)) {
                sink_.Access(bucket_page, true);
                return;
            }
            if (bucket.keys.size() < BucketCapacity) {
                auto pos = std::lower_bound(bucket.keys.begin(), bucket.keys.end(), key);
                bucket.keys.insert(pos, key);
                sink_.Access(bucket_page, true);
                return;
            }

            Split(bucket_page);
            // Retry from the directory after a split, as required by the brief.
        }
    }

    bool Get(Key key) {
        sink_.Access(0, false);
        const PageId bucket_page = directory_.at(DirectoryIndex(key));
        sink_.Access(bucket_page, false);
        return Contains(*buckets_.at(bucket_page), key);
    }

    void Delete(Key key) {
        sink_.Access(0, false);
        const PageId bucket_page = directory_.at(DirectoryIndex(key));
        Bucket& bucket = *buckets_.at(bucket_page);
        auto pos = std::find(bucket.keys.begin(), bucket.keys.end(), key);
        const bool found = pos != bucket.keys.end();
        sink_.Access(bucket_page, found);
        if (found) bucket.keys.erase(pos);
        // Buckets do not merge, and the directory does not shrink.
    }

    int GlobalDepth() const { return global_depth_; }
    int Buckets() const { return static_cast<int>(buckets_.size()); }
    int Splits() const { return splits_; }
    int Doublings() const { return doublings_; }
};
