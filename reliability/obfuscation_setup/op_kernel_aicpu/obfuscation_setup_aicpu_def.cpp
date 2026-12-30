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
 * \file obfuscation_setup_aicpu_def.cpp
 * \brief ObfuscationSetup AI CPU operator definition.
 */

#include "register/op_def_registry.h"
#include "../../../common/inc/aicpu/aicpu_op_def.h"

namespace ops {
class ObfuscationSetup : public OpDef {
public:
    explicit ObfuscationSetup(const char* name) : OpDef(name)
    {
        this->Input("fd_to_close").ParamType(REQUIRED).DataType({ge::DT_INT32});
        this->Input("data_type").ParamType(REQUIRED).DataType({ge::DT_INT32});
        this->Input("hidden_size").ParamType(REQUIRED).DataType({ge::DT_INT32});
        this->Input("tp_rank").ParamType(REQUIRED).DataType({ge::DT_INT32});
        this->Input("model_obf_seed_id").ParamType(REQUIRED).DataType({ge::DT_INT32});
        this->Input("data_obf_seed_id").ParamType(REQUIRED).DataType({ge::DT_INT32});
        this->Output("fd").ParamType(REQUIRED).DataType({ge::DT_INT32});

        ApplyRasAicpuDefaultCfg(*this);
    }
};

OP_ADD(ObfuscationSetup);
} // namespace ops
