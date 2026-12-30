# ----------------------------------------------------------------------------
# This program is free software, you can redistribute it and/or modify it.
# Copyright (c) 2026 Huawei Technologies Co., Ltd.
# This file is a part of the CANN Open Software.
# Licensed under CANN Open Software License Agreement Version 2.0 (the "License").
# Please refer to the License for details. You may not use this file except in compliance with the License.
# THIS SOFTWARE IS PROVIDED ON AN "AS IS" BASIS, WITHOUT WARRANTIES OF ANY KIND, EITHER EXPRESS OR IMPLIED, INCLUDING
# BUT NOT LIMITED TO NON-INFRINGEMENT, MERCHANTABILITY, OR FITNESS FOR A PARTICULAR PURPOSE.
# See LICENSE in the root of the software repository for the full text of the License.
# ----------------------------------------------------------------------------
set(ASCEND_OP_NAME "" CACHE STRING "Ascend op names to compile")
set(OP_TYPE "obfuscation_setup")

skip_aicpu_kernel("${OP_TYPE}" "${ASCEND_OP_NAME}")
if(SKIP_AICPU_FLAG)
  return()
endif()


# UT（host 侧）：kernel 与用例经 cmake/ut.cmake 的 AddAicpuOpTestCase 接入；
# device 侧对象库只在非 UT 构建中生成，避免同一份 kernel 被重复编译。
if(ENABLE_TEST AND (UT_TEST_ALL OR OP_KERNEL_AICPU_UT))
  AddAicpuOpTestCase(${OP_TYPE})
  if(TARGET ${OP_TYPE}_cases_obj)
    # 用例以 "aicpu/xxx.h" 形式引用 common/inc 下的共享头
    target_include_directories(${OP_TYPE}_cases_obj PRIVATE ${PROJECT_SOURCE_DIR}/common/inc)
  endif()
  return()
endif()

if (BUILD_WITH_INSTALLED_DEPENDENCY_CANN_PKG)
  if (NOT (UT_TEST_ALL OR OP_KERNEL_AICPU_UT))
    add_definitions(-D_GLIBCXX_USE_CXX11_ABI=1)
    set(CMAKE_CXX_COMPILER ${ASCEND_DIR}/toolkit/toolchain/hcc/bin/aarch64-target-linux-gnu-g++)
  endif()

  check_aicpu_builtin_pkg_allowed(obfuscation_setup)

  if (ENABLE_CUSTOM OR _AICPU_BUILTIN_PKG_ALLOWED)
    file(GLOB AICPU_SRC ${CMAKE_CURRENT_SOURCE_DIR}/*_aicpu.cpp)
    file(GLOB AICPU_OPDEF_SRC ${CMAKE_CURRENT_SOURCE_DIR}/*_aicpu_def.cpp)
    set_property(GLOBAL APPEND PROPERTY AICPU_OP_DEF_FILES ${AICPU_OPDEF_SRC})

    set(OBJ_NAME obfuscation_setup_cust_obj)
    add_aicpu_cust_kernel_modules(${OBJ_NAME})
    target_sources(${OBJ_NAME} PRIVATE ${AICPU_SRC})
  endif()
else()
  message(STATUS "[obfuscation_setup] AICPU kernel is built only with installed CANN package; op_host wiring stays in op_host/CMakeLists.txt.")
endif()
