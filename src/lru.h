#pragma once
#include "policy.h"
#include <list>
#include <unordered_map>

class LRUPolicy : public Policy 
{
    private:
        std::list<PageId> order_;
        std::unordered_map<PageId, std::list<PageId>::iterator> pos_;
       
    public:
      LRUPolicy(std::size_t ) {};
    void RecordAccess(PageId page ) override 
    {
        auto it = pos_.find(page);
        if(it != pos_.end())
        {
            order_.erase(it->second);
        }
        order_.push_front(page);
    pos_[page] = order_.begin();
    }

    PageId Evict() override
     {
        return order_.back();
     }


     void Remove(PageId page) override
      {
        auto it = pos_.find(page);
        if(it == pos_.end()) return;
        order_.erase(it->second);
        pos_.erase(it);
      }


      std::size_t Size() const override
     {
        return order_.size();
     }
};