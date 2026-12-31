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
set(OP_TYPE "crypto")

skip_aicpu_kernel("${OP_TYPE}" "${ASCEND_OP_NAME}")
if(SKIP_AICPU_FLAG)
  return()
endif()


# UT（host 侧）：kernel 与用例经 cmake/ut.cmake 的 AddAicpuOpTestCase 接入；
# device 侧对象库只在非 UT 构建中生成，避免同一份 kernel 被重复编译。
if(ENABLE_TEST AND (UT_TEST_ALL OR OP_KERNEL_AICPU_UT))
  # Crypto kernel 依赖 OpenSSL（EVP_* / RAND_bytes）；解析不到时只跳过 crypto 的 UT，
  # 其余算子的 AICPU UT 不受影响。
  find_package(crypto MODULE)
  if(NOT crypto_FOUND)
    message(WARNING
      "[crypto] OpenSSL not found, skip crypto AICPU UT. "
      "Pass -DCRYPTO_ROOT=<openssl prefix> or set env RAS_CRYPTO_ROOT.")
    return()
  endif()

  AddAicpuOpTestCase(${OP_TYPE})
  if(TARGET ${OP_TYPE}_cases_obj)
    target_include_directories(${OP_TYPE}_cases_obj PRIVATE
      ${PROJECT_SOURCE_DIR}/common/inc
      ${CRYPTO_INCLUDE_DIRS})
    target_link_libraries(${OP_TYPE}_cases_obj PRIVATE ${CRYPTO_LINK_LIBS})
    if(TARGET ${AICPU_OP_KERNEL_MODULE_NAME}_cases_obj)
      # OBJECT 库自身不做链接，libcrypto 需传递到最终 UT 动态库。
      target_link_libraries(${AICPU_OP_KERNEL_MODULE_NAME}_cases_obj PRIVATE ${CRYPTO_LINK_LIBS})
    endif()
  endif()
  return()
endif()

if (BUILD_WITH_INSTALLED_DEPENDENCY_CANN_PKG)
  if (NOT (UT_TEST_ALL OR OP_KERNEL_AICPU_UT))
    add_definitions(-D_GLIBCXX_USE_CXX11_ABI=1)
    set(CMAKE_CXX_COMPILER ${ASCEND_DIR}/toolkit/toolchain/hcc/bin/aarch64-target-linux-gnu-g++)
  endif()

  check_aicpu_builtin_pkg_allowed(crypto)

  if (ENABLE_CUSTOM OR _AICPU_BUILTIN_PKG_ALLOWED)
    # Crypto kernel 依赖 OpenSSL（EVP_* / RAND_bytes），按 cmake/modules 约定解析：
    # device 侧先试 opensdk 的 crypto_static，再回落 OpenSSL 文件查找。
    find_package(crypto MODULE)
    if(NOT crypto_FOUND)
      # 依赖缺失时只跳过 crypto 的 device 构建：不注册 op_def、不生成 kernel 对象、
      # 不登记额外链接库，其余算子的 AICPU 构建与打包不受影响；此时包内不含 crypto，
      # 继续使用 canndev 内置实现。
      message(WARNING
        "[crypto] crypto dependency not found (neither the opensdk crypto_static "
        "(${ASCEND_DIR}/opensdk/opensdk) nor OpenSSL (openssl/evp.h + libcrypto)); "
        "skip building the crypto AICPU kernel. Pass -DCRYPTO_ROOT=<openssl prefix> or "
        "set env RAS_CRYPTO_ROOT to build it; for the aarch64 device build the prefix "
        "must provide an aarch64 libcrypto.")
    else()
      file(GLOB AICPU_SRC ${CMAKE_CURRENT_SOURCE_DIR}/*_aicpu.cpp)
      file(GLOB AICPU_OPDEF_SRC ${CMAKE_CURRENT_SOURCE_DIR}/*_aicpu_def.cpp)
      set_property(GLOBAL APPEND PROPERTY AICPU_OP_DEF_FILES ${AICPU_OPDEF_SRC})

      set(OBJ_NAME crypto_cust_obj)
      add_aicpu_cust_kernel_modules(${OBJ_NAME})
      target_sources(${OBJ_NAME} PRIVATE ${AICPU_SRC})
      target_include_directories(${OBJ_NAME} PRIVATE ${CRYPTO_INCLUDE_DIRS})
      # OBJECT 库不参与最终链接，libras_aicpu_kernels.so 在 cmake/symbol.cmake 中链接，
      # 这里登记该 .so 额外需要的链接库。
      set_property(GLOBAL APPEND PROPERTY AICPU_KERNEL_EXTRA_LINK_LIBS ${CRYPTO_LINK_LIBS})
    endif()
  endif()
else()
  message(STATUS "[crypto] AICPU kernel is built only with installed CANN package; op_host wiring stays in op_host/CMakeLists.txt.")
endif()
