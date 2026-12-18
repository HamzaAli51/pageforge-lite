#pragma once
#include <cstddef>
#include <memory>
#include <string>

using PageId = long long;

class Policy {
public:
    virtual ~Policy() = default;

    virtual void OnMiss(PageId page) {}
    virtual void RecordAccess(PageId page)  = 0;
    virtual PageId Evict() = 0;
    virtual void Remove(PageId page)  = 0;

    virtual std::size_t  Size() const = 0;



};

std::unique_ptr<Policy> MakePolicy(const std::string& name, std::size_t frames);