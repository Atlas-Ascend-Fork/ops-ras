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

#include "aclnn_kernels/cast.h"
#include "aclnn_kernels/contiguous.h"
#include "matmul_abft_verify_l0.h"
#include "opdev/op_dfx.h"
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

    auto uniqueExecutor = CREATE_EXECUTOR();
    CHECK_RET(uniqueExecutor.get() != nullptr, ACLNN_ERR_INNER_CREATE_EXECUTOR);

    auto aContiguous = l0op::Contiguous(a, uniqueExecutor.get());
    CHECK_RET(aContiguous != nullptr, ACLNN_ERR_INNER_NULLPTR);
    auto bContiguous = l0op::Contiguous(b, uniqueExecutor.get());
    CHECK_RET(bContiguous != nullptr, ACLNN_ERR_INNER_NULLPTR);
    auto cContiguous = l0op::Contiguous(c, uniqueExecutor.get());
    CHECK_RET(cContiguous != nullptr, ACLNN_ERR_INNER_NULLPTR);
    auto weightContiguous = l0op::Contiguous(checksumWeight, uniqueExecutor.get());
    CHECK_RET(weightContiguous != nullptr, ACLNN_ERR_INNER_NULLPTR);

    auto compRowOut = l0op::MatmulAbftVerify(
        aContiguous, bContiguous, cContiguous, weightContiguous, static_cast<float>(eMax), uniqueExecutor.get());
    CHECK_RET(compRowOut != nullptr, ACLNN_ERR_INNER_NULLPTR);

    auto castCompRow = l0op::Cast(compRowOut, compRow->GetDataType(), uniqueExecutor.get());
    CHECK_RET(castCompRow != nullptr, ACLNN_ERR_INNER_NULLPTR);
    auto viewCopyCompRow = l0op::ViewCopy(castCompRow, compRow, uniqueExecutor.get());
    CHECK_RET(viewCopyCompRow != nullptr, ACLNN_ERR_INNER_NULLPTR);

    *workspaceSize = uniqueExecutor->GetWorkspaceSize();
    uniqueExecutor.ReleaseTo(executor);
    return ACLNN_SUCCESS;
}

aclnnStatus aclnnMatmulAbftVerify(
    void* workspace, uint64_t workspaceSize, aclOpExecutor* executor, aclrtStream stream)
{
    L2_DFX_PHASE_2(aclnnMatmulAbftVerify);
    return CommonOpExecutorRun(workspace, workspaceSize, executor, stream);
}
