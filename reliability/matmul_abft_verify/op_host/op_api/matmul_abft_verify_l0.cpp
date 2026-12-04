/**
 * Copyright (c) 2026 Huawei Technologies Co., Ltd.
 * This program is free software, you can redistribute it and/or modify it under the terms and conditions of
 * CANN Open Software License Agreement Version 2.0 (the "License").
 * Please refer to the License for details. You may not use this file except in compliance with the License.
 * THIS SOFTWARE IS PROVIDED ON AN "AS IS" BASIS, WITHOUT WARRANTIES OF ANY KIND, EITHER EXPRESS OR IMPLIED,
 * INCLUDING BUT NOT LIMITED TO NON-INFRINGEMENT, MERCHANTABILITY, OR FITNESS FOR A PARTICULAR PURPOSE.
 * See LICENSE in the root of the software repository for the full text of the License.
 */

#include "matmul_abft_verify_l0.h"

#include "opdev/make_op_executor.h"
#include "opdev/op_def.h"
#include "opdev/op_dfx.h"
#include "opdev/op_executor.h"
#include "opdev/op_log.h"
#include "opdev/aicpu/aicpu_task.h"
#include "opdev/shape_utils.h"
#include "../matmul_abft_verify_checks.h"

using namespace op;

namespace l0op {
OP_TYPE_REGISTER(MatmulAbftVerify);

const aclTensor* MatmulAbftVerify(const aclTensor* a, const aclTensor* b, const aclTensor* c,
                                  const aclTensor* checksumWeight, float eMax, aclOpExecutor* executor)
{
    L0_DFX(MatmulAbftVerify, a, b, c, checksumWeight, eMax);
    int64_t length = 0;
    if (!matmul_abft_verify::CompRowLength(a->GetViewShape().GetDim(0), b->GetViewShape().GetDim(1), length)) {
        OP_LOGE(ACLNN_ERR_PARAM_INVALID, "comp_row length exceeds int64 range");
        return nullptr;
    }
    auto compRow = executor->AllocTensor({op::Shape({length})}, DataType::DT_UINT8);
    if (compRow == nullptr) {
        OP_LOGE(ACLNN_ERR_INNER_NULLPTR, "MatmulAbftVerify failed to allocate the comp_row tensor");
        return nullptr;
    }
    auto ret = ADD_TO_LAUNCHER_LIST_AICORE(
        MatmulAbftVerify, OP_ATTR_NAMES({"e_max"}), OP_INPUT(a, b, c, checksumWeight), OP_OUTPUT(compRow),
        OP_ATTR(eMax));
    if (ret != ACLNN_SUCCESS) {
        OP_LOGE(ACLNN_ERR_PARAM_INVALID, "MatmulAbftVerify ADD_TO_LAUNCHER_LIST_AICORE failed");
        return nullptr;
    }
    return compRow;
}
} // namespace l0op
