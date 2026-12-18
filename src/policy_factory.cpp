#include "policy.h"
#include "arc.h"
#include "clock.h"

//#include "lru.h"
#include "lru2.h"


std::unique_ptr<Policy> MakePolicy(const std::string& name, std::size_t frames)
{
    if(name == "clock")
    {
        return std::make_unique<ClockPolicy>(frames);
    }
    // else if(name == "lru")
    // {
    //     return std::make_unique<LRUPolicy>(frames);
    // }
    else if(name == "lru2")
    {
        return std::make_unique<LRU2Policy>(frames);
    }
    else if(name == "arc")
    {
        return std::make_unique<ARCPolicy>(frames);
    }
    else
    {
        return nullptr;
    }
}