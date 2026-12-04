/**
 * Copyright (c) 2026 Huawei Technologies Co., Ltd.
 * This program is free software, you can redistribute it and/or modify it under the terms and conditions of
 * CANN Open Software License Agreement Version 2.0 (the "License").
 * Please refer to the License for details. You may not use this file except in compliance with the License.
 * THIS SOFTWARE IS PROVIDED ON AN "AS IS" BASIS, WITHOUT WARRANTIES OF ANY KIND, EITHER EXPRESS OR IMPLIED,
 * INCLUDING BUT NOT LIMITED TO NON-INFRINGEMENT, MERCHANTABILITY, OR FITNESS FOR A PARTICULAR PURPOSE.
 * See LICENSE in the root of the software repository for the full text of the License.
 */

/*!
 * \file matmul_abft_verify_infershape.cpp
 * \brief MatmulAbftVerify shape and dtype inference.
 */
#include "register/op_impl_registry.h"
#include "log/log.h"
#include "matmul_abft_verify_checks.h"

namespace ops {
namespace {
constexpr int64_t L1_TILE_N = 256;
constexpr int64_t COMP_PACK = 8;

} // namespace

static ge::graphStatus InferShapeMatmulAbftVerify(gert::InferShapeContext* context)
{
    using namespace matmul_abft_verify;
    const auto* a = context->GetInputShape(0);
    const auto* b = context->GetInputShape(1);
    const auto* c = context->GetInputShape(2);
    const auto* weight = context->GetInputShape(3);
    auto* output = context->GetOutputShape(0);
    OP_CHECK_NULL_WITH_CONTEXT(context, a);
    OP_CHECK_NULL_WITH_CONTEXT(context, b);
    OP_CHECK_NULL_WITH_CONTEXT(context, c);
    OP_CHECK_NULL_WITH_CONTEXT(context, weight);
    OP_CHECK_NULL_WITH_CONTEXT(context, output);
    OP_CHECK_IF(!ValidInputShapes(*a, *b, *c, *weight, true),
        OP_LOGE(context->GetNodeName(), "Expected A[M,K], B[K,N], C[M,N] and checksum_weight[N]"),
        return ge::GRAPH_FAILED);

    const int64_t m = a->GetDim(0);
    const int64_t n = b->GetDim(1);
    int64_t length = UNKNOWN_DIM;
    if (m != UNKNOWN_DIM && n != UNKNOWN_DIM) {
        const int64_t rows = m / COMP_PACK + (m % COMP_PACK != 0);
        const int64_t tiles = n / L1_TILE_N + (n % L1_TILE_N != 0);
        OP_CHECK_IF(rows > std::numeric_limits<int64_t>::max() / tiles,
            OP_LOGE(context->GetNodeName(), "comp_row length exceeds int64 range"), return ge::GRAPH_FAILED);
        length = rows * tiles;
    }
    output->SetDimNum(1);
    output->SetDim(0, length);
    return ge::GRAPH_SUCCESS;
}

static ge::graphStatus InferDataTypeMatmulAbftVerify(gert::InferDataTypeContext* context)
{
    OP_CHECK_IF(!matmul_abft_verify::ValidInputTypes(context->GetInputDataType(0), context->GetInputDataType(1),
                    context->GetInputDataType(2), context->GetInputDataType(3)),
        OP_LOGE(context->GetNodeName(), "Unsupported MatmulAbftVerify input dtype combination"),
        return ge::GRAPH_FAILED);
    context->SetOutputDataType(0, ge::DT_UINT8);
    return ge::GRAPH_SUCCESS;
}

IMPL_OP_INFERSHAPE(MatmulAbftVerify).InferShape(InferShapeMatmulAbftVerify).InferDataType(InferDataTypeMatmulAbftVerify);
} // namespace ops
