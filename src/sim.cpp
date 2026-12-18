#include "trace.h"
#include <iostream>

int main(int argc, char** argv) {
    if (argc < 2) return 1;
    std::vector<Access> trace;
    if (!ReadTrace(argv[1], trace)) { std::cerr << "cannot read trace\n"; return 1; }
    long long writes = 0;
    for (const Access& a : trace) if (a.write) writes++;
    std::cout << trace.size() << " accesses, " << writes << " writes\n";
}