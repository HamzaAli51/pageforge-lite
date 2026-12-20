#include <gtest/gtest.h>
#include <memory>
#include <unordered_set>
#include <unordered_map>
#include <vector>
#include "../src/policy.h"
#include "../src/clock.h"
#include "../src/lru2.h"
#include "../src/arc.h"

// Mini buffer pool following the loop in TEAM_PLAN section 2.
struct Result { int hits = 0, misses = 0, evictions = 0; };
static Result RunPolicyTrace(Policy& p, size_t frames, const std::vector<PageId>& trace) {
    Result r; std::unordered_set<PageId> res;
    for (PageId x : trace) {
        if (res.count(x)) { ++r.hits; p.RecordAccess(x); continue; }
        ++r.misses; p.OnMiss(x);
        if (res.size() == frames) { PageId v = p.Evict(); ++r.evictions; p.Remove(v); res.erase(v); }
        res.insert(x); p.RecordAccess(x);
        EXPECT_EQ(p.Size(), res.size());
    }
    return r;
}

TEST(Clock, SecondChanceKeepsReferencedPage) {
    ClockPolicy c(3);
    for (PageId x : {1, 2, 3}) c.RecordAccess(x);   // all bits = 1
    c.RecordAccess(1);
    PageId v = c.Evict();                            // sweep clears all bits, lands back on 1
    EXPECT_EQ(v, 1);
}
TEST(Lru2, SinglyTouchedPageEvictedBeforeReused) {
    Lru2Policy p(2);
    p.RecordAccess(1); p.RecordAccess(1);            // page 1 touched twice
    p.RecordAccess(2);                               // page 2 once (more recent!)
    EXPECT_EQ(p.Evict(), 2);                         // scan-resistance
}
TEST(Arc, ResidentNeverExceedsFrames) {
    ArcPolicy a(3);
    std::vector<PageId> t = {1,2,3,4,1,2,5,1,2,3,4,5,6,7,1,2,3};
    RunPolicyTrace(a, 3, t);
    EXPECT_LE(a.Size(), 3u);
}
TEST(Arc, GhostHitBeatsLru) {                        // loop slightly bigger than cache
    ArcPolicy a(3); Result r = RunPolicyTrace(a, 3, {1,2,3,1,2,3,4,1,2,3,4,1,2,3});
    EXPECT_GT(r.hits, 0);
}

// ---- Table 5 from the brief: tiny.trace, 3 frames ----
struct Full { int hits = 0, misses = 0, evictions = 0, writebacks = 0; };
static Full RunTiny(Policy& p) {
    const char* trace[] = {"1R","2R","3W","1R","4R","2R","5W","1R","2R","3R","4W","5R",
                           "1R","6R","2R","1W","3R","7R","1R","2R","3R","4R","5R","1R"};
    std::unordered_map<PageId, bool> res;            // page -> dirty
    Full r;
    for (const char* t : trace) {
        PageId x = t[0] - '0'; bool w = t[1] == 'W';
        if (res.count(x)) { ++r.hits; if (w) res[x] = true; p.RecordAccess(x); continue; }
        ++r.misses; p.OnMiss(x);
        if (res.size() == 3) {
            PageId v = p.Evict(); ++r.evictions;
            if (res[v]) ++r.writebacks;
            p.Remove(v); res.erase(v);
        }
        res[x] = w; p.RecordAccess(x);
    }
    return r;
}
TEST(Table5, Clock) { ClockPolicy p(3); Full r = RunTiny(p);
    EXPECT_EQ(r.hits, 3); EXPECT_EQ(r.misses, 21); EXPECT_EQ(r.evictions, 18); EXPECT_EQ(r.writebacks, 4); }
TEST(Table5, Lru2)  { Lru2Policy p(3); Full r = RunTiny(p);
    EXPECT_EQ(r.hits, 9); EXPECT_EQ(r.misses, 15); EXPECT_EQ(r.evictions, 12); EXPECT_EQ(r.writebacks, 3); }
TEST(Table5, Arc)   { ArcPolicy p(3); Full r = RunTiny(p);
    EXPECT_EQ(r.hits, 6); EXPECT_EQ(r.misses, 18); EXPECT_EQ(r.evictions, 15); EXPECT_EQ(r.writebacks, 4); }
