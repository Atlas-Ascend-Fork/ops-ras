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
 * \file obfuscation_calculate_aicpu.cpp
 * \brief ObfuscationCalculate AI CPU kernel.
 *
 * 将张量 x 通过 NPU 卡内 localhost unix socket 发送给 PMCC 模型混淆引擎，由引擎完成混淆后读回并写入 y。
 * 迁移自 canndev ops/built-in/aicpu/impl/kernels/normalized/pt-kernels/obfuscation_calculate.cc，
 * 共享 socket 工具复用 common/inc/aicpu/obfuscation_socket_util.h（header-only）。
 */

#include "obfuscation_calculate_aicpu.h"

#include <arpa/inet.h>

#include <algorithm>
#include <cmath>
#include <cstdint>
#include <cstring>
#include <memory>
#include <new>

#include "log.h"
#include "securec.h"
#include "status.h"

#include "../../../common/inc/aicpu/obfuscation_socket_util.h"
#include "../../../common/inc/aicpu/ras_aicpu_register.h"

namespace {
const char *const kObfuscationCalculate = "ObfuscationCalculate";

const uint32_t kUint32Size = 4;
// 报文头：4 字节 CALCULATE_TYPE + 4 字节 msgTotalSize
const uint32_t kHeadSize = 8;
// 消息头：4 字节 cmd + 4 字节 column + 4 字节 inputDataBytes
const uint32_t kMsgHeadSize = 12;
const uint32_t kCalculateType = 2;
// 单次调用允许收发的数据总量上限：报文长度字段为 uint32，需为报文头与消息头预留空间。
const uint32_t kMaxTotalDataSize = UINT32_MAX - kHeadSize - kMsgHeadSize;

// ErrorCode，仅用于日志
const int32_t kObfErrSocketRecv = 1000;
const int32_t kObfErrSocketSend = 1001;
const int32_t kObfErrInvalidParam = 1010;
const int32_t kObfErrMallocFail = 1020;
const int32_t kObfErrEncodeFail = 1050;
const int32_t kObfErrDecodeFail = 1051;

const uint32_t kMaxChunkSize = 40U * 1024U * 1024U;
const float kMaxObfCoefficient = 1.0F;
const float kMinObfCoefficient = 0.0F;
const float kFloatEqualEpsilon = 1e-5F;

// 算子输入输出槽位
const uint32_t kFdInputIndex = 0;
const uint32_t kXInputIndex = 1;
const uint32_t kParamInputIndex = 2;
const uint32_t kYOutputIndex = 0;

struct ObfMsgBody {
    uint32_t size;
    std::unique_ptr<uint8_t[]> data;
};

struct ObfMsgParam {
    int32_t servFd;
    int32_t cmd;
    float obfCoefficient;
    uint32_t columnLen;
    uint32_t obfColumnLen;
    uint32_t dTypeSize;
};
} // namespace

namespace aicpu {
namespace {

bool FloatEqual(float a, float b, float epsilon = kFloatEqualEpsilon)
{
    return std::fabs(a - b) < epsilon;
}

uint32_t GetCmd(CpuKernelContext &ctx, int32_t &cmd)
{
    AttrValue *cmdAttr = ctx.GetAttr("cmd");
    if (cmdAttr == nullptr) {
        KERNEL_LOG_ERROR("[ObfuscationCalculateKernel] Cmd input validate fail. ObfStatus code is %d", kObfErrInvalidParam);
        return KERNEL_STATUS_PARAM_INVALID;
    }
    cmd = cmdAttr->GetInt();
    return KERNEL_STATUS_OK;
}

uint32_t GetParam(CpuKernelContext &ctx, int32_t &columnLen)
{
    Tensor *paramTensor = ctx.Input(kParamInputIndex);
    if (paramTensor == nullptr || paramTensor->GetData() == nullptr ||
        static_cast<uint64_t>(paramTensor->GetDataSize()) < sizeof(int32_t)) {
        KERNEL_LOG_ERROR("[ObfuscationCalculateKernel] Param input validate fail. ObfStatus code is %d", kObfErrInvalidParam);
        return KERNEL_STATUS_PARAM_INVALID;
    }
    auto *param = reinterpret_cast<int32_t *>(paramTensor->GetData());
    columnLen = param[0];
    if (columnLen < 0) {
        KERNEL_LOG_ERROR("[ObfuscationCalculateKernel] Param [%d] is out of range, Obfuscation code is %d",
                         columnLen, kObfErrInvalidParam);
        return KERNEL_STATUS_PARAM_INVALID;
    }
    return KERNEL_STATUS_OK;
}

uint32_t GetObfCoefficient(CpuKernelContext &ctx, float &obfCoefficient)
{
    AttrValue *obfCoefficientAttr = ctx.GetAttr("obf_coefficient");
    if (obfCoefficientAttr == nullptr) {
        KERNEL_LOG_ERROR("[ObfuscationCalculateKernel] ObfCoefficient attr validate fail. ObfStatus code is %d",
                         kObfErrInvalidParam);
        return KERNEL_STATUS_PARAM_INVALID;
    }
    obfCoefficient = obfCoefficientAttr->GetFloat();
    obfCoefficient = FloatEqual(obfCoefficient, kMaxObfCoefficient) ? kMaxObfCoefficient : obfCoefficient;
    obfCoefficient = FloatEqual(obfCoefficient, kMinObfCoefficient) ? kMinObfCoefficient : obfCoefficient;
    if (std::isnan(obfCoefficient) || obfCoefficient <= kMinObfCoefficient || obfCoefficient > kMaxObfCoefficient) {
        KERNEL_LOG_ERROR("[ObfuscationCalculateKernel] ObfCoefficient [%f] is out of range, Obfuscation code is %d",
                         obfCoefficient, kObfErrInvalidParam);
        return KERNEL_STATUS_PARAM_INVALID;
    }
    return KERNEL_STATUS_OK;
}

uint32_t GetDataTypeSize(DataType dType, uint32_t &dTypeSize)
{
    const uint32_t kFloatSize = 4;
    const uint32_t kFloat16Size = 2;
    const uint32_t kInt8Size = 1;
    switch (dType) {
        case DT_FLOAT:
            dTypeSize = kFloatSize;
            break;
        case DT_FLOAT16:
        case DT_BFLOAT16:
            dTypeSize = kFloat16Size;
            break;
        case DT_INT8:
            dTypeSize = kInt8Size;
            break;
        default:
            KERNEL_LOG_ERROR("[ObfuscationCalculateKernel] DataType validate fail, Obfuscation code is %d",
                             kObfErrInvalidParam);
            return KERNEL_STATUS_PARAM_INVALID;
    }
    return KERNEL_STATUS_OK;
}

uint32_t CheckTensorAndAttr(CpuKernelContext &ctx, Tensor *&x, Tensor *&y, ObfMsgParam &sendParam)
{
    Tensor *fd = ctx.Input(kFdInputIndex);
    x = ctx.Input(kXInputIndex);
    y = ctx.Output(kYOutputIndex);
    if (fd == nullptr || x == nullptr || y == nullptr) {
        KERNEL_LOG_ERROR("[ObfuscationCalculateKernel] Param validate fail. ObfStatus code is %d", kObfErrInvalidParam);
        return KERNEL_STATUS_PARAM_INVALID;
    }
    if (fd->GetData() == nullptr || static_cast<uint64_t>(fd->GetDataSize()) < sizeof(int32_t)) {
        KERNEL_LOG_ERROR("[ObfuscationCalculateKernel] Fd input validate fail. ObfStatus code is %d", kObfErrInvalidParam);
        return KERNEL_STATUS_PARAM_INVALID;
    }
    auto *fdData = reinterpret_cast<int32_t *>(fd->GetData());
    KERNEL_LOG_INFO("[ObfuscationCalculateKernel] servFd is [%d]", fdData[0]);
    int32_t cmd = 0;
    int32_t columnLen = 0;
    float obfCoefficient = 0.0F;
    uint32_t dTypeSize = 0;
    if (GetCmd(ctx, cmd) != KERNEL_STATUS_OK ||
        GetParam(ctx, columnLen) != KERNEL_STATUS_OK ||
        GetObfCoefficient(ctx, obfCoefficient) != KERNEL_STATUS_OK ||
        GetDataTypeSize(x->GetDataType(), dTypeSize) != KERNEL_STATUS_OK) {
        KERNEL_LOG_ERROR("[ObfuscationCalculateKernel] Param validate fail, Obfuscation code is %d", kObfErrInvalidParam);
        return KERNEL_STATUS_PARAM_INVALID;
    }
    sendParam.servFd = fdData[0];
    sendParam.cmd = cmd;
    sendParam.columnLen = static_cast<uint32_t>(columnLen);
    sendParam.obfCoefficient = obfCoefficient;
    sendParam.obfColumnLen = static_cast<uint32_t>(std::ceil(columnLen * obfCoefficient));
    sendParam.dTypeSize = dTypeSize;
    return KERNEL_STATUS_OK;
}

// 写入报文头与消息头：CALCULATE_TYPE / msgTotalSize / cmd / columnLen / inputDataBytes。
uint32_t SerializeMsgHead(uint8_t *ptr, int32_t cmd, int32_t columnLen, uint32_t inputDataBytes)
{
    // set head
    uint32_t idx = 0;
    if (memcpy_s(ptr, kUint32Size, &kCalculateType, kUint32Size) != 0) {
        KERNEL_LOG_ERROR("[ObfuscationCalculateKernel] Serialize calculate type fail.");
        return KERNEL_STATUS_INNER_ERROR;
    }
    idx += kUint32Size;
    uint32_t msgTotalSize = kMsgHeadSize + inputDataBytes;
    if (memcpy_s(ptr + idx, kUint32Size, &msgTotalSize, kUint32Size) != 0) {
        KERNEL_LOG_ERROR("[ObfuscationCalculateKernel] Serialize msg total size fail.");
        return KERNEL_STATUS_INNER_ERROR;
    }
    idx += kUint32Size;

    // set msg
    if (memcpy_s(ptr + idx, kUint32Size, &cmd, kUint32Size) != 0) {
        KERNEL_LOG_ERROR("[ObfuscationCalculateKernel] Serialize cmd fail.");
        return KERNEL_STATUS_INNER_ERROR;
    }
    idx += kUint32Size;
    if (memcpy_s(ptr + idx, kUint32Size, &columnLen, kUint32Size) != 0) {
        KERNEL_LOG_ERROR("[ObfuscationCalculateKernel] Serialize column len fail.");
        return KERNEL_STATUS_INNER_ERROR;
    }
    idx += kUint32Size;
    if (memcpy_s(ptr + idx, kUint32Size, &inputDataBytes, kUint32Size) != 0) {
        KERNEL_LOG_ERROR("[ObfuscationCalculateKernel] Serialize input data bytes fail.");
        return KERNEL_STATUS_INNER_ERROR;
    }
    return KERNEL_STATUS_OK;
}

std::unique_ptr<ObfMsgBody> SendInputSerialize(const uint8_t *input, uint32_t size, int32_t cmd, int32_t columnLen)
{
    KERNEL_LOG_INFO("[ObfuscationCalculateKernel] SendInputSerialize param is size [%u] cmd [%d] columnLen [%d]",
                    size, cmd, columnLen);

    if (size > UINT32_MAX - kHeadSize - kMsgHeadSize) {
        KERNEL_LOG_ERROR("[ObfuscationCalculateKernel] Input size [%u] is too large. ObfStatus code is %d",
                         size, kObfErrInvalidParam);
        return nullptr;
    }
    std::unique_ptr<ObfMsgBody> msgBody(new (std::nothrow) ObfMsgBody());
    if (msgBody == nullptr) {
        return nullptr;
    }
    uint32_t inputDataBytes = size;
    msgBody->size = kHeadSize + kMsgHeadSize + inputDataBytes;
    std::unique_ptr<uint8_t[]> data(new (std::nothrow) uint8_t[msgBody->size]);
    if (data == nullptr) {
        return nullptr;
    }
    uint8_t *ptr = data.get();

    if (SerializeMsgHead(ptr, cmd, columnLen, inputDataBytes) != KERNEL_STATUS_OK) {
        return nullptr;
    }
    if (memcpy_s(ptr + kHeadSize + kMsgHeadSize, inputDataBytes, input, inputDataBytes) != 0) {
        KERNEL_LOG_ERROR("[ObfuscationCalculateKernel] Serialize input data fail.");
        return nullptr;
    }
    msgBody->data = std::move(data);
    return msgBody;
}

uint32_t CalRecvData(int32_t servFd, unsigned char *buf, uint32_t receivedSize, uint32_t dataSize,
                     uint32_t &caReceiveLen)
{
    uint32_t len = 0;
    if (Socket::RecvData(servFd, reinterpret_cast<unsigned char *>(&len), sizeof(uint32_t)) != 0) {
        KERNEL_LOG_ERROR("[ObfuscationCalculateKernel] Recv from len fail. ObfStatus code is %d", kObfErrSocketRecv);
        return KERNEL_STATUS_INNER_ERROR;
    }
    KERNEL_LOG_INFO("[ObfuscationCalculateKernel] Recv len = %u", len);
    len = ntohl(len);
    int32_t caStatus = 0;
    if (Socket::RecvData(servFd, reinterpret_cast<unsigned char *>(&caStatus), sizeof(int32_t)) != 0) {
        KERNEL_LOG_ERROR("[ObfuscationCalculateKernel] Recv caStatus from server fail. ObfStatus code is %d",
                         kObfErrSocketRecv);
        return KERNEL_STATUS_INNER_ERROR;
    }
    KERNEL_LOG_INFO("[ObfuscationCalculateKernel] Recv caStatus = %d", caStatus);
    if (caStatus != 0) {
        KERNEL_LOG_ERROR("[ObfuscationCalculateKernel] ObfStatus code is %d", caStatus);
        return KERNEL_STATUS_INNER_ERROR;
    }

    if (Socket::RecvData(servFd, reinterpret_cast<unsigned char *>(&caReceiveLen), sizeof(int32_t)) != 0) {
        KERNEL_LOG_ERROR("[ObfuscationCalculateKernel] Recv caReceiveLen from server fail. ObfStatus code is %d",
                         kObfErrSocketRecv);
        return KERNEL_STATUS_INNER_ERROR;
    }
    KERNEL_LOG_INFO("[ObfuscationCalculateKernel] Recv caReceiveLen = %u", caReceiveLen);

    if (receivedSize > dataSize || caReceiveLen > dataSize - receivedSize) {
        KERNEL_LOG_ERROR(
            "[ObfuscationCalculateKernel] Recv len is larger than size of input Tensor X. receivedSize: %u caReceiveLen: %u dataSize: %u",
            receivedSize, caReceiveLen, dataSize);
        return KERNEL_STATUS_INNER_ERROR;
    }

    if (Socket::RecvData(servFd, buf + receivedSize, caReceiveLen) != 0) {
        KERNEL_LOG_ERROR("[ObfuscationCalculateKernel] Recv data from server data fail. ObfStatus code is %d",
                         kObfErrSocketRecv);
        return KERNEL_STATUS_INNER_ERROR;
    }
    return KERNEL_STATUS_OK;
}

uint32_t ExtractObfData(std::unique_ptr<uint8_t[]> &obfInput, uint8_t *input, uint32_t totalDataSize,
                        uint32_t columnDataSize, uint32_t obfColumnDataSize)
{
    if (obfInput == nullptr || input == nullptr || columnDataSize == 0 || obfColumnDataSize == 0 ||
        obfColumnDataSize > columnDataSize || totalDataSize % columnDataSize != 0) {
        KERNEL_LOG_ERROR("[ObfuscationCalculateKernel] ExtractObfData param validate fail. ObfStatus code is %d",
                         kObfErrEncodeFail);
        return KERNEL_STATUS_PARAM_INVALID;
    }
    uint32_t obfColIdx = 0;
    uint32_t colIdx = 0;
    uint32_t processedDataSize = 0;
    while (processedDataSize < totalDataSize) {
        if (memcpy_s(obfInput.get() + obfColIdx, obfColumnDataSize, input + colIdx, obfColumnDataSize) != 0) {
            KERNEL_LOG_ERROR("[ObfuscationCalculateKernel] Extract obf data fail. ObfStatus code is %d", kObfErrEncodeFail);
            return KERNEL_STATUS_INNER_ERROR;
        }
        obfColIdx += obfColumnDataSize;
        colIdx += columnDataSize;
        processedDataSize += columnDataSize;
    }
    return KERNEL_STATUS_OK;
}

uint32_t RestoreObfData(uint8_t *&output, uint8_t *input, const ObfMsgBody &obfMsgBody, uint32_t columnDataSize,
                        uint32_t obfColumnDataSize, uint32_t outputDataSize)
{
    if (output == nullptr || input == nullptr || obfMsgBody.data == nullptr || columnDataSize == 0 ||
        obfColumnDataSize == 0 || obfColumnDataSize > columnDataSize) {
        KERNEL_LOG_ERROR("[ObfuscationCalculateKernel] RestoreObfData param validate fail. ObfStatus code is %d",
                         kObfErrDecodeFail);
        return KERNEL_STATUS_PARAM_INVALID;
    }
    uint32_t obfOutputDataSize = obfMsgBody.size;
    uint8_t *obfOutput = obfMsgBody.data.get();
    uint32_t obfColIdx = 0;
    uint32_t colIdx = 0;
    uint32_t processedDataSize = 0;
    while (processedDataSize < obfOutputDataSize) {
        if (colIdx > outputDataSize || columnDataSize > outputDataSize - colIdx ||
            obfColIdx > obfOutputDataSize || obfColumnDataSize > obfOutputDataSize - obfColIdx) {
            KERNEL_LOG_ERROR(
                "[ObfuscationCalculateKernel] RestoreObfData buffer exceed limit. colIdx: %u obfColIdx: %u ObfStatus code is %d",
                colIdx, obfColIdx, kObfErrDecodeFail);
            return KERNEL_STATUS_INNER_ERROR;
        }
        if (memcpy_s(output + colIdx, obfColumnDataSize, obfOutput + obfColIdx, obfColumnDataSize) != 0) {
            KERNEL_LOG_ERROR("[ObfuscationCalculateKernel] Restore obf data fail. ObfStatus code is %d", kObfErrDecodeFail);
            return KERNEL_STATUS_INNER_ERROR;
        }
        colIdx += obfColumnDataSize;
        obfColIdx += obfColumnDataSize;
        processedDataSize += obfColumnDataSize;

        if (memcpy_s(output + colIdx, columnDataSize - obfColumnDataSize, input + colIdx,
                     columnDataSize - obfColumnDataSize) != 0) {
            KERNEL_LOG_ERROR("[ObfuscationCalculateKernel] Restore raw data fail. ObfStatus code is %d", kObfErrDecodeFail);
            return KERNEL_STATUS_INNER_ERROR;
        }
        colIdx += columnDataSize - obfColumnDataSize;
    }
    return KERNEL_STATUS_OK;
}

// 计算单次可发送的最大数据量；列实际字节数非法或超过分片上限时返回参数错误。
uint32_t CalcMaxChunkDataSize(const ObfMsgParam &sendParam, uint32_t dataSize, uint32_t &maxDataSize)
{
    if (sendParam.dTypeSize == 0 || sendParam.obfColumnLen > UINT32_MAX / sendParam.dTypeSize) {
        KERNEL_LOG_ERROR("[ObfuscationCalculateKernel] Invalid data type size [%u] or obf column len [%u]. ObfStatus code is %d",
                         sendParam.dTypeSize, sendParam.obfColumnLen, kObfErrInvalidParam);
        return KERNEL_STATUS_PARAM_INVALID;
    }
    uint32_t columnRealSize = sendParam.obfColumnLen * sendParam.dTypeSize;
    if (columnRealSize == 0) {
        KERNEL_LOG_ERROR("[ObfuscationCalculateKernel] Invalid column real size [0]. ObfStatus code is %d",
                         kObfErrInvalidParam);
        return KERNEL_STATUS_PARAM_INVALID;
    }
    maxDataSize = kMaxChunkSize / columnRealSize * columnRealSize;
    if (maxDataSize == 0 && dataSize > 0) {
        KERNEL_LOG_ERROR("[ObfuscationCalculateKernel] Column real size [%u] exceeds max chunk size. ObfStatus code is %d",
                         columnRealSize, kObfErrInvalidParam);
        return KERNEL_STATUS_PARAM_INVALID;
    }
    return KERNEL_STATUS_OK;
}

// 序列化并发送一个分片；日志与错误码与拆分前保持一致。
uint32_t SendChunkData(int32_t servFd, const uint8_t *chunkData, uint32_t chunkSize, const ObfMsgParam &sendParam)
{
    auto tmpObfMsgBody = SendInputSerialize(chunkData, chunkSize, sendParam.cmd, sendParam.obfColumnLen);
    if (tmpObfMsgBody == nullptr) {
        KERNEL_LOG_ERROR("[ObfuscationCalculateKernel] Memory allocation failed. ObfStatus code is %d",
                         kObfErrMallocFail);
        return KERNEL_STATUS_INNER_ERROR;
    }

    KERNEL_LOG_INFO("[ObfuscationCalculateKernel] Send len %u", tmpObfMsgBody->size);
    uint32_t size = htonl(tmpObfMsgBody->size);
    if (Socket::SendData(servFd, reinterpret_cast<unsigned char *>(&size), sizeof(uint32_t)) != 0) {
        KERNEL_LOG_ERROR("[ObfuscationCalculateKernel] Send server len fail, ObfStatus code is %d", kObfErrSocketSend);
        return KERNEL_STATUS_INNER_ERROR;
    }

    if (Socket::SendData(servFd, tmpObfMsgBody->data.get(), tmpObfMsgBody->size) != 0) {
        KERNEL_LOG_ERROR("[ObfuscationCalculateKernel] Send server len fail, ObfStatus code is %d", kObfErrSocketSend);
        return KERNEL_STATUS_INNER_ERROR;
    }
    return KERNEL_STATUS_OK;
}

uint32_t CalSendRecvData(uint8_t *rawData, uint32_t dataSize, ObfMsgParam sendParam, ObfMsgBody &obfMsgBody)
{
    int32_t servFd = sendParam.servFd;
    uint32_t maxDataSize = 0;
    uint32_t res = CalcMaxChunkDataSize(sendParam, dataSize, maxDataSize);
    if (res != KERNEL_STATUS_OK) {
        return res;
    }
    // 申请内存前校验长度：dataSize 为 0 时无数据可收发，超过报文长度字段可表示的总量上限时同样非法；
    // aclnn 侧已通过 x->IsEmpty() 拒绝空 Tensor，kernel 侧再兜一层，避免按 0 长度或超限长度申请内存。
    if (dataSize == 0 || dataSize > kMaxTotalDataSize) {
        KERNEL_LOG_ERROR("[ObfuscationCalculateKernel] Input data size [%u] is out of range. ObfStatus code is %d",
                         dataSize, kObfErrInvalidParam);
        return KERNEL_STATUS_PARAM_INVALID;
    }
    uint32_t calculatedDataSize = 0;
    uint32_t receivedSize = 0;
    std::unique_ptr<uint8_t[]> receive(new (std::nothrow) uint8_t[dataSize]);
    if (receive == nullptr) {
        KERNEL_LOG_ERROR("[ObfuscationCalculateKernel] Memory allocation failed. ObfStatus code is %d", kObfErrMallocFail);
        return KERNEL_STATUS_INNER_ERROR;
    }

    while (calculatedDataSize < dataSize) {
        // send data
        uint32_t curDataSize = std::min((dataSize - calculatedDataSize), maxDataSize);
        res = SendChunkData(servFd, rawData + calculatedDataSize, curDataSize, sendParam);
        if (res != KERNEL_STATUS_OK) {
            return res;
        }
        calculatedDataSize += curDataSize;

        // receive data
        uint32_t caReceiveLen = 0;
        res = CalRecvData(servFd, receive.get(), receivedSize, dataSize, caReceiveLen);
        if (res != KERNEL_STATUS_OK) {
            return res;
        }
        receivedSize += caReceiveLen;
    }
    obfMsgBody.data = std::move(receive);
    obfMsgBody.size = receivedSize;

    return KERNEL_STATUS_OK;
}

// 校验 x / y 的数据区大小并取出数据指针；日志与错误码与拆分前保持一致。
uint32_t CheckTensorDataSize(Tensor *x, Tensor *y, uint32_t &xDataSize, uint8_t *&xData, uint8_t *&yData)
{
    uint64_t totalXDataSize = static_cast<uint64_t>(x->GetDataSize());
    if (totalXDataSize > static_cast<uint64_t>(UINT32_MAX)) {
        KERNEL_LOG_ERROR("[ObfuscationCalculateKernel] X data size [%llu] is out of range. ObfStatus code is %d",
                         static_cast<unsigned long long>(totalXDataSize), kObfErrInvalidParam);
        return KERNEL_STATUS_PARAM_INVALID;
    }
    xDataSize = static_cast<uint32_t>(totalXDataSize);
    xData = reinterpret_cast<uint8_t *>(x->GetData());
    yData = reinterpret_cast<uint8_t *>(y->GetData());
    if (xDataSize != 0 && (xData == nullptr || yData == nullptr)) {
        KERNEL_LOG_ERROR("[ObfuscationCalculateKernel] X or Y tensor data is null. ObfStatus code is %d",
                         kObfErrInvalidParam);
        return KERNEL_STATUS_PARAM_INVALID;
    }
    if (static_cast<uint64_t>(y->GetDataSize()) < static_cast<uint64_t>(xDataSize)) {
        KERNEL_LOG_ERROR("[ObfuscationCalculateKernel] Y data size [%llu] is smaller than X data size [%u]. ObfStatus code is %d",
                         static_cast<unsigned long long>(static_cast<uint64_t>(y->GetDataSize())), xDataSize,
                         kObfErrInvalidParam);
        return KERNEL_STATUS_PARAM_INVALID;
    }
    return KERNEL_STATUS_OK;
}

// obf_coefficient 为 1 时整块混淆：直接收发并把结果写入 y。
uint32_t RunFullObfuscation(uint8_t *xData, uint8_t *yData, uint32_t xDataSize, const ObfMsgParam &sendParam)
{
    ObfMsgBody obfMsgBody = {};
    uint32_t res = CalSendRecvData(xData, xDataSize, sendParam, obfMsgBody);
    if (res != KERNEL_STATUS_OK) {
        return res;
    }
    if (obfMsgBody.data == nullptr || obfMsgBody.size > xDataSize) {
        KERNEL_LOG_ERROR("[ObfuscationCalculateKernel] Received obf data is invalid. size: %u, xDataSize: %u, ObfStatus code is %d",
                         obfMsgBody.size, xDataSize, kObfErrSocketRecv);
        return KERNEL_STATUS_INNER_ERROR;
    }
    if (memcpy_s(yData, obfMsgBody.size, obfMsgBody.data.get(), obfMsgBody.size) != 0) {
        KERNEL_LOG_ERROR("[ObfuscationCalculateKernel] Copy obf data to Y fail. ObfStatus code is %d", kObfErrSocketRecv);
        return KERNEL_STATUS_INNER_ERROR;
    }
    return KERNEL_STATUS_OK;
}

// obf_coefficient 小于 1 时按列抽取混淆列，收发后再与未混淆列拼回 y。
uint32_t RunPartialObfuscation(uint8_t *xData, uint8_t *yData, uint32_t xDataSize, const ObfMsgParam &sendParam)
{
    uint32_t columnLen = sendParam.columnLen;
    uint32_t obfColumnLen = sendParam.obfColumnLen;
    uint32_t dTypeSize = sendParam.dTypeSize;
    if (columnLen == 0 || xDataSize % columnLen != 0 || (xDataSize / dTypeSize) % columnLen != 0 ||
        columnLen > UINT32_MAX / dTypeSize) {
        KERNEL_LOG_ERROR("[ObfuscationCalculateKernel] Invalid column [%u] for XDataSize [%u], ObfStatus code is %d",
                         columnLen, xDataSize, kObfErrInvalidParam);
        return KERNEL_STATUS_PARAM_INVALID;
    }
    uint32_t obfDataSize = xDataSize / columnLen * obfColumnLen;
    std::unique_ptr<uint8_t[]> obfInput(new (std::nothrow) uint8_t[obfDataSize]);
    if (obfInput == nullptr) {
        KERNEL_LOG_ERROR("[ObfuscationCalculateKernel] Memory allocation failed. ObfStatus code is %d",
                         kObfErrMallocFail);
        return KERNEL_STATUS_INNER_ERROR;
    }

    if (ExtractObfData(obfInput, xData, xDataSize, columnLen * dTypeSize, obfColumnLen * dTypeSize) !=
        KERNEL_STATUS_OK) {
        KERNEL_LOG_ERROR("[ObfuscationCalculateKernel] ExtractObfData fail, ObfStatus code is %d", kObfErrEncodeFail);
        return KERNEL_STATUS_INNER_ERROR;
    }

    ObfMsgBody obfMsgBody = {};
    uint32_t res = CalSendRecvData(obfInput.get(), obfDataSize, sendParam, obfMsgBody);
    if (res != KERNEL_STATUS_OK) {
        return res;
    }

    if (RestoreObfData(yData, xData, obfMsgBody, columnLen * dTypeSize, obfColumnLen * dTypeSize, xDataSize) !=
        KERNEL_STATUS_OK) {
        KERNEL_LOG_ERROR("[ObfuscationCalculateKernel] RestoreObfData fail, ObfStatus code is %d", kObfErrDecodeFail);
        return KERNEL_STATUS_INNER_ERROR;
    }
    return KERNEL_STATUS_OK;
}

} // namespace

uint32_t ObfuscationCalculateCpuKernel::Compute(CpuKernelContext &ctx)
{
    KERNEL_LOG_INFO("[ObfuscationCalculateKernel] Start.");
    Tensor *x = nullptr;
    Tensor *y = nullptr;
    ObfMsgParam sendParam = {};
    uint32_t res = CheckTensorAndAttr(ctx, x, y, sendParam);
    if (res != KERNEL_STATUS_OK) {
        return res;
    }

    uint32_t xDataSize = 0;
    uint8_t *xData = nullptr;
    uint8_t *yData = nullptr;
    res = CheckTensorDataSize(x, y, xDataSize, xData, yData);
    if (res != KERNEL_STATUS_OK) {
        return res;
    }

    if (FloatEqual(sendParam.obfCoefficient, kMaxObfCoefficient)) {
        return RunFullObfuscation(xData, yData, xDataSize, sendParam);
    }
    return RunPartialObfuscation(xData, yData, xDataSize, sendParam);
}

OPS_RAS_REGISTER_CPU_KERNELV2(kObfuscationCalculate, ObfuscationCalculateCpuKernel);
} // namespace aicpu
