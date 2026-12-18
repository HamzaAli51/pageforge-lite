#pragma once
#include <cstddef>
#include <memory>
#include <string>
using namespace std;
using PageId = long long;

class Policy {
public:
    virtual ~Policy() = default;

    virtual void onMiss(PageId page) {}
    virtual void RecordAccess(PageId page) {}
    virtual PageId Evict() {}
    virtual void Remove(PageId page) {}

    virtual size_t const Size() {}



};

unique_ptr<Policy> MakePolicy(const string& name, size_t frames);