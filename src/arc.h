#pragma once
#include "policy.h"
#include <algorithm>
#include <list>
#include <unordered_map>

// ARC (Megiddo & Modha). Four lists, front = MRU, back = LRU:
//   T1 resident, seen once      T2 resident, seen 2+ times
//   B1 ghost (ids only) evicted from T1     B2 ghost evicted from T2
// p = target size of T1. A hit in B1 means "recency is too small" -> grow p.
// A hit in B2 means "frequency is too small" -> shrink p.
//
// How the paper's steps map onto the Policy contract:
//   OnMiss(x)       : adapt p, ghost trimming (case IV bookkeeping)
//   Evict()         : the paper's REPLACE (choose T1 back or T2 back)
//   Remove(victim)  : victim goes to the matching ghost list
//   RecordAccess(x) : hit -> move to T2 front; load -> T2 if x was a ghost, else T1
class ArcPolicy : public Policy {
    enum Where { NONE, IN_T1, IN_T2, IN_B1, IN_B2 };
public:
    explicit ArcPolicy(size_t frames) : c_(frames) {}

    void OnMiss(PageId x) override {
        missInB2_ = false;
        dropNoGhost_ = false;
        Where w = where(x);
        if (w == IN_B1) {
            // Brief: p is a decimal; ratio is real division, at least 1, p capped at c.
            double d = std::max(1.0, (double)b2_.size() / (double)b1_.size());
            p_ = std::min((double)c_, p_ + d);
        } else if (w == IN_B2) {
            double d = std::max(1.0, (double)b1_.size() / (double)b2_.size());
            p_ = std::max(0.0, p_ - d);                // floored at 0
            missInB2_ = true;
        } else {                            // brand-new page (paper's case IV)
            size_t l1 = t1_.size() + b1_.size();
            size_t total = l1 + t2_.size() + b2_.size();
            if (l1 == c_) {
                if (t1_.size() < c_) dropBack(b1_, IN_B1);
                else dropNoGhost_ = true;   // T1 full, B1 empty: victim leaves with no ghost
            } else if (total >= c_) {
                if (total == 2 * c_) dropBack(b2_, IN_B2);
            }
        }
    }

    void RecordAccess(PageId x) override {
        Where w = where(x);
        if (w == IN_T1) {                   // 2nd touch: promote to T2
            t1_.erase(it_[x]); t2_.push_front(x); it_[x] = t2_.begin(); loc_[x] = IN_T2;
        } else if (w == IN_T2) {            // refresh in T2
            t2_.erase(it_[x]); t2_.push_front(x); it_[x] = t2_.begin();
        } else {                            // load
            if (w == IN_B1) b1_.erase(it_[x]);
            else if (w == IN_B2) b2_.erase(it_[x]);
            if (w == NONE) { t1_.push_front(x); it_[x] = t1_.begin(); loc_[x] = IN_T1; }
            else           { t2_.push_front(x); it_[x] = t2_.begin(); loc_[x] = IN_T2; }
        }
    }

    PageId Evict() override {               // the paper's REPLACE
        if (dropNoGhost_) return t1_.back();
        bool fromT1 = !t1_.empty() &&
                      ((double)t1_.size() > p_ || (missInB2_ && (double)t1_.size() == p_));
        if (t2_.empty()) fromT1 = true;
        return fromT1 ? t1_.back() : t2_.back();
    }

    void Remove(PageId x) override {
        Where w = where(x);
        if (w == IN_T1) {
            t1_.erase(it_[x]);
            if (dropNoGhost_) { it_.erase(x); loc_.erase(x); }
            else { b1_.push_front(x); it_[x] = b1_.begin(); loc_[x] = IN_B1; }
        } else if (w == IN_T2) {
            t2_.erase(it_[x]);
            b2_.push_front(x); it_[x] = b2_.begin(); loc_[x] = IN_B2;
        }
        dropNoGhost_ = false;
    }

    size_t Size() const override { return t1_.size() + t2_.size(); }

private:
    Where where(PageId x) const {
        auto it = loc_.find(x);
        return it == loc_.end() ? NONE : it->second;
    }
    void dropBack(std::list<PageId>& l, Where) {   // forget the LRU ghost entirely
        PageId g = l.back(); l.pop_back(); it_.erase(g); loc_.erase(g);
    }

    size_t c_;
    double p_ = 0.0;                        // target size of T1 (decimal, per the brief)
    std::list<PageId> t1_, t2_, b1_, b2_;
    std::unordered_map<PageId, std::list<PageId>::iterator> it_;
    std::unordered_map<PageId, Where> loc_;
    bool missInB2_ = false, dropNoGhost_ = false;
};
