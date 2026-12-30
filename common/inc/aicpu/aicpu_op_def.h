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
 * \file aicpu_op_def.h
 * \brief AICPU 算子 opdef 公共默认配置
 */

#ifndef OPS_RAS_COMMON_AICPU_OP_DEF_H
#define OPS_RAS_COMMON_AICPU_OP_DEF_H

#include <string>

namespace ops {
const std::string RAS_AICPU_KERNEL_SO = "libras_aicpu_kernels.so";
const std::string AICPU_OP_KERNEL_LIB = "CUSTAICPUKernel";
const std::string OP_INFO_WORKSPACESIZE = "opInfo.workspaceSize";
const std::string DEFAULT_WORKSPACE_SIZE = "100";
const std::string OP_INFO_FORMAT_AGNOSTIC = "opInfo.formatAgnostic";
// 格式敏感（默认）。GE 按算子声明的输入输出格式处理。
const std::string FALSE_FORMAT_AGNOSTIC = "False";
// 格式不敏感。GE 可根据相邻算子的布局选择本算子的输入输出格式。
const std::string TRUE_FORMAT_AGNOSTIC = "True";
const std::string OP_INFO_OPS_FLAG = "opInfo.opsFlag";
const std::string CLOSE_OPS_FLAG = "OPS_FLAG_CLOSE";
const std::string OPEN_OPS_FLAG = "OPS_FLAG_OPEN";
const std::string OP_INFO_SUB_TYPE_OF_INFERSHAPE = "opInfo.subTypeOfInferShape";
const std::string DEFAULT_SUB_TYPE_OF_INFERSHAPE_1 = "1";
const std::string DEFAULT_SUB_TYPE_OF_INFERSHAPE_2 = "2";
const std::string DEFAULT_SUB_TYPE_OF_INFERSHAPE_3 = "3";
const std::string DEFAULT_SUB_TYPE_OF_INFERSHAPE_4 = "4";

/*
 * AICPU 算子 opdef 公共默认配置。
 * 注意：opsFlag 默认 CLOSE，需要 OPEN 的算子必须在 *_aicpu_def.cpp 中显式覆盖；
 * 取值必须回 canndev 源算子信息库逐算子核对，不能照抄参考算子。
 */
template <typename TOpDef>
inline void ApplyRasAicpuDefaultCfg(TOpDef& opDef)
{
    opDef.AICPU().OpKernelLib(AICPU_OP_KERNEL_LIB.c_str());
    opDef.AICPU().KernelSo(RAS_AICPU_KERNEL_SO.c_str());
    opDef.AICPU().UserDefined(true);
    opDef.AICPU().ExtendCfgInfo(OP_INFO_WORKSPACESIZE.c_str(), DEFAULT_WORKSPACE_SIZE.c_str());
    opDef.AICPU().ExtendCfgInfo(OP_INFO_FORMAT_AGNOSTIC.c_str(), FALSE_FORMAT_AGNOSTIC.c_str());
    opDef.AICPU().ExtendCfgInfo(OP_INFO_OPS_FLAG.c_str(), CLOSE_OPS_FLAG.c_str());
    opDef.AICPU().ExtendCfgInfo(OP_INFO_SUB_TYPE_OF_INFERSHAPE.c_str(), DEFAULT_SUB_TYPE_OF_INFERSHAPE_1.c_str());
}
} // namespace ops

#endif // OPS_RAS_COMMON_AICPU_OP_DEF_H
