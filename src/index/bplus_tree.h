#pragma once

#include "../page_sink.h"
#include <algorithm>
#include <memory>
#include <vector>

// A node is one simulated page. Page 1 starts as an empty root leaf.
class BPlusTree {
    using Key = long long;
    static constexpr std::size_t MaxKeys = 4;
    struct Node {
        bool leaf;
        std::vector<Key> keys;
        std::vector<PageId> children;
        PageId next = -1;
        explicit Node(bool is_leaf) : leaf(is_leaf) {}
    };

    PageSink& sink_;
    // Nodes stay at stable addresses when the page directory grows.
    std::vector<std::unique_ptr<Node>> pages_;
    PageId root_ = 1;
    int height_ = 1;
    int leaf_splits_ = 0;
    int internal_splits_ = 0;

    PageId Allocate(bool leaf) {
        pages_.push_back(std::make_unique<Node>(leaf));
        return static_cast<PageId>(pages_.size());
    }
    Node& At(PageId id) {
        return *pages_.at(static_cast<std::size_t>(id - 1));
    }
    static PageId Child(const Node& node, Key key) {
        auto pos = std::upper_bound(node.keys.begin(), node.keys.end(), key);
        return node.children.at(static_cast<std::size_t>(pos - node.keys.begin()));
    }
    PageId Descend(Key key) {
        PageId id = root_;
        while (!At(id).leaf) {
            sink_.Access(id, false);
            id = Child(At(id), key);
        }
        return id;
    }

public:
    explicit BPlusTree(PageSink& sink) : sink_(sink) {
        Allocate(true); // Creating the initial root is uncounted.
    }

    void Insert(Key key) {
        std::vector<PageId> path;
        PageId id = root_;
        while (!At(id).leaf) {
            sink_.Access(id, false);
            path.push_back(id);
            id = Child(At(id), key);
        }
        sink_.Access(id, true);
        Node& leaf = At(id);
        auto pos = std::lower_bound(leaf.keys.begin(), leaf.keys.end(), key);
        if (pos != leaf.keys.end() && *pos == key) return;
        leaf.keys.insert(pos, key);
        if (leaf.keys.size() <= MaxKeys) return;

        PageId right = Allocate(true);
        Node& sibling = At(right);
        sibling.keys.assign(leaf.keys.begin() + 3, leaf.keys.end());
        leaf.keys.resize(3);
        sibling.next = leaf.next;
        leaf.next = right;
        Key separator = sibling.keys.front();
        ++leaf_splits_;
        sink_.Access(right, true);

        while (!path.empty()) {
            PageId parent_id = path.back();
            path.pop_back();
            Node& parent = At(parent_id);
            sink_.Access(parent_id, true);
            auto child_pos = std::find(parent.children.begin(), parent.children.end(), id);
            auto index = child_pos - parent.children.begin();
            parent.keys.insert(parent.keys.begin() + index, separator);
            parent.children.insert(child_pos + 1, right);
            if (parent.keys.size() <= MaxKeys) return;

            separator = parent.keys[2];
            right = Allocate(false);
            Node& new_parent = At(right);
            new_parent.keys.assign(parent.keys.begin() + 3, parent.keys.end());
            new_parent.children.assign(parent.children.begin() + 3, parent.children.end());
            parent.keys.resize(2);
            parent.children.resize(3);
            ++internal_splits_;
            sink_.Access(right, true);
            id = parent_id;
        }

        PageId new_root = Allocate(false);
        At(new_root).keys.push_back(separator);
        At(new_root).children = {id, right};
        root_ = new_root;
        ++height_;
        sink_.Access(root_, true);
    }

    bool Get(Key key) {
        PageId id = Descend(key);
        sink_.Access(id, false);
        const auto& keys = At(id).keys;
        return std::binary_search(keys.begin(), keys.end(), key);
    }

    long long Range(Key lo, Key hi) {
        long long count = 0;
        PageId id = Descend(lo);
        while (id != -1) {
            sink_.Access(id, false);
            const Node& leaf = At(id);
            for (Key key : leaf.keys) {
                if (key > hi) return count;
                if (key >= lo) ++count;
            }
            id = leaf.next;
        }
        return count;
    }

    void Delete(Key key) {
        PageId id = Descend(key);
        auto& keys = At(id).keys;
        auto pos = std::lower_bound(keys.begin(), keys.end(), key);
        bool found = pos != keys.end() && *pos == key;
        sink_.Access(id, found);
        if (found) keys.erase(pos); // Lazy deletion leaves separators and pages in place.
    }

    int Height() const { return height_; }
    int Nodes() const { return static_cast<int>(pages_.size()); }
    int LeafSplits() const { return leaf_splits_; }
    int InternalSplits() const { return internal_splits_; }
};
