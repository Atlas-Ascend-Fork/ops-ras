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
 * \file aclnn_inner_stub.cpp
 * \brief Stub of the opbuild-generated inner implementation for the op_api UT.
 *
 * The generated inner implementation cannot run in the op_api UT process: it needs the
 * operator's InferShape / Tiling registrations, which the UT binary does not link, and NPU
 * runtime calls, which have no device to talk to. The UT covers the hand-written public entry
 * (parameter validation plus delegation), so the inner symbols are stubbed here.
 *
 * This file is linked into the UT executable, which is built with -rdynamic, so the public
 * entry's dlsym(RTLD_DEFAULT, ...) finds these stubs before the real implementations in libopapi.
 */

#include "aclnn/aclnn_base.h"
#include "opdev/op_executor.h"

extern "C" {
aclnnStatus aclnnInnerMatmulAbftVerifyGetWorkspaceSize(
    const aclTensor* a, const aclTensor* b, const aclTensor* c, const aclTensor* checksumWeight, double eMax,
    const aclTensor* compRow, uint64_t* workspaceSize, aclOpExecutor** executor)
{
    (void)a;
    (void)b;
    (void)c;
    (void)checksumWeight;
    (void)eMax;
    (void)compRow;
    if (workspaceSize != nullptr) {
        *workspaceSize = 0;
    }
    if (executor != nullptr) {
        *executor = nullptr;
    }
    return ACLNN_SUCCESS;
}

aclnnStatus aclnnInnerMatmulAbftVerify(
    void* workspace, uint64_t workspaceSize, aclOpExecutor* executor, aclrtStream stream)
{
    (void)workspace;
    (void)workspaceSize;
    (void)executor;
    (void)stream;
    return ACLNN_SUCCESS;
}
}
