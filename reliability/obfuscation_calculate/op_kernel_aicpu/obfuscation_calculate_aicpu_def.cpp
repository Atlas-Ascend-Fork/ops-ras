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
 * \file obfuscation_calculate_aicpu_def.cpp
 * \brief ObfuscationCalculate AI CPU operator definition.
 */

#include <vector>

#include "register/op_def_registry.h"
#include "../../../common/inc/aicpu/aicpu_op_def.h"

namespace ops {
namespace {
// 与 canndev 算子信息库 input1.type / output0.type 保持一致：FLOAT32, FLOAT16, BF16, INT8
const std::vector<ge::DataType> kTensorDtype = {ge::DT_FLOAT, ge::DT_FLOAT16, ge::DT_BF16, ge::DT_INT8};
} // namespace

class ObfuscationCalculate : public OpDef {
public:
    explicit ObfuscationCalculate(const char* name) : OpDef(name)
    {
        this->Input("fd").ParamType(REQUIRED).DataType({ge::DT_INT32});
        this->Input("x").ParamType(REQUIRED).DataType(kTensorDtype);
        this->Input("param").ParamType(REQUIRED).DataType({ge::DT_INT32});
        this->Output("y").ParamType(REQUIRED).DataType(kTensorDtype);

        ApplyRasAicpuDefaultCfg(*this);
    }
};

OP_ADD(ObfuscationCalculate);
} // namespace ops
