/**
 * Copyright (c) 2026 Huawei Technologies Co., Ltd.
 * This program is free software, you can redistribute it and/or modify it under the terms and conditions of
 * CANN Open Software License Agreement Version 2.0 (the "License").
 * Please refer to the License for details. You may not use this file except in compliance with the License.
 * THIS SOFTWARE IS PROVIDED ON AN "AS IS" BASIS, WITHOUT WARRANTIES OF ANY KIND, EITHER EXPRESS OR IMPLIED,
 * INCLUDING BUT NOT LIMITED TO NON-INFRINGEMENT, MERCHANTABILITY, OR FITNESS FOR A PARTICULAR PURPOSE.
 * See LICENSE in the root of the software repository for the full text of the License.
 */

#include "aclnn_matmul_abft_verify.h"

#include "aclnnInner_matmul_abft_verify.h"
#include "opdev/op_executor.h"
#include "opdev/op_log.h"
#include "../matmul_abft_verify_checks.h"

aclnnStatus aclnnMatmulAbftVerifyGetWorkspaceSize(
    const aclTensor* a, const aclTensor* b, const aclTensor* c, const aclTensor* checksumWeight,
    double eMax, const aclTensor* compRow, uint64_t* workspaceSize, aclOpExecutor** executor)
{
    if (a == nullptr || b == nullptr || c == nullptr || checksumWeight == nullptr ||
        compRow == nullptr || workspaceSize == nullptr || executor == nullptr) {
        return ACLNN_ERR_PARAM_NULLPTR;
    }
    if (!matmul_abft_verify::ValidInputTypes(
        a->GetDataType(), b->GetDataType(), c->GetDataType(), checksumWeight->GetDataType())) {
        OP_LOGE(ACLNN_ERR_PARAM_INVALID, "Unsupported MatmulAbftVerify input dtype combination");
        return ACLNN_ERR_PARAM_INVALID;
    }
    if (!matmul_abft_verify::ValidInputShapes(
        a->GetViewShape(), b->GetViewShape(), c->GetViewShape(), checksumWeight->GetViewShape(), false)) {
        OP_LOGE(ACLNN_ERR_PARAM_INVALID, "Expected A[M,K], B[K,N], C[M,N] and checksumWeight[N]");
        return ACLNN_ERR_PARAM_INVALID;
    }
    if (!matmul_abft_verify::ValidEMax(eMax)) {
        OP_LOGE(ACLNN_ERR_PARAM_INVALID, "eMax must be finite, nonnegative and within the FLOAT32 range");
        return ACLNN_ERR_PARAM_INVALID;
    }
    return aclnnInnerMatmulAbftVerifyGetWorkspaceSize(a, b, c, checksumWeight, eMax, compRow, workspaceSize, executor);
}

aclnnStatus aclnnMatmulAbftVerify(
    void* workspace, uint64_t workspaceSize, aclOpExecutor* executor, aclrtStream stream)
{
    return aclnnInnerMatmulAbftVerify(workspace, workspaceSize, executor, stream);
}
