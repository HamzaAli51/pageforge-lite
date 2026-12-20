#pragma once
#include "policy.h"
#include <unordered_map>

// LRU-2. Evict the page whose 2nd-most-recent access is oldest.
// A page seen only once has "infinite" backward distance, so it goes first.
// That is why LRU-2 resists scans: one-touch pages never outrank re-used pages.
// The access counter ticks once per RecordAccess (= trace line number).
class Lru2Policy : public Policy {
public:
    explicit Lru2Policy(size_t /*frames*/) {}

    void RecordAccess(PageId page) override {
        ++clock_;
        auto it = hist_.find(page);
        if (it == hist_.end()) {
            hist_[page] = {clock_, 0};     // prev == 0 means "no 2nd access yet"
        } else {
            it->second.prev = it->second.last;
            it->second.last = clock_;
        }
    }

    PageId Evict() override {
        // Smallest (prev, last) wins: prev==0 pages first; ties -> oldest last (LRU).
        // CHECK THE BRIEF for its exact tie-break among single-access pages.
        PageId victim = 0;
        bool have = false;
        long long bp = 0, bl = 0;
        for (const auto& [pg, h] : hist_) {
            if (!have || h.prev < bp || (h.prev == bp && h.last < bl)) {
                victim = pg; bp = h.prev; bl = h.last; have = true;
            }
        }
        return victim;
    }

    void Remove(PageId page) override { hist_.erase(page); }
    size_t Size() const override { return hist_.size(); }

private:
    struct Hist { long long last = 0, prev = 0; };
    std::unordered_map<PageId, Hist> hist_;
    long long clock_ = 0;
};
