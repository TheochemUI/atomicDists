#pragma once
#include "Distance.hpp"
#include <algorithm>
#include <cmath>
#include <type_traits>

namespace atmdist::distance {
template <typename T> class LpDistance {
public:
  explicit LpDistance(double p) : p_(p) {
    if (!(p_ > 0) || std::isinf(p_)) {
      throw std::invalid_argument("p must be finite and greater than 0");
    }
  }

  double p() const { return p_; }

  T operator()(const std::vector<T> &vec1, const std::vector<T> &vec2) const {
    if (vec1.size() != vec2.size()) {
      throw std::invalid_argument(
          "Vectors must have the same size for distance calculation");
    }

    // Powers of the differences themselves overflow or vanish for a large p, so
    // they are taken relative to the largest difference
    using Real = std::common_type_t<T, double>;
    Real scale = 0;
    for (size_t i = 0; i < vec1.size(); ++i) {
      scale = std::max<Real>(scale, std::abs(vec1[i] - vec2[i]));
    }
    if (scale == 0 || std::isinf(scale)) {
      scale = 1;
    }

    Real sum = 0;
    for (size_t i = 0; i < vec1.size(); ++i) {
      Real diff = std::abs(vec1[i] - vec2[i]);
      sum += std::pow(diff / scale, p_);
    }

    return scale * std::pow(sum, 1.0 / p_);
  }

private:
  double p_;
};
} // namespace atmdist::distance
