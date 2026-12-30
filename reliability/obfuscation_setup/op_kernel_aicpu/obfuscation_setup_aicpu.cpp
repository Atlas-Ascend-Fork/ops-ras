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
 * \file obfuscation_setup_aicpu.cpp
 * \brief ObfuscationSetup AI CPU kernel.
 *
 * 与 PMCC 模型混淆引擎 CA 建立 unix socket 连接，下发 setup 配置并读回 TA 状态；
 * cmd 为 16 时仅关闭给定 socket 连接符。迁移自 canndev
 * ops/built-in/aicpu/impl/kernels/normalized/pt-kernels/obfuscation_setup.cc。
 */

#include "obfuscation_setup_aicpu.h"

#include <cmath>
#include <cstdint>
#include <cstring>
#include <memory>
#include <new>
#include <unistd.h>

#include "log.h"
#include "securec.h"
#include "status.h"

#include "../../../common/inc/aicpu/obfuscation_socket_util.h"
#include "../../../common/inc/aicpu/ras_aicpu_register.h"

namespace {
const char *const kObfuscationSetup = "ObfuscationSetup";

// 消息体头部：4 字节命令类型 + 4 字节配置体长度
const uint32_t kMsgHeadSize = 8;
const uint32_t kUint32Size = 4;
const uint32_t kCmdCloseFd = 16;
const uint32_t kSetupType = 1;

// ErrorCode，仅用于日志
const int32_t kObfErrSocketRecv = 1000;
const int32_t kObfErrSocketSend = 1001;
const int32_t kObfErrInvalidParam = 1010;
const int32_t kObfErrInvalidParamCloseFd = 1011;
const int32_t kObfErrMallocFail = 1020;
const int32_t kObfErrSocketConnect = 1030;
const int32_t kObfErrCloseFd = 1040;
const int32_t kSocketError = -1;

// 算子输入输出槽位
const uint32_t kFdToCloseInputIndex = 0;
const uint32_t kDataTypeInputIndex = 1;
const uint32_t kHiddenSizeInputIndex = 2;
const uint32_t kTpRankInputIndex = 3;
const uint32_t kModelObfSeedIdInputIndex = 4;
const uint32_t kDataObfSeedIdInputIndex = 5;
const uint32_t kFdOutputIndex = 0;

struct ObfMsgBody {
    uint32_t size;
    std::unique_ptr<uint8_t[]> data;
};

enum class ObfDataType : uint32_t {
    DATA_TYPE_FP32 = 0,
    DATA_TYPE_FP16 = 1,
    DATA_TYPE_INT8 = 2,
    DATA_TYPE_BF16 = 27
};

enum class ObfPrecision : uint32_t {
    HIGH = 1,
    LOW
};

// 该结构按内存布局原样序列化后发送给混淆引擎 CA/TA，字段顺序与类型不可改动。
struct ObfConfig {
    int32_t threadNum;
    ObfDataType dataType;
    int32_t dim;
    int32_t modelObfSeedId;
    int32_t dataObfSeedId;
    ObfPrecision precision;
    int32_t tpRank;
};
} // namespace

namespace aicpu {

uint32_t GetTpRank(CpuKernelContext &ctx, int32_t &tpRank)
{
    Tensor *tpRankTensor = ctx.Input(kTpRankInputIndex);
    if (tpRankTensor == nullptr || tpRankTensor->GetData() == nullptr) {
        KERNEL_LOG_ERROR("[ObfuscationSetupCpuKernel] Param input validate fail. ObfStatus code is %d", kObfErrInvalidParam);
        return KERNEL_STATUS_PARAM_INVALID;
    }
    auto *tpRankData = reinterpret_cast<int32_t *>(tpRankTensor->GetData());
    tpRank = tpRankData[0];
    KERNEL_LOG_INFO("[ObfuscationSetupCpuKernel] The tpRank %d.", tpRank);
    return KERNEL_STATUS_OK;
}

std::unique_ptr<ObfMsgBody> SerializeSetupMsg(ObfConfig config)
{
    std::unique_ptr<ObfMsgBody> msgBody(new (std::nothrow) ObfMsgBody());
    if (msgBody == nullptr) {
        return nullptr;
    }
    msgBody->size = kMsgHeadSize + static_cast<uint32_t>(sizeof(ObfConfig));
    std::unique_ptr<uint8_t[]> data(new (std::nothrow) uint8_t[msgBody->size]);
    if (data == nullptr) {
        return nullptr;
    }
    uint8_t *ptr = data.get();
    uint32_t idx = 0;
    if (memcpy_s(ptr + idx, kUint32Size, &kSetupType, kUint32Size) != 0) {
        KERNEL_LOG_ERROR("[ObfuscationSetupCpuKernel] Serialize setup type fail.");
        return nullptr;
    }
    idx += kUint32Size;
    size_t configSize = sizeof(ObfConfig);
    if (memcpy_s(ptr + idx, kUint32Size, &configSize, kUint32Size) != 0) {
        KERNEL_LOG_ERROR("[ObfuscationSetupCpuKernel] Serialize config size fail.");
        return nullptr;
    }
    if (memcpy_s(ptr + kMsgHeadSize, configSize, &config, configSize) != 0) {
        KERNEL_LOG_ERROR("[ObfuscationSetupCpuKernel] Serialize config fail.");
        return nullptr;
    }
    msgBody->data = std::move(data);
    return msgBody;
}

uint32_t CreateConn(int32_t &fd)
{
    if (Socket::InitClient(fd) == 0) {
        KERNEL_LOG_INFO("[ObfuscationSetupCpuKernel] InitClient success. ");
        return KERNEL_STATUS_OK;
    }

    KERNEL_LOG_ERROR("[ObfuscationSetupCpuKernel] InitClient fail. ObfStatus code is %d", kObfErrSocketConnect);
    return KERNEL_STATUS_INNER_ERROR;
}

// 从输入张量与属性组装 ObfConfig；校验顺序、日志与错误码与拆分前保持一致。
uint32_t BuildObfConfig(CpuKernelContext &ctx, int32_t cmd, int32_t tpRank, ObfConfig &obfConfig)
{
    Tensor *dataType = ctx.Input(kDataTypeInputIndex);
    Tensor *hiddenSize = ctx.Input(kHiddenSizeInputIndex);
    Tensor *modelObfSeedId = ctx.Input(kModelObfSeedIdInputIndex);
    Tensor *dataObfSeedId = ctx.Input(kDataObfSeedIdInputIndex);
    if (dataType == nullptr || hiddenSize == nullptr || modelObfSeedId == nullptr || dataObfSeedId == nullptr) {
        KERNEL_LOG_ERROR("[ObfuscationSetupCpuKernel] Param input validate fail. ObfStatus code is %d", kObfErrInvalidParam);
        return KERNEL_STATUS_PARAM_INVALID;
    }
    auto *dataTypeData = reinterpret_cast<int32_t *>(dataType->GetData());
    auto *hiddenSizeData = reinterpret_cast<int32_t *>(hiddenSize->GetData());
    auto *modelObfSeedIdData = reinterpret_cast<int32_t *>(modelObfSeedId->GetData());
    auto *dataObfSeedIdData = reinterpret_cast<int32_t *>(dataObfSeedId->GetData());
    if (dataTypeData == nullptr || hiddenSizeData == nullptr ||
        modelObfSeedIdData == nullptr || dataObfSeedIdData == nullptr) {
        KERNEL_LOG_ERROR("[ObfuscationSetupCpuKernel] Param input data is null. ObfStatus code is %d", kObfErrInvalidParam);
        return KERNEL_STATUS_PARAM_INVALID;
    }
    KERNEL_LOG_INFO("[ObfuscationSetupCpuKernel] The datatype %d hiddenSize_ %d modelObfSeedId_ %d dataObfSeedId_ %d tpRank %d",
            dataTypeData[0], hiddenSizeData[0], modelObfSeedIdData[0], dataObfSeedIdData[0], tpRank);

    AttrValue *threadNum = ctx.GetAttr("thread_num");
    AttrValue *obfCoefficient = ctx.GetAttr("obf_coefficient");
    if (obfCoefficient == nullptr || threadNum == nullptr) {
        KERNEL_LOG_ERROR("[ObfuscationCalculateKernel] ThreadNum or ObfCoefficient validate fail. ObfStatus code is %d", kObfErrInvalidParam);
        return KERNEL_STATUS_PARAM_INVALID;
    }
    int32_t threadNumVal = threadNum->GetInt();
    float obfCoefficientVal = obfCoefficient->GetFloat();
    KERNEL_LOG_INFO("[ObfuscationSetupCpuKernel] ThreadNum %d and obfCoefficient: %f ", threadNumVal, obfCoefficientVal);

    obfConfig.dataObfSeedId = dataObfSeedIdData[0];
    obfConfig.dataType = static_cast<ObfDataType>(dataTypeData[0]);
    obfConfig.modelObfSeedId = modelObfSeedIdData[0];
    obfConfig.dim = std::ceil(hiddenSizeData[0] * obfCoefficientVal);
    obfConfig.precision = static_cast<ObfPrecision>(cmd);
    obfConfig.threadNum = threadNumVal;
    obfConfig.tpRank = tpRank;
    return KERNEL_STATUS_OK;
}

uint32_t SetUpSendData(CpuKernelContext &ctx, int32_t fd, int32_t cmd, int32_t tpRank)
{
    ObfConfig obfConfig = {};
    uint32_t res = BuildObfConfig(ctx, cmd, tpRank, obfConfig);
    if (res != KERNEL_STATUS_OK) {
        return res;
    }

    auto obfMsgBody = SerializeSetupMsg(obfConfig);
    if (obfMsgBody == nullptr) {
        KERNEL_LOG_ERROR("[ObfuscationSetupCpuKernel] Malloc fail when serializing setup msg. ObfStatus code is %d", kObfErrMallocFail);
        return KERNEL_STATUS_INNER_ERROR;
    }
    uint32_t size = htonl(obfMsgBody->size);
    if (Socket::SendData(fd, reinterpret_cast<unsigned char *>(&size), sizeof(uint32_t)) != 0) {
        KERNEL_LOG_ERROR("[ObfuscationSetupCpuKernel] Send Server len fail. ObfStatus code is %d", kObfErrSocketSend);
        return KERNEL_STATUS_INNER_ERROR;
    }
    if (Socket::SendData(fd, obfMsgBody->data.get(), obfMsgBody->size) != 0) {
        KERNEL_LOG_ERROR("[ObfuscationSetupCpuKernel] Send Server data fail. ObfStatus code is %d", kObfErrSocketSend);
        return KERNEL_STATUS_INNER_ERROR;
    }
    return KERNEL_STATUS_OK;
}

uint32_t SetUpRecvData(int32_t fd)
{
    uint32_t len = 0;
    if (Socket::RecvData(fd, reinterpret_cast<unsigned char *>(&len), sizeof(uint32_t)) != 0) {
        KERNEL_LOG_ERROR("[ObfuscationSetupKernel] Recv from server len fail. ObfStatus code is %d", kObfErrSocketRecv);
        return KERNEL_STATUS_INNER_ERROR;
    }
    len = ntohl(len);
    KERNEL_LOG_INFO("[ObfuscationSetupCpuKernel] Recv len  %u\n", len);
    if (len < static_cast<uint32_t>(sizeof(int32_t))) {
        KERNEL_LOG_ERROR("[ObfuscationSetupKernel] Recv len %u is smaller than caStatus size. ObfStatus code is %d",
                         len, kObfErrSocketRecv);
        return KERNEL_STATUS_INNER_ERROR;
    }
    std::unique_ptr<uint8_t[]> receive(new (std::nothrow) uint8_t[sizeof(uint8_t) * len]);
    if (receive == nullptr) {
        KERNEL_LOG_ERROR("[ObfuscationSetupCpuKernel] Malloc fail. ObfStatus code is %d", kObfErrMallocFail);
        return KERNEL_STATUS_INNER_ERROR;
    }
    if (Socket::RecvData(fd, receive.get(), len) != 0) {
        KERNEL_LOG_ERROR("[ObfuscationSetupKernel] Recv from server data fail. ObfStatus code is %d", kObfErrSocketRecv);
        return KERNEL_STATUS_INNER_ERROR;
    }
    int32_t *caReceive = reinterpret_cast<int32_t *>(receive.get());
    int32_t caStatus = caReceive[0];
    if (caStatus != 0) {
        KERNEL_LOG_ERROR("[ObfuscationSetupKernel] ObfStatus code is %d", caStatus);
        return KERNEL_STATUS_INNER_ERROR;
    }
    return KERNEL_STATUS_OK;
}

uint32_t ObfuscationSetupCpuKernel::Compute(CpuKernelContext &ctx)
{
    KERNEL_LOG_INFO("[ObfuscationSetupCpuKernel] Start");
    Tensor *closefd = ctx.Input(kFdToCloseInputIndex);
    Tensor *fd = ctx.Output(kFdOutputIndex);
    AttrValue *cmd = ctx.GetAttr("cmd");

    if (closefd == nullptr || fd == nullptr || cmd == nullptr) {
        KERNEL_LOG_ERROR("[ObfuscationSetupCpuKernel] Param input validate fail. ObfStatus code is %d", kObfErrInvalidParam);
        return KERNEL_STATUS_PARAM_INVALID;
    }
    int32_t cmdVal = cmd->GetInt();

    auto *closefdData = reinterpret_cast<int32_t *>(closefd->GetData());
    int32_t *fdOutput = reinterpret_cast<int32_t *>(fd->GetData());
    if (closefdData == nullptr || fdOutput == nullptr) {
        KERNEL_LOG_ERROR("[ObfuscationSetupCpuKernel] Param tensor data is null. ObfStatus code is %d", kObfErrInvalidParam);
        return KERNEL_STATUS_PARAM_INVALID;
    }

    int32_t fdToClose = closefdData[0];
    KERNEL_LOG_INFO("[ObfuscationSetupCpuKernel]closefd_ %d cmd_ %d", fdToClose, cmdVal);
    if (cmdVal == static_cast<int32_t>(kCmdCloseFd)) {
        if (fdToClose < 0) {
            KERNEL_LOG_ERROR("[ObfuscationSetupCpuKernel] Invalid file descriptor (%d). ObfStatus code is %d",
                             fdToClose, kObfErrInvalidParamCloseFd);
            return KERNEL_STATUS_PARAM_INVALID;
        }
        if (close(fdToClose) == kSocketError) {
            KERNEL_LOG_ERROR("[ObfuscationSetupCpuKernel] Close file descriptor (%d) fail. ObfStatus code is %d",
                             fdToClose, kObfErrCloseFd);
            return KERNEL_STATUS_INNER_ERROR;
        }
        return KERNEL_STATUS_OK;
    }
    int32_t fdVal = 0;
    int32_t tpRank = 0;
    if (GetTpRank(ctx, tpRank) != KERNEL_STATUS_OK) {
        return KERNEL_STATUS_INNER_ERROR;
    }

    if (CreateConn(fdVal) != KERNEL_STATUS_OK) {
        return KERNEL_STATUS_INNER_ERROR;
    }

    fdOutput[0] = fdVal;

    if (SetUpSendData(ctx, fdVal, cmdVal, tpRank) != KERNEL_STATUS_OK) {
        return KERNEL_STATUS_INNER_ERROR;
    }

    if (SetUpRecvData(fdVal) != KERNEL_STATUS_OK) {
        return KERNEL_STATUS_INNER_ERROR;
    }
    KERNEL_LOG_INFO("[ObfuscationSetupCpuKernel] End");
    return KERNEL_STATUS_OK;
}

OPS_RAS_REGISTER_CPU_KERNELV2(kObfuscationSetup, ObfuscationSetupCpuKernel);
} // namespace aicpu
