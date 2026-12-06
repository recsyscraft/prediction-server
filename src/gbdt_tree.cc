#include "gbdt_tree.h"

#include <cmath>
#include <set>
#include <stdexcept>

namespace prediction::gbdt {

Tree::Tree(const Fields& f, std::size_t columns) {
    int count = Integer(Required(f, "num_leaves"));
    if (count < 1 || count > 1000000 || Integer(Required(f, "num_cat")) != 0 ||
        Integer(Required(f, "is_linear")) != 0) {
        throw std::runtime_error("only numerical, non-linear-leaf trees are supported");
    }

    features = List<int>(Required(f, "split_feature"));
    decisions = List<int>(Required(f, "decision_type"));
    left = List<int>(Required(f, "left_child"));
    right = List<int>(Required(f, "right_child"));
    thresholds = List<double>(Required(f, "threshold"));
    leaves = List<double>(Required(f, "leaf_value"));

    const auto n = static_cast<std::size_t>(count - 1);
    if (features.size() != n || decisions.size() != n || left.size() != n || right.size() != n ||
        thresholds.size() != n || leaves.size() != n + 1) {
        throw std::runtime_error("inconsistent tree array sizes");
    }

    for (double v : leaves) {
        if (!std::isfinite(v)) {
            throw std::runtime_error("non-finite leaf");
        }
    }
    for (std::size_t i = 0; i < n; ++i) {
        if (features[i] < 0 || static_cast<std::size_t>(features[i]) >= columns ||
            decisions[i] < 0 || decisions[i] > 11 || (decisions[i] & 1) ||
            !std::isfinite(thresholds[i])) {
            throw std::runtime_error("unsupported split");
        }
        for (int child : {left[i], right[i]}) {
            if (child >= count - 1 || child < -count) {
                throw std::runtime_error("invalid child index");
            }
        }
    }

    // Iterative graph validation prevents cycles, shared children and
    // unreachable nodes.
    std::vector<int> pending{n == 0 ? -1 : 0};
    std::set<int> seen;
    while (!pending.empty()) {
        int node = pending.back();
        pending.pop_back();
        if (!seen.insert(node).second) {
            throw std::runtime_error("cycle or shared child");
        }
        if (node >= 0) {
            pending.push_back(left[node]);
            pending.push_back(right[node]);
        }
    }
    if (seen.size() != 2 * n + 1) {
        throw std::runtime_error("unreachable tree node");
    }
}

double Tree::Eval(const float* row) const {
    int node = features.empty() ? -1 : 0;
    while (node >= 0) {
        double value = row[features[node]];
        const int missing_type = (decisions[node] >> 2) & 3;
        // LightGBM numeric split: default-left bit 1; missing type bits 2..3.
        if (std::isnan(value) && missing_type != 2) {
            value = 0;
        }
        bool missing = (missing_type == 2 && std::isnan(value)) ||
                       (missing_type == 1 && std::abs(value) <= 1e-35);
        bool go_left = missing ? (decisions[node] & 2) != 0 : value <= thresholds[node];
        node = go_left ? left[node] : right[node];
    }
    return leaves[static_cast<std::size_t>(-static_cast<long long>(node) - 1)];
}

}  // namespace prediction::gbdt
