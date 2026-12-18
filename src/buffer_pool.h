
#pragma once
#include "page_sink.h"
#include "policy.h"
#include <memory>
#include <unordered_map>
#include <utility>

struct Stats {
    long long hits = 0;
    long long misses = 0;
    long long evictions = 0;
    long long writebacks = 0;
};

class BufferPool : public PageSink {
public:
    BufferPool(std::size_t frames, std::unique_ptr<Policy> policy)
        : frames_(frames), policy_(std::move(policy)) {}

    void Access(PageId page, bool write) override {
        auto it = dirty_.find(page);

        if (it != dirty_.end()) {              
            stats_.hits++;
            policy_->RecordAccess(page);
            if (write) it->second = true;      
            return;
        }

        stats_.misses++;                        
        policy_->OnMiss(page);                  

        if (dirty_.size() == frames_) {         
            PageId victim = policy_->Evict();
            stats_.evictions++;
            if (dirty_[victim]) stats_.writebacks++;  
            dirty_.erase(victim);
            policy_->Remove(victim);
        }

        dirty_[page] = write;                  
        policy_->RecordAccess(page);
    }

    const Stats& stats() const { return stats_; }

private:
    std::size_t frames_;
    std::unique_ptr<Policy> policy_;
    std::unordered_map<PageId, bool> dirty_;    
    Stats stats_;
};