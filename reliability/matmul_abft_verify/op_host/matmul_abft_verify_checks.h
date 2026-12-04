/**
 * Copyright (c) 2026 Huawei Technologies Co., Ltd.
 * This program is free software, you can redistribute it and/or modify it under the terms and conditions of
 * CANN Open Software License Agreement Version 2.0 (the "License").
 * Please refer to the License for details. You may not use this file except in compliance with the License.
 * THIS SOFTWARE IS PROVIDED ON AN "AS IS" BASIS, WITHOUT WARRANTIES OF ANY KIND, EITHER EXPRESS OR IMPLIED,
 * INCLUDING BUT NOT LIMITED TO NON-INFRINGEMENT, MERCHANTABILITY, OR FITNESS FOR A PARTICULAR PURPOSE.
 * See LICENSE in the root of the software repository for the full text of the License.
 */

#ifndef MATMUL_ABFT_VERIFY_CHECKS_H
#define MATMUL_ABFT_VERIFY_CHECKS_H

#include <cmath>
#include <cstdint>
#include <initializer_list>
#include <limits>

namespace matmul_abft_verify {
constexpr int64_t UNKNOWN_DIM = -1;
constexpr int64_t COMP_PACK = 8;   // rows of C packed into one comp_row element
constexpr int64_t L1_TILE_N = 256; // columns of C covered by one comp_row element

template <typename DataType>
bool ValidInputTypes(DataType a, DataType b, DataType c, DataType weight)
{
    return (a == DataType::DT_BF16 || a == DataType::DT_FLOAT) &&
           a == b && c == DataType::DT_FLOAT && a == weight;
}

inline bool ValidEMax(double value)
{
    return std::isfinite(value) && value >= 0 && value <= std::numeric_limits<float>::max();
}

inline bool DimsMatch(int64_t a, int64_t b, bool dynamic)
{
    return a == b || (dynamic && (a == UNKNOWN_DIM || b == UNKNOWN_DIM));
}

template <typename Shape>
bool ValidInputShapes(const Shape& a, const Shape& b, const Shape& c, const Shape& weight, bool dynamic)
{
    if (a.GetDimNum() != 2 || b.GetDimNum() != 2 || c.GetDimNum() != 2 || weight.GetDimNum() != 1) {
        return false;
    }
    const auto m = a.GetDim(0);
    const auto k = a.GetDim(1);
    const auto n = b.GetDim(1);
    for (auto dim : {m, k, b.GetDim(0), n, c.GetDim(0), c.GetDim(1), weight.GetDim(0)}) {
        if (dim <= 0 && !(dynamic && dim == UNKNOWN_DIM)) {
            return false;
        }
    }
    return DimsMatch(k, b.GetDim(0), dynamic) && DimsMatch(m, c.GetDim(0), dynamic) &&
           DimsMatch(n, c.GetDim(1), dynamic) && DimsMatch(n, weight.GetDim(0), dynamic) &&
           DimsMatch(c.GetDim(1), weight.GetDim(0), dynamic);
}

// Length of the comp_row bitstream: ceil(M / COMP_PACK) * ceil(N / L1_TILE_N).
// An unknown M or N yields an unknown length. Returns false when the length does not fit in int64_t.
inline bool CompRowLength(int64_t m, int64_t n, int64_t& length)
{
    if (m == UNKNOWN_DIM || n == UNKNOWN_DIM) {
        length = UNKNOWN_DIM;
        return true;
    }
    const int64_t rows = m / COMP_PACK + (m % COMP_PACK != 0);
    const int64_t tiles = n / L1_TILE_N + (n % L1_TILE_N != 0);
    if (tiles <= 0 || rows > std::numeric_limits<int64_t>::max() / tiles) {
        return false;
    }
    length = rows * tiles;
    return true;
}
} // namespace matmul_abft_verify

#endif // MATMUL_ABFT_VERIFY_CHECKS_H
