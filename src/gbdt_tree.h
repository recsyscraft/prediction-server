#pragma once

#include <cstddef>
#include <vector>

#include "gbdt_fields.h"

namespace prediction::gbdt {

class Tree {
   public:
    explicit Tree(const Fields& fields, std::size_t columns);
    double Eval(const float* row) const;

   private:
    std::vector<int> features, decisions, left, right;
    std::vector<double> thresholds, leaves;
};

}  // namespace prediction::gbdt
