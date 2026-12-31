# ----------------------------------------------------------------------------
# This program is free software, you can redistribute it and/or modify.
# Copyright (c) 2026 Huawei Technologies Co., Ltd.
# This file is a part of the CANN Open Software.
# Licensed under CANN Open Software License Agreement Version 2.0 (the "License").
# Please refer to the License for details. You may not use this file except in compliance with the License.
# THIS SOFTWARE IS PROVIDED ON AN "AS IS" BASIS, WITHOUT WARRANTIES OF ANY KIND, EITHER EXPRESS OR IMPLIED,
# INCLUDING BUT NOT LIMITED TO NON-INFRINGEMENT, MERCHANTABILITY, OR FITNESS FOR A PARTICULAR PURPOSE.
# See LICENSE in the root of the software repository for the full text of the License.
# ----------------------------------------------------------------------------

# Crypto 的 AICPU kernel 依赖 OpenSSL（EVP_* / RAND_bytes）。
# 依赖解析方式与 cmake/modules 下其它依赖一致：find_package(crypto MODULE) + 本模块。
#
# 解析顺序（device 侧先试 opensdk，再回落 OpenSSL）：
#   1) opensdk：canndev 侧把 opensdk 提供的 crypto_static 链进 libcpu_kernels.so，这里优先复用
#      opensdk 自带的 CMake 包（cmake/modules/Findcrypto.cmake 或 cmake 下的 config 包）导出的
#      crypto_static / crypto 目标，并把它解析成具体的库文件与头文件目录；
#   2) OpenSSL：在显式路径与 CANN/opensdk 路径下按文件查找 openssl/evp.h 与 libcrypto。
# 两步都拿不到时 crypto_FOUND 为 FALSE，由调用方决定跳过或报错。
#
# 可显式指定（device 侧强烈建议显式给，避免误取 host 库）：
#   -DCRYPTO_ROOT=<openssl 安装前缀>        或环境变量 RAS_CRYPTO_ROOT
#   -DCRYPTO_INCLUDE_DIR=<含 openssl/evp.h 的目录>
#   -DCRYPTO_STATIC_LIBRARY / -DCRYPTO_SHARED_LIBRARY=<libcrypto 绝对路径>
# 显式指定 CRYPTO_ROOT / RAS_CRYPTO_ROOT 时跳过阶段 1。
#
# 交叉编译（编译器为 aarch64）时只在显式路径与 CANN/opensdk 路径中查找，不回落系统默认路径；
# 找不到时 crypto_FOUND 为 FALSE，由调用方处理（当前 device 侧为 WARNING + 跳过），避免把 host 的 libcrypto 链进 device 侧 .so。
# 注意：find_path/find_library 结果会缓存，device 构建与 host UT 请使用不同的 build 目录。

if(crypto_FOUND)
  message(STATUS "Package crypto has been found.")
  return()
endif()

# 阶段 1 会 include opensdk 自带模块，它可能再次触发本模块，这里防递归。
if(_RAS_CRYPTO_RESOLVING)
  return()
endif()
set(_RAS_CRYPTO_RESOLVING TRUE)

set(_crypto_cross FALSE)
if("${CMAKE_CXX_COMPILER}" MATCHES "aarch64" OR "${CMAKE_C_COMPILER}" MATCHES "aarch64")
  set(_crypto_cross TRUE)
endif()

# ---------------------------------------------------------------------------
# 阶段 1：opensdk 提供的 crypto（canndev 侧链接的 crypto_static）
# 仅在 device 侧（aarch64 交叉编译）启用，host UT 不复用 opensdk 的库。
# ---------------------------------------------------------------------------
set(_crypto_opensdk_dir "")
if(ASCEND_DIR AND IS_DIRECTORY "${ASCEND_DIR}/opensdk/opensdk")
  set(_crypto_opensdk_dir "${ASCEND_DIR}/opensdk/opensdk")
endif()

set(_crypto_opensdk_target "")
if(NOT _crypto_cross)
  message(STATUS "crypto: host build, skip opensdk package")
elseif(NOT _crypto_opensdk_dir)
  message(STATUS "crypto: opensdk not found under ${ASCEND_DIR}, skip opensdk package")
elseif(CRYPTO_ROOT OR DEFINED ENV{RAS_CRYPTO_ROOT})
  message(STATUS "crypto: CRYPTO_ROOT/RAS_CRYPTO_ROOT given, skip opensdk package")
else()
  message(STATUS "crypto: try opensdk package under ${_crypto_opensdk_dir}")
  if(NOT DEFINED OPENSDK_DIR)
    set(OPENSDK_DIR "${_crypto_opensdk_dir}")
  endif()
  if(EXISTS "${_crypto_opensdk_dir}/cmake/modules/Findcrypto.cmake")
    include("${_crypto_opensdk_dir}/cmake/modules/Findcrypto.cmake")
  endif()
  if(NOT TARGET crypto_static AND NOT TARGET crypto)
    find_package(crypto CONFIG QUIET PATHS "${_crypto_opensdk_dir}/cmake" NO_DEFAULT_PATH)
  endif()
  if(TARGET crypto_static)
    set(_crypto_opensdk_target crypto_static)
  elseif(TARGET crypto)
    set(_crypto_opensdk_target crypto)
  endif()
endif()

# opensdk 目标必须能落到具体的库文件与头文件目录，否则回落阶段 2。
set(_crypto_opensdk_lib "")
set(_crypto_opensdk_inc "")
if(_crypto_opensdk_target)
  foreach(_prop IMPORTED_LOCATION IMPORTED_LOCATION_RELEASE IMPORTED_IMPLIB)
    get_target_property(_val ${_crypto_opensdk_target} ${_prop})
    if(_val AND NOT _crypto_opensdk_lib AND EXISTS "${_val}")
      set(_crypto_opensdk_lib "${_val}")
    endif()
  endforeach()

  get_target_property(_incs ${_crypto_opensdk_target} INTERFACE_INCLUDE_DIRECTORIES)
  if(_incs)
    foreach(_inc IN LISTS _incs)
      string(FIND "${_inc}" "$<" _has_genex)
      if(_has_genex EQUAL -1 AND NOT _crypto_opensdk_inc AND EXISTS "${_inc}/openssl/evp.h")
        set(_crypto_opensdk_inc "${_inc}")
      endif()
    endforeach()
  endif()

  if(NOT _crypto_opensdk_lib OR NOT _crypto_opensdk_inc)
    message(STATUS
      "crypto: opensdk target ${_crypto_opensdk_target} is not usable "
      "(lib=${_crypto_opensdk_lib}, inc=${_crypto_opensdk_inc}), fall back to OpenSSL lookup")
    set(_crypto_opensdk_target "")
  endif()
endif()

if(_crypto_opensdk_target)
  set(CRYPTO_INCLUDE_DIR "${_crypto_opensdk_inc}")
  set(CRYPTO_INCLUDE_DIRS "${_crypto_opensdk_inc}")
  set(CRYPTO_LIBRARY_ANY "${_crypto_opensdk_lib}")
  set(CRYPTO_LINK_TARGET ${_crypto_opensdk_target})
  if(_crypto_opensdk_target STREQUAL "crypto_static")
    # 静态 libcrypto 自身通常还依赖 dl / pthread。
    set(CRYPTO_LINK_LIBS "${_crypto_opensdk_lib}" -ldl -lpthread)
  else()
    set(CRYPTO_LINK_LIBS "${_crypto_opensdk_lib}")
  endif()
  set(crypto_FOUND TRUE)
  message(STATUS "crypto: opensdk target=${_crypto_opensdk_target}")
  message(STATUS "crypto: include=${CRYPTO_INCLUDE_DIR}")
  message(STATUS "crypto: library=${CRYPTO_LIBRARY_ANY} (cross=${_crypto_cross})")
  unset(_RAS_CRYPTO_RESOLVING)
  return()
endif()

# ---------------------------------------------------------------------------
# 阶段 2：按文件查找 OpenSSL 头文件与 libcrypto
# ---------------------------------------------------------------------------
set(_crypto_hint_roots "")
if(CRYPTO_ROOT)
  list(APPEND _crypto_hint_roots "${CRYPTO_ROOT}")
endif()
if(DEFINED ENV{RAS_CRYPTO_ROOT})
  list(APPEND _crypto_hint_roots "$ENV{RAS_CRYPTO_ROOT}")
endif()
if(ASCEND_DIR)
  list(APPEND _crypto_hint_roots
    "${ASCEND_DIR}/opensdk/opensdk"
    "${ASCEND_DIR}/${SYSTEM_PREFIX}"
    "${ASCEND_DIR}"
  )
endif()
message(STATUS "crypto: search roots: ${_crypto_hint_roots} (cross=${_crypto_cross})")

if(_crypto_cross)
  find_path(CRYPTO_INCLUDE_DIR NAMES openssl/evp.h
    HINTS ${_crypto_hint_roots}
    PATH_SUFFIXES include
    NO_DEFAULT_PATH)
  find_library(CRYPTO_STATIC_LIBRARY NAMES libcrypto.a
    HINTS ${_crypto_hint_roots}
    PATH_SUFFIXES lib lib64
    NO_DEFAULT_PATH)
  find_library(CRYPTO_SHARED_LIBRARY NAMES libcrypto.so
    HINTS ${_crypto_hint_roots}
    PATH_SUFFIXES lib lib64
    NO_DEFAULT_PATH)
else()
  find_path(CRYPTO_INCLUDE_DIR NAMES openssl/evp.h
    HINTS ${_crypto_hint_roots}
    PATH_SUFFIXES include)
  find_library(CRYPTO_STATIC_LIBRARY NAMES libcrypto.a
    HINTS ${_crypto_hint_roots}
    PATH_SUFFIXES lib lib64)
  find_library(CRYPTO_SHARED_LIBRARY NAMES libcrypto.so
    HINTS ${_crypto_hint_roots}
    PATH_SUFFIXES lib lib64)
endif()

set(CRYPTO_LIBRARY_ANY "")
if(CRYPTO_STATIC_LIBRARY)
  set(CRYPTO_LIBRARY_ANY "${CRYPTO_STATIC_LIBRARY}")
elseif(CRYPTO_SHARED_LIBRARY)
  set(CRYPTO_LIBRARY_ANY "${CRYPTO_SHARED_LIBRARY}")
endif()

include(FindPackageHandleStandardArgs)
find_package_handle_standard_args(crypto
  FOUND_VAR
    crypto_FOUND
  REQUIRED_VARS
    CRYPTO_INCLUDE_DIR
    CRYPTO_LIBRARY_ANY
)

if(crypto_FOUND)
  set(CRYPTO_INCLUDE_DIRS "${CRYPTO_INCLUDE_DIR}")

  add_library(crypto_headers INTERFACE IMPORTED)
  target_include_directories(crypto_headers INTERFACE "${CRYPTO_INCLUDE_DIR}")

  if(CRYPTO_STATIC_LIBRARY)
    add_library(crypto_static STATIC IMPORTED)
    set_target_properties(crypto_static PROPERTIES
      INTERFACE_INCLUDE_DIRECTORIES "${CRYPTO_INCLUDE_DIR}"
      IMPORTED_LOCATION "${CRYPTO_STATIC_LIBRARY}"
    )
    # 静态 libcrypto 自身通常还依赖 dl / pthread。
    set(CRYPTO_LINK_LIBS "${CRYPTO_STATIC_LIBRARY}" -ldl -lpthread)
    set(CRYPTO_LINK_TARGET crypto_static)
  else()
    add_library(crypto SHARED IMPORTED)
    set_target_properties(crypto PROPERTIES
      INTERFACE_INCLUDE_DIRECTORIES "${CRYPTO_INCLUDE_DIR}"
      IMPORTED_LOCATION "${CRYPTO_SHARED_LIBRARY}"
    )
    set(CRYPTO_LINK_LIBS "${CRYPTO_SHARED_LIBRARY}")
    set(CRYPTO_LINK_TARGET crypto)
  endif()

  message(STATUS "crypto: include=${CRYPTO_INCLUDE_DIR}")
  message(STATUS "crypto: library=${CRYPTO_LIBRARY_ANY} (target=${CRYPTO_LINK_TARGET}, cross=${_crypto_cross})")
endif()

unset(_RAS_CRYPTO_RESOLVING)
