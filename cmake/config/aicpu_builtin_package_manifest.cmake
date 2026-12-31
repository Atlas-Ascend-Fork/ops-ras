# ----------------------------------------------------------------------------
# This program is free software, you can redistribute it and/or modify.
# Copyright (c) 2026 Huawei Technologies Co., Ltd.
# This file is a part of the CANN Open Software.
# Licensed under CANN Open Software License Agreement Version 2.0 (the "License").
# Please refer to the License for details. You may not use this file except in compliance with the License.
# THIS SOFTWARE IS PROVIDED ON AN "AS IS" BASIS, WITHOUT WARRANTIES OF ANY KIND, EITHER EXPRESS OR IMPLIED, INCLUDING
# BUT NOT LIMITED TO NON-INFRINGEMENT, MERCHANTABILITY, OR FITNESS FOR A PARTICULAR PURPOSE.
# See LICENSE in the root of the software repository for the full text of the License.
# ----------------------------------------------------------------------------

# AICPU 内置包（built-in）算子开关清单。
# 默认全部 OFF：未列出的算子不进入内置包，运行时继续使用 canndev 内置实现；
# 列出 "<op_name>=ON" 的算子才会把 ops-ras 的 AICPU 实现打进内置包并生效。
# 自定义包（ENABLE_CUSTOM）不受本清单限制。
# 全部放行可设 FORCE_ALL 为 ON（改本文件，或传 -DAICPU_BUILTIN_PACKAGE_FORCE_ALL=ON）。

if(NOT DEFINED AICPU_BUILTIN_PACKAGE_FORCE_ALL)
  set(AICPU_BUILTIN_PACKAGE_FORCE_ALL OFF)
endif()

# 同一 build 目录重复 configure 时清单可能收缩，清掉上一次缓存的 AICPU cust obj 目标名。
unset(AICPU_CUST_OBJ_TARGETS CACHE)

set(AICPU_BUILTIN_PACKAGE_MANIFEST
  # 需要让 ops-ras 的 AICPU 实现进入内置包时，在此添加 "<op_name>=ON"。
  "obfuscation_setup=ON"
  "obfuscation_calculate=ON"
  # crypto 依赖 OpenSSL（见 cmake/modules/Findcrypto.cmake）；
  # 确认 device 侧 aarch64 libcrypto 可用后再打开：
  # "crypto=ON"
)

foreach(_entry ${AICPU_BUILTIN_PACKAGE_MANIFEST})
  if(NOT _entry MATCHES "^[a-z0-9_]+=ON$")
    message(WARNING "Invalid AICPU built-in package manifest entry '${_entry}' (expected '<op_name>=ON', case-sensitive); this entry will be ignored.")
  endif()
endforeach()
