// sim.cpp - usage: ./sim <trace_file> <frames> <lru|clock|lru2|arc>
#include "buffer_pool.h"
#include "trace.h"
#include <cstdio>
#include <cstdlib>
#include <iostream>

int main(int argc, char** argv) {
    if (argc != 4) {
        std::cerr << "usage: sim <trace_file> <frames> <lru|clock|lru2|arc>\n";
        return 1;
    }
    const std::string policyName = argv[3];
    const std::size_t frames = std::strtoul(argv[2], nullptr, 10);
    if (frames == 0) {
        std::cerr << "frames must be a positive number\n";
        return 1;
    }

    std::vector<Access> trace;
    if (!ReadTrace(argv[1], trace)) {
        std::cerr << "cannot read trace file: " << argv[1] << "\n";
        return 1;
    }

    std::unique_ptr<Policy> policy = MakePolicy(policyName, frames);
    if (!policy) {
        std::cerr << "unknown or unimplemented policy: " << policyName << "\n";
        return 1;
    }

    BufferPool pool(frames, std::move(policy));
    for (const Access& a : trace) {
        pool.Access(a.page, a.write);
    }

    const Stats& s = pool.stats();
    const long long total = s.hits + s.misses;
    const double ratio = total ? static_cast<double>(s.hits) / static_cast<double>(total) : 0.0;
    std::printf("%s,%zu,%lld,%lld,%lld,%lld,%.4f\n", policyName.c_str(), frames,
                s.hits, s.misses, s.evictions, s.writebacks, ratio);
    return 0;
}