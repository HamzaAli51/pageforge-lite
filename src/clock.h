#pragma once
#include "policy.h"
#include <cstdlib>

//stub M2 Implements
class ClockPolicy : public Policy
{   
    public:
    ClockPolicy(std::size_t frames);
     void RecordAccess(PageId page) override;
     PageId Evict() override
     {
        std:: abort();
     }
     void Remove(PageId page) override;
     std::size_t Size() const override
     {
        return 0;
     }

};