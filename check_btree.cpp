#include "src/index/bplus_tree.h"
#include <iostream>

class Recorder : public PageSink {
public:
    int accesses = 0;

    void Access(PageId page, bool write) override {
        std::cout << page << (write ? " W\n" : " R\n");
        ++accesses;
    }
};

int main() {
    Recorder sink;
    BPlusTree tree(sink);

    for (int i = 1; i <= 17; ++i)
        tree.Insert(i);

    int found = tree.Get(9);
    auto range = tree.Range(5, 12);
    tree.Delete(6);
    found += tree.Get(6);

    std::cout << "btree," << tree.Height() << ","
              << tree.Nodes() << "," << tree.LeafSplits() << ","
              << tree.InternalSplits() << "," << found << ","
              << range << "," << sink.accesses << "\n";
}