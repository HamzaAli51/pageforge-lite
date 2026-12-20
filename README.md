
# PageForge Lite

A buffer pool and index simulator in C++17.

Course project for **Advanced DBMS (CS 342)**, GIK Institute of Engineering Sciences and Technology. Instructor: Ahsan Shah.

PageForge Lite simulates how a database keeps pages in memory. There is no real disk and no records. The program only tracks **which page IDs are resident** in a fixed number of frames, and counts what happens when pages are accessed.

It has two parts:

1. **Buffer pool simulator (`sim`)** runs a page-access trace through a pool using one of four replacement policies: LRU, Clock, LRU-2 or ARC.
2. **Index simulator (`index_sim`)** runs insert, get, delete and range operations on an extendible hash index or a B+tree. Every bucket and node is one page, so each operation becomes a stream of page accesses that feeds the same buffer pool.

The final goal is an experiment (48 runs) and a report that recommends a policy and an index for three clients with conflicting needs.

## Status

| Part | What | Status |
|---|---|---|
| 1 | Simulator core and LRU | Done |
| 2 | Clock, LRU-2, ARC | In progress |
| 3 | Extendible hash index and `index_sim` | Implemented; tests available |
| 4 | B+tree index | In progress |
| 5 | Experiments and report | Not started |

## Build

Requirements: a C++17 compiler (g++ or clang++) and CMake 3.14 or newer. With testing enabled, CMake uses an installed GoogleTest or fetches GoogleTest v1.18.0 if needed (which requires network access).

```bash
cmake -S . -B build -DBUILD_TESTING=ON
cmake --build build
ctest --test-dir build --output-on-failure
```

To build the programs without fetching GoogleTest, configure with `-DBUILD_TESTING=OFF`.

To build with AddressSanitizer (the project is expected to run clean under it):

```bash
cmake -S . -B build-asan -DENABLE_ASAN=ON
cmake --build build-asan
```

## Usage

### Buffer pool simulator

```bash
./build/sim <trace_file> <frames> <policy>
```

- `policy` is one of `lru`, `clock`, `lru2`, `arc`.
- A trace file has one access per line, as `<page_id> <R|W>`. Lines starting with `#` are comments.

It prints exactly one line:

```
<policy>,<frames>,<hits>,<misses>,<evictions>,<writebacks>,<hit_ratio>
```

Example:

```bash
$ ./build/sim traces/tiny.trace 3 lru
lru,3,4,20,17,4,0.1667
```

### Index simulator

```bash
./build/index_sim <ops_file> <hash|btree> <frames> <policy> [--dump]
```

An operations file has one operation per line: `I <key>` insert, `G <key>` get, `D <key>` delete, `S <lo> <hi>` range scan (B+tree only).

It prints a structure line (the shape of the index), then the same buffer pool line as `sim`. With `--dump` it first prints every page access as `<page_id> <R|W>`.

Example for the extendible hash:

```bash
./build/index_sim traces/idx_tiny_hash.ops hash 3 lru --dump
```

The tiny hash case should print the structure line `hash,3,4,2,2,1,30`. Its page-access lines should match `expected/idx_tiny_hash_page_accesses.txt` (after the two comment lines).

Hash mode is available in this checkout. B+tree mode is enabled when M4's `src/index/bplus_tree.h` is present.

## How it works

```
trace file / index operations
            |
            v
   +------------------+        +-----------------------+
   |   BufferPool     | -----> |  Policy (interface)   |
   | resident pages,  |  asks  |  LRU | Clock | LRU-2  |
   | dirty flags,     |  who   |  | ARC                |
   | hit/miss counts  | leaves |                       |
   +------------------+        +-----------------------+
            ^
            | PageSink::Access(page, write)
            |
   Extendible hash  /  B+tree
```

- **The buffer pool decides when to evict. The policy decides who.** That split lets any policy be swapped in without changing the simulator loop.
- On a **miss** with a full pool, the policy chooses a victim, which counts as one eviction. Evicting a dirty page counts one write-back.
- A `W` access marks a page dirty. Pages still in the pool at the end are not flushed or counted.
- The indexes talk only to the `PageSink` interface, so they can be tested without a buffer pool by a recorder that prints each access.

### Replacement policies

| Policy | Idea |
|---|---|
| **LRU** | Evict the page that has gone unused for the longest time. |
| **Clock** | Frames in a ring with a reference bit. The hand clears bits until it finds a page with bit 0 and evicts it. |
| **LRU-2** | Remember each page's last two access times. Pages seen only once go first, otherwise evict the page with the oldest second-to-last access. Resists scan pollution. |
| **ARC** | Two resident lists (recent, frequent) and two ghost lists of evicted page IDs. An adaptive target `p` balances recency against frequency. |

The exact tie-break rules are in the project brief and the results depend on them.

### Indexes

| Index | Page layout | Range scans |
|---|---|---|
| **Extendible hash** | Directory on page 0, buckets of 4 keys, directory doubling on split | Not supported |
| **B+tree** | One node per page, at most 4 keys per node, leaves linked | Supported through the leaf chain |

## Repository layout

```
src/
  policy.h            Policy interface (RecordAccess, Evict, Remove, Size, OnMiss)
  page_sink.h         PageSink interface (receives page accesses)
  buffer_pool.h       The buffer pool and its counters
  trace.h             Trace file reader
  lru.h clock.h lru2.h arc.h   Replacement policies
  policy_factory.cpp  Creates a policy from its name
  sim.cpp             Buffer pool simulator program
  index/extendible_hash.h  Extendible hash index
  index/bplus_tree.h      B+tree index (provided by M4)
  index_sim.cpp       Index operation simulator program
tests/                GoogleTest tests, including test_hash.cpp
scripts/              Experiment scripts
traces/               Input traces and operation files
expected/             Expected page-access sequences for the tiny index tests
TEAM_PLAN.md          Who builds what, and the interfaces between the parts
```

## Check your build against the known results

`traces/tiny.trace` with 3 frames:

| Policy | Hits | Misses | Evictions | Write-backs | Hit ratio |
|---|---|---|---|---|---|
| LRU | 4 | 20 | 17 | 4 | 0.1667 |
| Clock | 3 | 21 | 18 | 4 | 0.1250 |
| LRU-2 | 9 | 15 | 12 | 3 | 0.3750 |
| ARC | 6 | 18 | 15 | 4 | 0.2500 |

Tiny index structure lines: `hash,3,4,2,2,1,30` and `btree,3,9,5,1,1,8,56`.

## Test data

| File | Models |
|---|---|
| `tiny.trace` | A small, hand-checkable sequence (24 accesses) |
| `zipf_reads.trace` | Skewed point reads, where a few pages are very hot |
| `scan_pollution.trace` | Hot pages followed by a long sequential scan |
| `mixed.trace` | Skewed reads and writes, then a scan |
| `idx_tiny_hash.ops`, `idx_tiny_btree.ops` | Small index tests with expected page-access files |
| `idx_point.ops`, `idx_range.ops` | Large index workloads |

## Team and workflow

Four members, each with their own parts and their own Git branch. Work is merged into `main` through Pull Requests, and `main` should always build. See `TEAM_PLAN.md` for the split and the interfaces that connect the parts.

| Member | Part |
|---|---|
| Hamza Ali (M1) | Simulator core, buffer pool, LRU, experiments |
| M2 | Clock, LRU-2, ARC |
| M3 | Extendible hash, `index_sim` |
| Muntaha Ahmed Ansari (M4) | B+tree |

## Rules of the project

- C++17 with the STL and GoogleTest only.
- Builds with one CMake command and runs clean under AddressSanitizer.
- Output must match the instructor's expected lines exactly, so the simulation rules are not changed to fit numbers.

# PageForge Lite

A buffer pool and index simulator in C++17.

Course project for **Advanced DBMS (CS 342)**, GIK Institute of Engineering Sciences and Technology. Instructor: Ahsan Shah.

PageForge Lite simulates how a database keeps pages in memory. There is no real disk and no records. The program only tracks **which page IDs are resident** in a fixed number of frames, and counts what happens when pages are accessed.

It has two parts:

1. **Buffer pool simulator (`sim`)** runs a page-access trace through a pool using one of four replacement policies: LRU, Clock, LRU-2 or ARC.
2. **Index simulator (`index_sim`)** runs insert, get, delete and range operations on an extendible hash index or a B+tree. Every bucket and node is one page, so each operation becomes a stream of page accesses that feeds the same buffer pool.

The final goal is an experiment (48 runs) and a report that recommends a policy and an index for three clients with conflicting needs.

## Status

| Part | What | Status |
|---|---|---|
| 1 | Simulator core and LRU | Done |
| 2 | Clock, LRU-2, ARC | In progress |
| 3 | Extendible hash index and `index_sim` | Implemented; tests available |
| 4 | B+tree index | In progress |
| 5 | Experiments and report | Not started |

## Build

Requirements: a C++17 compiler (g++ or clang++) and CMake 3.14 or newer. With testing enabled, CMake uses an installed GoogleTest or fetches GoogleTest v1.18.0 if needed (which requires network access).

```bash
cmake -S . -B build -DBUILD_TESTING=ON
cmake --build build
ctest --test-dir build --output-on-failure
```

To build the programs without fetching GoogleTest, configure with `-DBUILD_TESTING=OFF`.

To build with AddressSanitizer (the project is expected to run clean under it):

```bash
cmake -S . -B build-asan -DENABLE_ASAN=ON
cmake --build build-asan
```

## Usage

### Buffer pool simulator

```bash
./build/sim <trace_file> <frames> <policy>
```

- `policy` is one of `lru`, `clock`, `lru2`, `arc`.
- A trace file has one access per line, as `<page_id> <R|W>`. Lines starting with `#` are comments.

It prints exactly one line:

```
<policy>,<frames>,<hits>,<misses>,<evictions>,<writebacks>,<hit_ratio>
```

Example:

```bash
$ ./build/sim traces/tiny.trace 3 lru
lru,3,4,20,17,4,0.1667
```

### Index simulator

```bash
./build/index_sim <ops_file> <hash|btree> <frames> <policy> [--dump]
```

An operations file has one operation per line: `I <key>` insert, `G <key>` get, `D <key>` delete, `S <lo> <hi>` range scan (B+tree only).

It prints a structure line (the shape of the index), then the same buffer pool line as `sim`. With `--dump` it first prints every page access as `<page_id> <R|W>`.

Example for the extendible hash:

```bash
./build/index_sim traces/idx_tiny_hash.ops hash 3 lru --dump
```

The tiny hash case should print the structure line `hash,3,4,2,2,1,30`. Its page-access lines should match `expected/idx_tiny_hash_page_accesses.txt` (after the two comment lines).

Hash mode is available in this checkout. B+tree mode is enabled when M4's `src/index/bplus_tree.h` is present.

## How it works

```
trace file / index operations
            |
            v
   +------------------+        +-----------------------+
   |   BufferPool     | -----> |  Policy (interface)   |
   | resident pages,  |  asks  |  LRU | Clock | LRU-2  |
   | dirty flags,     |  who   |  | ARC                |
   | hit/miss counts  | leaves |                       |
   +------------------+        +-----------------------+
            ^
            | PageSink::Access(page, write)
            |
   Extendible hash  /  B+tree
```

- **The buffer pool decides when to evict. The policy decides who.** That split lets any policy be swapped in without changing the simulator loop.
- On a **miss** with a full pool, the policy chooses a victim, which counts as one eviction. Evicting a dirty page counts one write-back.
- A `W` access marks a page dirty. Pages still in the pool at the end are not flushed or counted.
- The indexes talk only to the `PageSink` interface, so they can be tested without a buffer pool by a recorder that prints each access.

### Replacement policies

| Policy | Idea |
|---|---|
| **LRU** | Evict the page that has gone unused for the longest time. |
| **Clock** | Frames in a ring with a reference bit. The hand clears bits until it finds a page with bit 0 and evicts it. |
| **LRU-2** | Remember each page's last two access times. Pages seen only once go first, otherwise evict the page with the oldest second-to-last access. Resists scan pollution. |
| **ARC** | Two resident lists (recent, frequent) and two ghost lists of evicted page IDs. An adaptive target `p` balances recency against frequency. |

The exact tie-break rules are in the project brief and the results depend on them.

### Indexes

| Index | Page layout | Range scans |
|---|---|---|
| **Extendible hash** | Directory on page 0, buckets of 4 keys, directory doubling on split | Not supported |
| **B+tree** | One node per page, at most 4 keys per node, leaves linked | Supported through the leaf chain |

## Repository layout

```
src/
  policy.h            Policy interface (RecordAccess, Evict, Remove, Size, OnMiss)
  page_sink.h         PageSink interface (receives page accesses)
  buffer_pool.h       The buffer pool and its counters
  trace.h             Trace file reader
  lru.h clock.h lru2.h arc.h   Replacement policies
  policy_factory.cpp  Creates a policy from its name
  sim.cpp             Buffer pool simulator program
  index/extendible_hash.h  Extendible hash index
  index/bplus_tree.h      B+tree index (provided by M4)
  index_sim.cpp       Index operation simulator program
tests/                GoogleTest tests, including test_hash.cpp
scripts/              Experiment scripts
traces/               Input traces and operation files
expected/             Expected page-access sequences for the tiny index tests
TEAM_PLAN.md          Who builds what, and the interfaces between the parts
```

## Check your build against the known results

`traces/tiny.trace` with 3 frames:

| Policy | Hits | Misses | Evictions | Write-backs | Hit ratio |
|---|---|---|---|---|---|
| LRU | 4 | 20 | 17 | 4 | 0.1667 |
| Clock | 3 | 21 | 18 | 4 | 0.1250 |
| LRU-2 | 9 | 15 | 12 | 3 | 0.3750 |
| ARC | 6 | 18 | 15 | 4 | 0.2500 |

Tiny index structure lines: `hash,3,4,2,2,1,30` and `btree,3,9,5,1,1,8,56`.

## Test data

| File | Models |
|---|---|
| `tiny.trace` | A small, hand-checkable sequence (24 accesses) |
| `zipf_reads.trace` | Skewed point reads, where a few pages are very hot |
| `scan_pollution.trace` | Hot pages followed by a long sequential scan |
| `mixed.trace` | Skewed reads and writes, then a scan |
| `idx_tiny_hash.ops`, `idx_tiny_btree.ops` | Small index tests with expected page-access files |
| `idx_point.ops`, `idx_range.ops` | Large index workloads |

## Team and workflow

Four members, each with their own parts and their own Git branch. Work is merged into `main` through Pull Requests, and `main` should always build. See `TEAM_PLAN.md` for the split and the interfaces that connect the parts.

| Member | Part |
|---|---|
| Hamza Ali (M1) | Simulator core, buffer pool, LRU, experiments |
| M2 | Clock, LRU-2, ARC |
| M3 | Extendible hash, `index_sim` |
| Muntaha Ahmed Ansari (M4) | B+tree |

## Rules of the project

- C++17 with the STL and GoogleTest only.
- Builds with one CMake command and runs clean under AddressSanitizer.
- Output must match the instructor's expected lines exactly, so the simulation rules are not changed to fit numbers.

