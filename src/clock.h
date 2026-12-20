#pragma once
#include "policy.h"
#include <unordered_map>
#include <vector>

// Clock (second-chance). A ring of `frames` slots, one reference bit per slot,
// and a hand that sweeps around the ring.
//   * hit            -> set the page's reference bit to 1
//   * Evict()        -> sweep: bit==1 -> clear it, advance; bit==0 -> victim
//   * load (new page)-> goes into a free slot at/after the hand, then hand moves past it
class ClockPolicy : public Policy {
public:
    // CHECK THE BRIEF: does a freshly loaded page start with ref bit 1 or 0?
    // This one constant changes the hit counts. Change it here only.
    static constexpr char kInitialRef = 1;

    explicit ClockPolicy(size_t frames)
        : n_(frames), slot_(frames, 0), ref_(frames, 0), used_(frames, 0) {}

    void RecordAccess(PageId page) override {
        auto it = pos_.find(page);
        if (it != pos_.end()) {            // hit: give it a second chance
            ref_[it->second] = 1;
            return;
        }
        // load: find a free slot starting at the hand
        size_t i = hand_;
        while (used_[i]) i = (i + 1) % n_;
        slot_[i] = page;
        used_[i] = 1;
        ref_[i] = kInitialRef;
        pos_[page] = i;
        ++size_;
        hand_ = (i + 1) % n_;              // hand moves PAST the new page
    }

    PageId Evict() override {
        // Terminates within 2 sweeps: the first sweep clears every bit.
        while (true) {
            if (used_[hand_] && !ref_[hand_]) return slot_[hand_];
            ref_[hand_] = 0;
            hand_ = (hand_ + 1) % n_;
        }
    }

    void Remove(PageId page) override {
        auto it = pos_.find(page);
        if (it == pos_.end()) return;
        used_[it->second] = 0;
        hand_ = it->second;                // new page will take this exact slot
        pos_.erase(it);
        --size_;
    }

    size_t Size() const override { return size_; }

private:
    size_t n_;
    std::vector<PageId> slot_;
    std::vector<char> ref_, used_;
    std::unordered_map<PageId, size_t> pos_;
    size_t hand_ = 0;
    size_t size_ = 0;
};
