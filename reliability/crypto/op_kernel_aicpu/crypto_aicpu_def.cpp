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
 * \file crypto_aicpu_def.cpp
 * \brief Crypto 算子 AI CPU 信息库定义
 */

#include <vector>

#include "register/op_def_registry.h"
#include "../../../common/inc/aicpu/aicpu_op_def.h"

namespace ops {
namespace {
const std::vector<ge::DataType> kTextDtype = {ge::DT_UINT8, ge::DT_INT8, ge::DT_INT16, ge::DT_INT32,
                                              ge::DT_INT64, ge::DT_FLOAT, ge::DT_FLOAT16, ge::DT_BF16,
                                              ge::DT_DOUBLE};
} // namespace

class Crypto : public OpDef {
public:
    explicit Crypto(const char* name) : OpDef(name)
    {
        this->Input("key").ParamType(REQUIRED).DataType({ge::DT_UINT8});
        this->Input("inputText").ParamType(REQUIRED).DataType(kTextDtype);
        this->Input("outputText").ParamType(REQUIRED).DataType(kTextDtype);
        this->Input("iv").ParamType(REQUIRED).DataType({ge::DT_UINT8});
        this->Input("opConfig").ParamType(REQUIRED).DataType({ge::DT_UINT32});
        this->Input("tag").ParamType(REQUIRED).DataType({ge::DT_UINT8});
        this->Input("aad").ParamType(REQUIRED).DataType({ge::DT_UINT8});
        this->Output("out").ParamType(REQUIRED).DataType({ge::DT_UINT32});

        ApplyRasAicpuDefaultCfg(*this);
    }
};

OP_ADD(Crypto);
} // namespace ops
