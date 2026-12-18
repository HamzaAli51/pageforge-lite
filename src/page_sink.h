#pragma once
#include "policy.h"

class PageSink {
public:

virtual ~PageSink() = default;
virtual void Access(PageId page , bool write) = 0;
};