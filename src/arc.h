#pragma once
#include "policy.h"
#include <cstdlib>

//stub M2 Implements
class ARCPolicy : public Policy
{   
    public:
    ARCPolicy(std::size_t) {};
     void RecordAccess(PageId ) override {};
     PageId Evict() override
     {
        std:: abort();
     }
     void Remove(PageId ) override {};
     std::size_t Size() const override
     {
        return 0;
     }

};