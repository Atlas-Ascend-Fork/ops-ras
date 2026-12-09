# ----------------------------------------------------------------------------
# Copyright (c) 2026 Huawei Technologies Co., Ltd.
# This program is free software, you can redistribute it and/or modify.
# This file is a part of the CANN Open Software.
# Licensed under CANN Open Software License Agreement Version 2.0 (the "License").
# Please refer to the License for details. You may not use this file except in compliance with the License.
# THIS SOFTWARE IS PROVIDED ON AN "AS IS" BASIS, WITHOUT WARRANTIES OF ANY KIND, EITHER EXPRESS OR IMPLIED, INCLUDING BUT NOT LIMITED TO NON-INFRINGEMENT, MERCHANTABILITY, OR FITNESS FOR A PARTICULAR PURPOSE.
# See LICENSE in the root of the software repository for the full text of the License.
# ----------------------------------------------------------------------------


# MatmulAbftVerify exposes a hand-written public ACLNN API that validates its inputs and then
# delegates to the opbuild-generated inner implementation. The inner function is resolved at
# runtime, so the public API does not depend on the generated inner header at compile time.
set(ENABLE_GEN_ACLNN ON CACHE BOOL "Generate ACLNN APIs from operator definitions" FORCE)

# Remove the public stubs that earlier build directories generated for this operator.
file(REMOVE
  ${ASCEND_AUTOGEN_PATH}/aclnn_matmul_abft_verify.cpp
  ${ASCEND_AUTOGEN_PATH}/aclnn_matmul_abft_verify.h
)

add_modules_sources(
  HOSTNAME ${OPHOST_NAME}
  MODE PRIVATE
  DIR ${CMAKE_CURRENT_SOURCE_DIR}
  OPTYPE matmul_abft_verify
  ACLNNTYPE aclnn_inner
)

# Put the generated inner header on the include path so that the public API can check its
# hand-written prototypes against the generated declarations with __has_include and
# static_assert. This is not a hard dependency: in builds that do not run opbuild the header is
# absent, __has_include is false and the public API falls back to resolving the symbols at
# run time.
target_include_directories(${OPHOST_NAME}_opapi_obj PRIVATE ${ASCEND_AUTOGEN_PATH}/inner)
