// ================================================================================================================
// ----------------------------------------------------------------------------------------------------------------
//                                      FREQUENT PATTERN GROWTH
// ----------------------------------------------------------------------------------------------------------------
// ================================================================================================================
// The Python version is only an empty class skeleton; this is a complete FP-Growth implementation.
// 1. Count item supports, drop items below minSupport.
// 2. Insert each transaction (items sorted by descending support) into an FP-tree.
// 3. For every item, build its conditional pattern base from the header links and mine recursively.

#include <algorithm>
#include <iostream>
#include <map>
#include <memory>
#include <set>
#include <string>
#include <vector>

using namespace std;

using Itemset = vector<string>;

class FPGrowth {
    struct Node {
        string item;
        int count = 0;
        Node* parent = nullptr;
        map<string, unique_ptr<Node>> children;
    };

    struct Tree {
        unique_ptr<Node> root = make_unique<Node>();
        map<string, vector<Node*>> header;  // item -> nodes holding it
        map<string, int> support;
    };

    int minSupport;

    // weighted transactions: (items, count)
    Tree buildTree(const vector<pair<Itemset, int>>& transactions) const {
        Tree t;
        for (auto& [items, c] : transactions)
            for (auto& i : items) t.support[i] += c;

        for (auto& [items, c] : transactions) {
            Itemset filtered;
            for (auto& i : items)
                if (t.support[i] >= minSupport) filtered.push_back(i);
            sort(filtered.begin(), filtered.end(), [&](const string& a, const string& b) {
                if (t.support[a] != t.support[b]) return t.support[a] > t.support[b];
                return a < b;
            });

            Node* cur = t.root.get();
            for (auto& i : filtered) {
                auto& child = cur->children[i];
                if (!child) {
                    child = make_unique<Node>();
                    child->item = i;
                    child->parent = cur;
                    t.header[i].push_back(child.get());
                }
                child->count += c;
                cur = child.get();
            }
        }
        return t;
    }

    void mine(const Tree& t, const Itemset& suffix, vector<pair<Itemset, int>>& out) const {
        for (auto& [item, nodes] : t.header) {
            int sup = t.support.at(item);
            if (sup < minSupport) continue;

            Itemset pattern = suffix;
            pattern.insert(pattern.begin(), item);
            out.push_back({pattern, sup});

            // conditional pattern base: prefix paths ending at `item`
            vector<pair<Itemset, int>> base;
            for (Node* n : nodes) {
                Itemset path;
                for (Node* p = n->parent; p && p->parent; p = p->parent) path.push_back(p->item);
                if (!path.empty()) base.push_back({path, n->count});
            }
            if (!base.empty()) {
                Tree cond = buildTree(base);
                mine(cond, pattern, out);
            }
        }
    }

public:
    explicit FPGrowth(int minSupport) : minSupport(minSupport) {}

    vector<pair<Itemset, int>> fit(const vector<Itemset>& transactions) const {
        vector<pair<Itemset, int>> weighted;
        for (auto& t : transactions) {
            set<string> uniq(t.begin(), t.end());
            weighted.push_back({Itemset(uniq.begin(), uniq.end()), 1});
        }
        Tree t = buildTree(weighted);
        vector<pair<Itemset, int>> result;
        mine(t, {}, result);
        for (auto& [s, c] : result) sort(s.begin(), s.end());
        sort(result.begin(), result.end(), [](auto& a, auto& b) {
            if (a.first.size() != b.first.size()) return a.first.size() < b.first.size();
            return a.first < b.first;
        });
        return result;
    }
};

int main() {
    vector<Itemset> transactions = {
        {"bread", "milk"},
        {"bread", "diaper", "beer", "eggs"},
        {"milk", "diaper", "beer", "cola"},
        {"bread", "milk", "diaper", "beer"},
        {"bread", "milk", "diaper", "cola"},
    };

    FPGrowth fp(3);
    cout << "Frequent itemsets (min support = 3):\n";
    for (auto& [items, support] : fp.fit(transactions)) {
        cout << "{";
        for (size_t i = 0; i < items.size(); ++i) cout << (i ? ", " : "") << items[i];
        cout << "} : " << support << "\n";
    }
    return 0;
}
