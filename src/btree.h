#pragma once
#include <algorithm>
#include <cstdint>
#include <limits>
#include <memory>
#include <vector>

// B+ tree: int64 key -> size_t value (row id). Keys are unique.
// Leaves are linked, so ordered scans and range queries are cheap.
// erase() is lazy (no rebalancing) to keep the code short.
class BPlusTree {
    static constexpr size_t MAX_KEYS = 32;

    struct Node {
        bool leaf = true;
        std::vector<int64_t> keys;
        std::vector<size_t> vals;                 // leaf only
        std::vector<std::unique_ptr<Node>> kids;  // internal only
        Node* next = nullptr;                     // leaf chain
    };

    std::unique_ptr<Node> root = std::make_unique<Node>();

    Node* findLeaf(int64_t key) const {
        Node* n = root.get();
        while (!n->leaf) {
            size_t i = std::upper_bound(n->keys.begin(), n->keys.end(), key) - n->keys.begin();
            n = n->kids[i].get();
        }
        return n;
    }

    // Returns false on duplicate. If the node split, newRight/upKey describe the split.
    bool insertRec(Node* n, int64_t k, size_t v, std::unique_ptr<Node>& newRight, int64_t& upKey) {
        if (n->leaf) {
            auto it = std::lower_bound(n->keys.begin(), n->keys.end(), k);
            if (it != n->keys.end() && *it == k) return false;
            size_t i = it - n->keys.begin();
            n->keys.insert(it, k);
            n->vals.insert(n->vals.begin() + i, v);
            if (n->keys.size() > MAX_KEYS) {
                auto r = std::make_unique<Node>();
                size_t mid = n->keys.size() / 2;
                r->keys.assign(n->keys.begin() + mid, n->keys.end());
                r->vals.assign(n->vals.begin() + mid, n->vals.end());
                n->keys.resize(mid);
                n->vals.resize(mid);
                r->next = n->next;
                n->next = r.get();
                upKey = r->keys.front();
                newRight = std::move(r);
            }
            return true;
        }
        size_t i = std::upper_bound(n->keys.begin(), n->keys.end(), k) - n->keys.begin();
        std::unique_ptr<Node> childRight;
        int64_t childKey = 0;
        if (!insertRec(n->kids[i].get(), k, v, childRight, childKey)) return false;
        if (childRight) {
            n->keys.insert(n->keys.begin() + i, childKey);
            n->kids.insert(n->kids.begin() + i + 1, std::move(childRight));
            if (n->keys.size() > MAX_KEYS) {
                auto r = std::make_unique<Node>();
                r->leaf = false;
                size_t mid = n->keys.size() / 2;
                upKey = n->keys[mid];
                r->keys.assign(n->keys.begin() + mid + 1, n->keys.end());
                for (size_t j = mid + 1; j < n->kids.size(); ++j)
                    r->kids.push_back(std::move(n->kids[j]));
                n->keys.resize(mid);
                n->kids.resize(mid + 1);
                newRight = std::move(r);
            }
        }
        return true;
    }

public:
    bool insert(int64_t key, size_t val) {
        std::unique_ptr<Node> right;
        int64_t up = 0;
        if (!insertRec(root.get(), key, val, right, up)) return false;
        if (right) {  // root split: grow the tree by one level
            auto nr = std::make_unique<Node>();
            nr->leaf = false;
            nr->keys.push_back(up);
            nr->kids.push_back(std::move(root));
            nr->kids.push_back(std::move(right));
            root = std::move(nr);
        }
        return true;
    }

    bool find(int64_t key, size_t& val) const {
        Node* n = findLeaf(key);
        auto it = std::lower_bound(n->keys.begin(), n->keys.end(), key);
        if (it == n->keys.end() || *it != key) return false;
        val = n->vals[it - n->keys.begin()];
        return true;
    }

    bool erase(int64_t key) {
        Node* n = findLeaf(key);
        auto it = std::lower_bound(n->keys.begin(), n->keys.end(), key);
        if (it == n->keys.end() || *it != key) return false;
        size_t i = it - n->keys.begin();
        n->keys.erase(it);
        n->vals.erase(n->vals.begin() + i);
        return true;
    }

    // fn(key, value) -> bool; return false to stop early. Visits keys >= lo in order.
    template <class F>
    void scanFrom(int64_t lo, F fn) const {
        Node* n = findLeaf(lo);
        size_t i = std::lower_bound(n->keys.begin(), n->keys.end(), lo) - n->keys.begin();
        for (; n; n = n->next, i = 0)
            for (; i < n->keys.size(); ++i)
                if (!fn(n->keys[i], n->vals[i])) return;
    }

    template <class F>
    void scan(F fn) const { scanFrom(std::numeric_limits<int64_t>::min(), fn); }
};
