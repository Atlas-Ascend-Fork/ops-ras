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

#include <dlfcn.h>
#include <type_traits>

#include "opdev/op_executor.h"
#include "opdev/op_log.h"
#include "../matmul_abft_verify_checks.h"

#if __has_include("aclnnInner_matmul_abft_verify.h")
// The opbuild-generated header only exists in builds that run opbuild, so it is never a hard
// dependency. Where it does exist it is used to check the prototypes below at compile time.
#include "aclnnInner_matmul_abft_verify.h"
#define MATMUL_ABFT_VERIFY_HAVE_INNER_HEADER 1
#endif

namespace {
using AclnnInnerGetWorkspaceSizeFunc = aclnnStatus (*)(
    const aclTensor*, const aclTensor*, const aclTensor*, const aclTensor*, double, const aclTensor*, uint64_t*,
    aclOpExecutor**);
using AclnnInnerFunc = aclnnStatus (*)(void*, uint64_t, aclOpExecutor*, aclrtStream);

#if defined(MATMUL_ABFT_VERIFY_HAVE_INNER_HEADER)
// The prototypes above are hand-written because the generated header is not available in every
// build. Wherever it is available, pin them to the generated declarations so that a mismatch
// (attribute type, parameter order, constness) is a compile error instead of a garbage e_max or
// a bad pointer dereference at run time.
static_assert(
    std::is_same_v<decltype(&aclnnInnerMatmulAbftVerifyGetWorkspaceSize), AclnnInnerGetWorkspaceSizeFunc>,
    "aclnnInnerMatmulAbftVerifyGetWorkspaceSize does not match the hand-written prototype");
static_assert(
    std::is_same_v<decltype(&aclnnInnerMatmulAbftVerify), AclnnInnerFunc>,
    "aclnnInnerMatmulAbftVerify does not match the hand-written prototype");
#endif

// Handle of the library this file is compiled into. A host that loads libopapi with
// dlopen(RTLD_LOCAL) keeps this library's symbols out of the global scope that
// dlsym(RTLD_DEFAULT, ...) searches, so the inner symbols have to be looked up through it too.
void* GetSelfHandle()
{
    static void* handle = []() -> void* {
        Dl_info info{};
        if (dladdr(reinterpret_cast<const void*>(&aclnnMatmulAbftVerifyGetWorkspaceSize), &info) == 0 ||
            info.dli_fname == nullptr) {
            return nullptr;
        }
        return dlopen(info.dli_fname, RTLD_NOW | RTLD_NOLOAD);
    }();
    return handle;
}

// Resolve the opbuild-generated inner implementation at runtime. This avoids a compile-time
// dependency on aclnnInner_matmul_abft_verify.h, which is only generated in builds that run
// opbuild, while still reaching the generated NNOPBASE executor path.
template <typename FuncType>
FuncType ResolveInner(const char* symbol)
{
    // The global scope is searched first so that the symbol stays interposable; this library's
    // own handle covers the RTLD_LOCAL case. A failed lookup is not cached, because the symbol
    // may become visible later in the process lifetime.
    void* resolved = dlsym(RTLD_DEFAULT, symbol);
    if (resolved == nullptr) {
        void* self = GetSelfHandle();
        if (self != nullptr) {
            resolved = dlsym(self, symbol);
        }
    }
    if (resolved == nullptr) {
        const char* error = dlerror();
        OP_LOGE(ACLNN_ERR_INNER_NULLPTR, "%s is not available: %s", symbol, error != nullptr ? error : "unknown error");
        return nullptr;
    }
    return reinterpret_cast<FuncType>(resolved);
}

AclnnInnerGetWorkspaceSizeFunc GetInnerGetWorkspaceSize()
{
    return ResolveInner<AclnnInnerGetWorkspaceSizeFunc>("aclnnInnerMatmulAbftVerifyGetWorkspaceSize");
}

AclnnInnerFunc GetInnerRun() { return ResolveInner<AclnnInnerFunc>("aclnnInnerMatmulAbftVerify"); }
} // namespace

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
    // The kernel writes ceil(M / COMP_PACK) * ceil(N / L1_TILE_N) bytes into comp_row, so the
    // output tensor has to match the shape the op infers. A smaller buffer would be overrun.
    int64_t compRowLength = 0;
    const int64_t m = a->GetViewShape().GetDim(0);
    const int64_t n = b->GetViewShape().GetDim(1);
    if (!matmul_abft_verify::CompRowLength(m, n, compRowLength) || compRow->GetDataType() != op::DataType::DT_UINT8 ||
        compRow->GetViewShape().GetDimNum() != 1 || compRow->GetViewShape().GetDim(0) != compRowLength) {
        OP_LOGE(ACLNN_ERR_PARAM_INVALID, "Expected comp_row of dtype uint8 with %ld elements", compRowLength);
        return ACLNN_ERR_PARAM_INVALID;
    }

    auto inner = GetInnerGetWorkspaceSize();
    if (inner == nullptr) {
        OP_LOGE(ACLNN_ERR_INNER_NULLPTR, "aclnnInnerMatmulAbftVerifyGetWorkspaceSize is not available");
        return ACLNN_ERR_INNER_NULLPTR;
    }
    return inner(a, b, c, checksumWeight, eMax, compRow, workspaceSize, executor);
}

aclnnStatus aclnnMatmulAbftVerify(
    void* workspace, uint64_t workspaceSize, aclOpExecutor* executor, aclrtStream stream)
{
    auto inner = GetInnerRun();
    if (inner == nullptr) {
        OP_LOGE(ACLNN_ERR_INNER_NULLPTR, "aclnnInnerMatmulAbftVerify is not available");
        return ACLNN_ERR_INNER_NULLPTR;
    }
    return inner(workspace, workspaceSize, executor, stream);
}
