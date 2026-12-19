#pragma once

#include <algorithm>
#include <functional>
#include <memory>
#include <utility>
#include <vector>

// PageForge Lite M4. One node occupies one simulated page.
class BPlusTree {
public:
    using Access = std::function<void(int, char)>;
    struct Stats {
        int height, nodes, leaf_splits, internal_splits;
        long long gets_found, range_keys, accesses;
    };

    explicit BPlusTree(Access access = {}) : access_(std::move(access)) {
        root_ = allocate(true); // Initial page creation is uncounted.
    }

    void insert(int key) {
        std::vector<int> path;
        int id = root_;
        while (!node(id).leaf) {
            touch(id, 'R');
            path.push_back(id);
            id = child(node(id), key);
        }
        touch(id, 'W');
        Node& leaf = node(id);
        auto pos = std::lower_bound(leaf.keys.begin(), leaf.keys.end(), key);
        if (pos != leaf.keys.end() && *pos == key) return;
        leaf.keys.insert(pos, key);
        if (leaf.keys.size() <= max_keys) return;

        int right = allocate(true);
        Node& sibling = node(right);
        sibling.keys.assign(leaf.keys.begin() + 3, leaf.keys.end());
        leaf.keys.resize(3);
        sibling.next = leaf.next;
        leaf.next = right;
        int separator = sibling.keys.front();
        ++leaf_splits_;
        touch(right, 'W');

        while (!path.empty()) {
            int parent_id = path.back();
            path.pop_back();
            Node& parent = node(parent_id);
            touch(parent_id, 'W');
            auto child_pos = std::find(parent.children.begin(), parent.children.end(), id);
            auto index = child_pos - parent.children.begin();
            parent.keys.insert(parent.keys.begin() + index, separator);
            parent.children.insert(child_pos + 1, right);
            if (parent.keys.size() <= max_keys) return;

            separator = parent.keys[2];
            right = allocate(false);
            Node& new_parent = node(right);
            new_parent.keys.assign(parent.keys.begin() + 3, parent.keys.end());
            new_parent.children.assign(parent.children.begin() + 3, parent.children.end());
            parent.keys.resize(2);
            parent.children.resize(3);
            ++internal_splits_;
            touch(right, 'W');
            id = parent_id;
        }
        int new_root = allocate(false);
        node(new_root).keys.push_back(separator);
        node(new_root).children = {id, right};
        root_ = new_root;
        ++height_;
        touch(root_, 'W');
    }

    bool get(int key) {
        int id = descend(key);
        touch(id, 'R');
        const auto& keys = node(id).keys;
        bool found = std::binary_search(keys.begin(), keys.end(), key);
        if (found) ++gets_found_;
        return found;
    }

    bool erase(int key) {
        int id = descend(key);
        auto& keys = node(id).keys;
        auto pos = std::lower_bound(keys.begin(), keys.end(), key);
        bool found = pos != keys.end() && *pos == key;
        touch(id, found ? 'W' : 'R');
        if (found) keys.erase(pos); // Lazy deletion keeps separators and pages.
        return found;
    }

    std::vector<int> range(int lo, int hi) {
        std::vector<int> result;
        int id = descend(lo);
        while (id != -1) {
            touch(id, 'R');
            const Node& leaf = node(id);
            for (int key : leaf.keys) {
                if (key > hi) return result;
                if (key >= lo) {
                    result.push_back(key);
                    ++range_keys_;
                }
            }
            id = leaf.next;
        }
        return result;
    }

    Stats stats() const {
        return {height_, static_cast<int>(pages_.size()), leaf_splits_,
                internal_splits_, gets_found_, range_keys_, accesses_};
    }

private:
    static constexpr std::size_t max_keys = 4;
    struct Node {
        bool leaf;
        std::vector<int> keys, children;
        int next = -1;
        explicit Node(bool is_leaf) : leaf(is_leaf) {}
    };
    Access access_;
    // Page ID 1 is stored at index 0. Heap allocation keeps node references
    // valid when the page directory grows.
    std::vector<std::unique_ptr<Node>> pages_;
    int root_ = 1, height_ = 1, leaf_splits_ = 0, internal_splits_ = 0;
    long long gets_found_ = 0, range_keys_ = 0, accesses_ = 0;

    int allocate(bool leaf) {
        pages_.push_back(std::make_unique<Node>(leaf));
        return static_cast<int>(pages_.size());
    }
    Node& node(int id) { return *pages_.at(id - 1); }
    static int child(const Node& n, int key) {
        auto i = std::upper_bound(n.keys.begin(), n.keys.end(), key) - n.keys.begin();
        return n.children.at(i);
    }
    int descend(int key) {
        int id = root_;
        while (!node(id).leaf) {
            touch(id, 'R');
            id = child(node(id), key);
        }
        return id;
    }
    void touch(int id, char mode) {
        ++accesses_;
        if (access_) access_(id, mode);
    }
};
