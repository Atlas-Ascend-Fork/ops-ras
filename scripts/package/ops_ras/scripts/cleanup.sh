#!/bin/bash
# ----------------------------------------------------------------------------
# Copyright (c) 2026 Huawei Technologies Co., Ltd.
# This program is free software, you can redistribute it and/or modify it under the terms and conditions of
# CANN Open Software License Agreement Version 2.0 (the "License").
# Please refer to the License for details. You may not use this file except in compliance with the License.
# THIS SOFTWARE IS PROVIDED ON AN "AS IS" BASIS, WITHOUT WARRANTIES OF ANY KIND, EITHER EXPRESS OR IMPLIED,
# INCLUDING BUT NOT LIMITED TO NON-INFRINGEMENT, MERCHANTABILITY, OR FITNESS FOR A PARTICULAR PURPOSE.
# See LICENSE in the root of the software repository for the full text of the License.
# ----------------------------------------------------------------------------

set -e

# 安全守卫：只允许删除这份 cleanup.sh 所属的已安装包目录。
target_dir="$(pwd -P)"
case "${target_dir}" in
    ""|"/"|"/etc"|"/usr"|"/var"|"/boot"|"/dev"|"/proc"|"/sys"|"/bin"|"/sbin"|"/lib"|"/lib64"|"/root")
        echo "[cleanup] 拒绝危险删除目标: \"${target_dir}\"" >&2
        exit 1
        ;;
esac

script_dir="$(cd -P -- "$(dirname -- "${BASH_SOURCE[0]}")" 2>/dev/null && pwd -P)" || script_dir=""
script_path="${script_dir}/$(basename -- "${BASH_SOURCE[0]}")"
expected_script="${target_dir}/share/info/ops_ras/script/cleanup.sh"
if [ -z "${script_dir}" ] || [ "${script_path}" != "${expected_script}" ] || [ ! -f "${expected_script}" ]; then
    echo "[cleanup] 拒绝删除非 OpsRas 安装目录: \"${target_dir}\"" >&2
    exit 1
fi

home_dir=""
if [ -n "${HOME:-}" ] && [ -d "${HOME}" ]; then
    home_dir="$(cd -P -- "${HOME}" 2>/dev/null && pwd -P)" || home_dir=""
fi
if [ -z "${home_dir}" ] && command -v getent >/dev/null 2>&1; then
    account_home="$(getent passwd "$(id -u)" | cut -d: -f6)" || account_home=""
    if [ -n "${account_home}" ] && [ -d "${account_home}" ]; then
        home_dir="$(cd -P -- "${account_home}" 2>/dev/null && pwd -P)" || home_dir=""
    fi
fi
if [ -z "${home_dir}" ]; then
    echo "[cleanup] 无法解析用户家目录，拒绝删除: \"${target_dir}\"" >&2
    exit 1
fi
if [ "${target_dir}" = "${home_dir}" ]; then
    echo "[cleanup] 拒绝危险删除目标: \"${target_dir}\"（用户家目录）" >&2
    exit 1
fi
echo "[cleanup] 将递归删除安装目录: \"${target_dir}\""
rm -rf -- "${target_dir}"
