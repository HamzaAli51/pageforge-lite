# PageForge Lite: Team Plan (4 members)

Course: Advanced DBMS (GIKI), instructor Ahsan Shah. Language: C++17, STL and GoogleTest only.
Attach these with this file when you give it to your AI: the brief PDF (`PageForge_Lite_Brief_Project.pdf`) and the traces zip. The brief is the source of truth for all rules. This file only says who builds what and how the pieces must fit together.

## 0. How to use your AI (read this first)

Every member is examined **individually in a viva** and must be able to explain **every policy and both indexes**. Marks also depend on your **personal Git history**. So:

- Ask your AI to *explain*, set small tasks, and *review what you wrote*. Do not ask it to write your whole part.
- Write your own code. If the AI gives you code, retype it only once you can explain every line.
- Commit small and often, under your own name, with real messages ("Add Clock hand movement", not "update").
- Before merging, each member gives the others a 10-minute walkthrough of their part. That is viva practice.

## 1. Who builds what

| Member | Owns | Marks | Files (only you edit these) |
|---|---|---|---|
| **M1** (integrator) | Repo skeleton and the contracts below, trace reader, buffer pool loop, `sim`, LRU, CMake, the 48-run script | Part 1 (15) + lead of Part 5 | `CMakeLists.txt`, `src/policy.h`, `src/buffer_pool.h`, `src/trace.h`, `src/lru.h`, `src/sim.cpp`, `src/policy_factory.cpp`, `scripts/` |
| **M2** | Clock, LRU-2, ARC | Part 2 (25) | `src/clock.h`, `src/lru2.h`, `src/arc.h`, `tests/test_policies.cpp` |
| **M3** | Extendible hash, the `index_sim` program (reads ops file, `--dump`, prints structure line) | Part 3 (15) | `src/index/extendible_hash.h`, `src/index_sim.cpp`, `tests/test_hash.cpp` |
| **M4** | B+tree (insert, splits, get, range scan, lazy delete) | Part 4 (20) | `src/index/bplus_tree.h`, `tests/test_btree.cpp` |

Part 5 (experiments, graphs, report, 25 marks) is shared: M1 builds the script that runs all 48 runs, M2 writes the policy paragraphs, M3 and M4 write the index comparison, M1 writes the recommendations. Everyone proofreads. Everyone must be able to defend the whole report.

**Rule that prevents merge conflicts: you only edit your own files.** If you need a change in someone else's file, ask the owner.

## 2. Contracts (everyone codes against these, so the pieces join)

M1 pushes these first (see checkpoint 0). Nobody changes a contract without telling the whole group.

```cpp
using PageId = long long;

// Replacement policy (M2 implements Clock, LRU2, ARC; M1 implements LRU)
class Policy {
public:
    virtual ~Policy() = default;
    virtual void OnMiss(PageId page) {}       // optional hook: called on every miss BEFORE Evict. ARC needs it. Others ignore it.
    virtual void RecordAccess(PageId page) = 0; // every access to a resident page, and every page load
    virtual PageId Evict() = 0;               // pick victim; does not remove it
    virtual void Remove(PageId page) = 0;     // forget the evicted page
    virtual size_t Size() const = 0;          // pages tracked as resident
};
std::unique_ptr<Policy> MakePolicy(const std::string& name, size_t frames); // "lru","clock","lru2","arc"

// Anything that receives page accesses: the buffer pool, or a test recorder.
class PageSink {
public:
    virtual ~PageSink() = default;
    virtual void Access(PageId page, bool write) = 0;
};
// BufferPool derives from PageSink. Tests use a RecordingSink that just prints "<page> R|W".
```

Notes:
- Constructors: each policy takes `frames` (Clock needs the ring size). `LRU-2` keeps its own access counter, incremented once per `RecordAccess` call (equals the trace line number).
- Each simulator loop step: on a miss, the pool calls `OnMiss(p)`; if full, `Evict()` then counts the eviction and write-back, then `Remove(victim)`; then loads the page and calls `RecordAccess(p)`. On a hit it calls `RecordAccess(p)`.
- **Indexes** (M3, M4) never touch the buffer pool directly. They take `PageSink&` and call `sink.Access(pageId, isWrite)` once for each page touch, in the exact order the brief specifies.

Index class shapes (so `index_sim` can drive both):

```cpp
class ExtendibleHash {                       // M3
public:
    explicit ExtendibleHash(PageSink& sink);
    void Insert(long long key);
    bool Get(long long key);                 // true if found
    void Delete(long long key);
    // for the structure line:
    int GlobalDepth() const; int Buckets() const; int Splits() const; int Doublings() const;
};
class BPlusTree {                            // M4
public:
    explicit BPlusTree(PageSink& sink);
    void Insert(long long key);
    bool Get(long long key);
    long long Range(long long lo, long long hi);   // returns number of keys found
    void Delete(long long key);              // lazy: no borrow or merge
    int Height() const; int Nodes() const; int LeafSplits() const; int InternalSplits() const;
};
```

M3 and M4 can finish and test their index **without** the buffer pool: use a recorder sink, run the tiny ops file, and compare line by line with the file in `expected/`. They plug into the real pool later with no code change.

## 3. Git workflow

- `main` always builds and passes tests. Nobody commits to `main` directly after checkpoint 0.
- One branch each: `m1-core`, `m2-policies`, `m3-hash`, `m4-btree`. Make small commits on your branch.
- When a milestone passes its test, open a **Pull Request** into `main`. Another member reviews it (read it, ask one question), then merges. Review each other's parts: this is how everyone learns all of it.
- Before starting new work: `git checkout main && git pull`, then update your branch (`git merge main`).
- Commit messages say what and why, in the imperative: "Fix Clock hand skipping the new frame".

## 4. Checkpoints (the brief's 21 days are nearly gone, so confirm the real deadline with the group)

| Checkpoint | Who | Done when |
|---|---|---|
| **0 Skeleton** (first, today) | M1 | `policy.h`, `PageSink`, empty stubs for clock/lru2/arc, CMake, folder layout, `traces/` and `expected/` in the repo are pushed; everyone can pull and build. |
| 1 | M1 | `sim` + LRU gives `lru,3,4,20,17,4,0.1667` on `tiny.trace` with 3 frames |
| 2 | M2 | Clock and LRU-2 match Table 5, then ARC (draw T1, T2, B1, B2 on paper first) |
| 2 | M3 | `--dump` matches `expected/idx_tiny_hash_page_accesses.txt`; structure line `hash,3,4,2,2,1,30` |
| 2 | M4 | Dump matches `expected/idx_tiny_btree_page_accesses.txt`; `btree,3,9,5,1,1,8,56` |
| 3 Integration | M1 + M3 | `index_sim` runs hash and B+tree through the real buffer pool with all four policies |
| 4 Experiments | all | The script runs all 48 runs, then graphs and report |
| 5 Submit | all | Everything builds with one CMake command and runs clean under AddressSanitizer |

## 5. Target numbers for self-checks (from the brief)

`tiny.trace`, 3 frames (`<policy>,3,hits,misses,evictions,writebacks,ratio`):

| Policy | Hits | Misses | Evictions | Write-backs | Ratio |
|---|---|---|---|---|---|
| LRU | 4 | 20 | 17 | 4 | 0.1667 |
| Clock | 3 | 21 | 18 | 4 | 0.1250 |
| LRU-2 | 9 | 15 | 12 | 3 | 0.3750 |
| ARC | 6 | 18 | 15 | 4 | 0.2500 |

Index structure lines for the tiny files: `hash,3,4,2,2,1,30` and `btree,3,9,5,1,1,8,56`.
For the larger files the instructor keeps the answers, so **follow the rules in the brief exactly. Do not tweak rules to fit numbers.** Tie-breaks matter.

## 6. What each member should study for the viva

- **M1:** the hit, miss and eviction flow, dirty flag and write-backs, why the policy and the pool are separate, how LRU is built (list plus map).
- **M2:** Clock hand and reference bits, LRU-2 history (and why it resists scans), ARC's four lists and how `p` adapts. Draw ARC on paper.
- **M3:** global and local depth, bucket split, directory doubling, why `hash(k)=k` makes keys 4, 8, 12, 16, 20 collide.
- **M4:** leaf split vs internal split, copy-up vs move-up of the separator, linked leaves for range scans, why delete is lazy.
- **Everyone:** the access stream each index operation produces, and how the report recommends a policy and index for each of the three clients.
