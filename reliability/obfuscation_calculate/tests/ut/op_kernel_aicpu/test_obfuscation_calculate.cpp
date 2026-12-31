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
 * \file test_obfuscation_calculate.cpp
 * \brief ObfuscationCalculate AI CPU kernel UT.
 *
 * 说明：本算子核心路径需要与 PMCC 模型混淆引擎对端服务完成 unix socket 收发，UT 通过
 * aicpu::SetSocketOpsForTest 注入 socket 系统调用桩，覆盖收发成功、短读/分片发送、发送失败、
 * 接收各阶段失败与 EAGAIN/EINTR 重试分支；不注入桩时走默认真实系统调用（非法 fd 发送失败分支）。
 */

#include <algorithm>
#include <arpa/inet.h>
#include <cerrno>
#include <cstdint>
#include <cstring>
#include <limits>
#include <memory>
#include <string>
#include <sys/socket.h>
#include <vector>

#include "gtest/gtest.h"

#include "aicpu/obfuscation_socket_util.h"
#include "cpu_kernel_utils.h"
#include "node_def_builder.h"
#include "securec.h"
#include "utils/aicpu_test_utils.h"

using namespace std;
using namespace aicpu;

namespace {
constexpr int32_t kCmdCalculate = 1;
constexpr int32_t kInvalidFd = -1;
constexpr int32_t kOverflowColumnLen = 1073741824; // 1 << 30，与 float(4 字节) 相乘会溢出 uint32
constexpr uint32_t kFdInputIndex = 0;
constexpr uint32_t kXInputIndex = 1;
constexpr uint32_t kParamInputIndex = 2;
constexpr uint32_t kAllInputNum = 3;
constexpr uint32_t kBufferBytes = 64;

struct CalculateTestData {
    int32_t fd[1] = {kInvalidFd};
    uint8_t x[kBufferBytes] = {};
    int32_t param[1] = {4};
    uint8_t y[kBufferBytes] = {};

    CalculateTestData()
    {
        for (uint32_t i = 0; i < kBufferBytes; ++i) {
            x[i] = static_cast<uint8_t>(i + 1);
        }
    }
};

struct NodeOptions {
    DataType xDtype = DT_FLOAT;
    vector<int64_t> xShape = {1, 6};
    vector<int64_t> yShape = {1, 6};
    uint32_t inputNum = kAllInputNum;
    bool withCmd = true;
    bool withObfCoefficient = true;
    int32_t cmd = kCmdCalculate;
    float obfCoefficient = 1.0F;
};

// inputNum 可小于 3（用于触发输入缺失分支）；withCmd / withObfCoefficient 控制属性是否写入。
std::shared_ptr<NodeDef> MakeNodeDef(CalculateTestData &data, const NodeOptions &options)
{
    auto node_def = CpuKernelUtils::CreateNodeDef();
    const vector<int64_t> scalarShape = {1};
    NodeDefBuilder builder(node_def.get(), "ObfuscationCalculate", "ObfuscationCalculate");
    if (options.inputNum > kFdInputIndex) {
        builder.Input({"fd", DT_INT32, scalarShape, data.fd});
    }
    if (options.inputNum > kXInputIndex) {
        builder.Input({"x", options.xDtype, options.xShape, data.x});
    }
    if (options.inputNum > kParamInputIndex) {
        builder.Input({"param", DT_INT32, scalarShape, data.param});
    }
    builder.Output({"y", options.xDtype, options.yShape, data.y});
    if (options.withCmd) {
        builder.Attr("cmd", options.cmd);
    }
    if (options.withObfCoefficient) {
        builder.Attr("obf_coefficient", options.obfCoefficient);
    }
    return node_def;
}

// 失败分支下输出 y 不应被改写，保持全 0。
void ExpectOutputUnchanged(CalculateTestData &data)
{
    uint8_t expect[kBufferBytes] = {};
    EXPECT_EQ(CompareResult<uint8_t>(data.y, expect, kBufferBytes), true);
}
constexpr int32_t kMockFd = 100;

struct CalcMockSocket {
    int32_t fcntlGetRet = 0;
    int32_t fcntlSetRet = 0;
    int32_t sendCalls = 0;
    int32_t sendFailAt = -1;
    int32_t sendFailErrno = EPIPE;
    int32_t sendCloseAt = -1;
    int32_t sendEagainAt = -1;
    size_t sendChunk = 0;
    std::vector<uint8_t> sent;
    int32_t recvCalls = 0;
    int32_t recvFailAt = -1;
    int32_t recvFailErrno = EINVAL;
    int32_t recvCloseAt = -1;
    int32_t recvEintrAt = -1;
    size_t recvChunk = 0;
    std::vector<uint8_t> recvData;
    size_t recvOffset = 0;
    int32_t usleepCalls = 0;
    uint32_t usleepArg = 0;
};

CalcMockSocket g_calcMock;

int32_t CalcMockFcntlFn(int32_t fd, int32_t cmd, int32_t arg)
{
    (void)fd;
    (void)arg;
    if (cmd == F_GETFL) {
        return g_calcMock.fcntlGetRet;
    }
    if (cmd == F_SETFL) {
        return g_calcMock.fcntlSetRet;
    }
    return 0;
}

ssize_t CalcMockSendFn(int32_t fd, const void *buf, size_t len, int32_t flags)
{
    (void)fd;
    (void)flags;
    ++g_calcMock.sendCalls;
    if (g_calcMock.sendFailAt == g_calcMock.sendCalls) {
        errno = g_calcMock.sendFailErrno;
        return -1;
    }
    if (g_calcMock.sendCloseAt == g_calcMock.sendCalls) {
        return 0;
    }
    if (g_calcMock.sendEagainAt == g_calcMock.sendCalls) {
        errno = EAGAIN;
        return -1;
    }
    size_t copyLen = len;
    if (g_calcMock.sendChunk > 0 && copyLen > g_calcMock.sendChunk) {
        copyLen = g_calcMock.sendChunk;
    }
    const uint8_t *data = reinterpret_cast<const uint8_t *>(buf);
    g_calcMock.sent.insert(g_calcMock.sent.end(), data, data + copyLen);
    return static_cast<ssize_t>(copyLen);
}

ssize_t CalcMockRecvFn(int32_t fd, void *buf, size_t len, int32_t flags)
{
    (void)fd;
    (void)flags;
    ++g_calcMock.recvCalls;
    if (g_calcMock.recvCloseAt == g_calcMock.recvCalls) {
        return 0;
    }
    if (g_calcMock.recvFailAt == g_calcMock.recvCalls) {
        errno = g_calcMock.recvFailErrno;
        return -1;
    }
    if (g_calcMock.recvEintrAt == g_calcMock.recvCalls) {
        errno = EINTR;
        return -1;
    }
    if (g_calcMock.recvOffset >= g_calcMock.recvData.size()) {
        return 0;
    }
    size_t remain = g_calcMock.recvData.size() - g_calcMock.recvOffset;
    size_t copyLen = std::min(len, remain);
    if (g_calcMock.recvChunk > 0 && copyLen > g_calcMock.recvChunk) {
        copyLen = g_calcMock.recvChunk;
    }
    if (memcpy_s(buf, len, g_calcMock.recvData.data() + g_calcMock.recvOffset, copyLen) != 0) {
        return -1;
    }
    g_calcMock.recvOffset += copyLen;
    return static_cast<ssize_t>(copyLen);
}

int32_t CalcMockUsleepFn(uint32_t usec)
{
    ++g_calcMock.usleepCalls;
    g_calcMock.usleepArg = usec;
    return 0;
}

void InstallCalcMockOps()
{
    aicpu::SocketOps ops = aicpu::DefaultSocketOps();
    ops.fcntlFn = CalcMockFcntlFn;
    ops.sendFn = CalcMockSendFn;
    ops.recvFn = CalcMockRecvFn;
    ops.usleepFn = CalcMockUsleepFn;
    aicpu::SetSocketOpsForTest(ops);
}

void AppendCalcUint32(std::vector<uint8_t> &stream, uint32_t value)
{
    uint8_t buf[sizeof(uint32_t)] = {0};
    if (memcpy_s(buf, sizeof(buf), &value, sizeof(value)) != 0) {
        return;
    }
    stream.insert(stream.end(), buf, buf + sizeof(buf));
}

// 构造 calculate 响应流：4 字节长度 + 4 字节 caStatus + 4 字节 caReceiveLen + 数据体。
void BuildCalcResp(int32_t caStatus, uint32_t caReceiveLen, const std::vector<uint8_t> &payload)
{
    g_calcMock.recvData.clear();
    g_calcMock.recvOffset = 0;
    AppendCalcUint32(g_calcMock.recvData, htonl(44U));
    AppendCalcUint32(g_calcMock.recvData, static_cast<uint32_t>(caStatus));
    AppendCalcUint32(g_calcMock.recvData, caReceiveLen);
    g_calcMock.recvData.insert(g_calcMock.recvData.end(), payload.begin(), payload.end());
}

std::vector<uint8_t> MakePayload(uint32_t size, uint8_t start)
{
    std::vector<uint8_t> payload(size);
    for (uint32_t i = 0; i < size; ++i) {
        payload[i] = static_cast<uint8_t>(start + i);
    }
    return payload;
}
} // namespace

class TEST_OBFUSCATION_CALCULATE_UT : public testing::Test {
protected:
    void SetUp() override
    {
        g_calcMock = CalcMockSocket();
        aicpu::ResetSocketOpsForTest();
    }

    void TearDown() override
    {
        aicpu::ResetSocketOpsForTest();
        g_calcMock = CalcMockSocket();
    }
};

TEST_F(TEST_OBFUSCATION_CALCULATE_UT, ParamInvalid_MissingFdInput)
{
    CalculateTestData data;
    NodeOptions options;
    options.inputNum = 0;
    auto node_def = MakeNodeDef(data, options);
    RUN_KERNEL(node_def, HOST, KERNEL_STATUS_PARAM_INVALID);
    ExpectOutputUnchanged(data);
}

TEST_F(TEST_OBFUSCATION_CALCULATE_UT, ParamInvalid_MissingXInput)
{
    CalculateTestData data;
    NodeOptions options;
    options.inputNum = 1;
    auto node_def = MakeNodeDef(data, options);
    RUN_KERNEL(node_def, HOST, KERNEL_STATUS_PARAM_INVALID);
    ExpectOutputUnchanged(data);
}

TEST_F(TEST_OBFUSCATION_CALCULATE_UT, ParamInvalid_MissingParamInput)
{
    CalculateTestData data;
    NodeOptions options;
    options.inputNum = 2;
    auto node_def = MakeNodeDef(data, options);
    RUN_KERNEL(node_def, HOST, KERNEL_STATUS_PARAM_INVALID);
    ExpectOutputUnchanged(data);
}

TEST_F(TEST_OBFUSCATION_CALCULATE_UT, ParamInvalid_MissingCmdAttr)
{
    CalculateTestData data;
    NodeOptions options;
    options.withCmd = false;
    auto node_def = MakeNodeDef(data, options);
    RUN_KERNEL(node_def, HOST, KERNEL_STATUS_PARAM_INVALID);
    ExpectOutputUnchanged(data);
}

TEST_F(TEST_OBFUSCATION_CALCULATE_UT, ParamInvalid_MissingObfCoefficientAttr)
{
    CalculateTestData data;
    NodeOptions options;
    options.withObfCoefficient = false;
    auto node_def = MakeNodeDef(data, options);
    RUN_KERNEL(node_def, HOST, KERNEL_STATUS_PARAM_INVALID);
    ExpectOutputUnchanged(data);
}

TEST_F(TEST_OBFUSCATION_CALCULATE_UT, ParamInvalid_NegativeParam)
{
    CalculateTestData data;
    data.param[0] = -4;
    NodeOptions options;
    options.obfCoefficient = 0.5F;
    auto node_def = MakeNodeDef(data, options);
    RUN_KERNEL(node_def, HOST, KERNEL_STATUS_PARAM_INVALID);
    ExpectOutputUnchanged(data);
}

TEST_F(TEST_OBFUSCATION_CALCULATE_UT, ParamInvalid_CoefficientZero)
{
    CalculateTestData data;
    NodeOptions options;
    options.obfCoefficient = 0.0F;
    auto node_def = MakeNodeDef(data, options);
    RUN_KERNEL(node_def, HOST, KERNEL_STATUS_PARAM_INVALID);
    ExpectOutputUnchanged(data);
}

TEST_F(TEST_OBFUSCATION_CALCULATE_UT, ParamInvalid_CoefficientNegative)
{
    CalculateTestData data;
    NodeOptions options;
    options.obfCoefficient = -1.0F;
    auto node_def = MakeNodeDef(data, options);
    RUN_KERNEL(node_def, HOST, KERNEL_STATUS_PARAM_INVALID);
    ExpectOutputUnchanged(data);
}

TEST_F(TEST_OBFUSCATION_CALCULATE_UT, ParamInvalid_CoefficientGreaterThanOne)
{
    CalculateTestData data;
    NodeOptions options;
    options.obfCoefficient = 2.0F;
    auto node_def = MakeNodeDef(data, options);
    RUN_KERNEL(node_def, HOST, KERNEL_STATUS_PARAM_INVALID);
    ExpectOutputUnchanged(data);
}

TEST_F(TEST_OBFUSCATION_CALCULATE_UT, ParamInvalid_CoefficientNan)
{
    CalculateTestData data;
    NodeOptions options;
    options.obfCoefficient = std::numeric_limits<float>::quiet_NaN();
    auto node_def = MakeNodeDef(data, options);
    RUN_KERNEL(node_def, HOST, KERNEL_STATUS_PARAM_INVALID);
    ExpectOutputUnchanged(data);
}

TEST_F(TEST_OBFUSCATION_CALCULATE_UT, ParamInvalid_UnsupportedDataType)
{
    CalculateTestData data;
    NodeOptions options;
    options.xDtype = DT_INT32;
    options.obfCoefficient = 0.5F;
    auto node_def = MakeNodeDef(data, options);
    RUN_KERNEL(node_def, HOST, KERNEL_STATUS_PARAM_INVALID);
    ExpectOutputUnchanged(data);
}

TEST_F(TEST_OBFUSCATION_CALCULATE_UT, ParamInvalid_ColumnZeroHalfCoefficient)
{
    CalculateTestData data;
    data.param[0] = 0;
    NodeOptions options;
    options.obfCoefficient = 0.5F;
    auto node_def = MakeNodeDef(data, options);
    RUN_KERNEL(node_def, HOST, KERNEL_STATUS_PARAM_INVALID);
    ExpectOutputUnchanged(data);
}

TEST_F(TEST_OBFUSCATION_CALCULATE_UT, ParamInvalid_ColumnZeroMaxCoefficient)
{
    CalculateTestData data;
    data.param[0] = 0;
    NodeOptions options;
    options.obfCoefficient = 1.0F;
    auto node_def = MakeNodeDef(data, options);
    RUN_KERNEL(node_def, HOST, KERNEL_STATUS_PARAM_INVALID);
    ExpectOutputUnchanged(data);
}

TEST_F(TEST_OBFUSCATION_CALCULATE_UT, ParamInvalid_ColumnNotDivideDataSize)
{
    CalculateTestData data;
    // x 为 [1, 6] FLOAT，共 24 字节；columnLen = 5 不能整除 24 字节。
    data.param[0] = 5;
    NodeOptions options;
    options.xShape = {1, 6};
    options.yShape = {1, 6};
    options.obfCoefficient = 0.5F;
    auto node_def = MakeNodeDef(data, options);
    RUN_KERNEL(node_def, HOST, KERNEL_STATUS_PARAM_INVALID);
    ExpectOutputUnchanged(data);
}

TEST_F(TEST_OBFUSCATION_CALCULATE_UT, ParamInvalid_ColumnNotDivideElements)
{
    CalculateTestData data;
    // x 为 [1, 6] FLOAT，24 字节可被 columnLen = 4 整除，但 6 个元素不能被 4 整除，
    // 列切分会越界，需在进入 ExtractObfData 前拦截。
    data.param[0] = 4;
    NodeOptions options;
    options.xShape = {1, 6};
    options.yShape = {1, 6};
    options.obfCoefficient = 0.5F;
    auto node_def = MakeNodeDef(data, options);
    RUN_KERNEL(node_def, HOST, KERNEL_STATUS_PARAM_INVALID);
    ExpectOutputUnchanged(data);
}

TEST_F(TEST_OBFUSCATION_CALCULATE_UT, ParamInvalid_OutputBufferTooSmall)
{
    CalculateTestData data;
    data.param[0] = 4;
    NodeOptions options;
    options.xShape = {1, 8};
    options.yShape = {1, 2}; // y 仅 8 字节，小于 x 的 32 字节
    options.obfCoefficient = 0.5F;
    auto node_def = MakeNodeDef(data, options);
    RUN_KERNEL(node_def, HOST, KERNEL_STATUS_PARAM_INVALID);
    ExpectOutputUnchanged(data);
}

TEST_F(TEST_OBFUSCATION_CALCULATE_UT, ParamInvalid_ColumnRealSizeOverflow)
{
    CalculateTestData data;
    data.param[0] = kOverflowColumnLen;
    NodeOptions options;
    options.obfCoefficient = 1.0F;
    auto node_def = MakeNodeDef(data, options);
    RUN_KERNEL(node_def, HOST, KERNEL_STATUS_PARAM_INVALID);
    ExpectOutputUnchanged(data);
}

TEST_F(TEST_OBFUSCATION_CALCULATE_UT, ParamInvalid_ColumnRealSizeExceedsMaxChunk)
{
    CalculateTestData data;
    // FLOAT 下 param = 20000000 时单列 80000000 字节，超过 40MB 分片上限，按整张量处理会无法切分。
    data.param[0] = 20000000;
    NodeOptions options;
    options.obfCoefficient = 1.0F;
    auto node_def = MakeNodeDef(data, options);
    RUN_KERNEL(node_def, HOST, KERNEL_STATUS_PARAM_INVALID);
    ExpectOutputUnchanged(data);
}

TEST_F(TEST_OBFUSCATION_CALCULATE_UT, SendFailure_MaxCoefficientFloat)
{
    CalculateTestData data;
    // fd = -1 为非法连接符，socket 发送在 fcntl 阶段失败，依序触达 max 系数分支的发送失败返回。
    data.param[0] = 4;
    NodeOptions options;
    options.xShape = {1, 6};
    options.yShape = {1, 6};
    options.obfCoefficient = 1.0F;
    auto node_def = MakeNodeDef(data, options);
    RUN_KERNEL(node_def, HOST, KERNEL_STATUS_INNER_ERROR);
    ExpectOutputUnchanged(data);
}

TEST_F(TEST_OBFUSCATION_CALCULATE_UT, SendFailure_MaxCoefficientBfloat16)
{
    CalculateTestData data;
    data.param[0] = 4;
    NodeOptions options;
    options.xDtype = DT_BFLOAT16;
    options.xShape = {1, 8};
    options.yShape = {1, 8};
    options.obfCoefficient = 1.0F;
    auto node_def = MakeNodeDef(data, options);
    RUN_KERNEL(node_def, HOST, KERNEL_STATUS_INNER_ERROR);
    ExpectOutputUnchanged(data);
}

TEST_F(TEST_OBFUSCATION_CALCULATE_UT, SendFailure_HalfCoefficientFloat16)
{
    CalculateTestData data;
    // x 为 [1, 8] FLOAT16，16 字节；columnLen = 4，系数 0.5 -> 列内前 2 个元素混淆。
    data.param[0] = 4;
    NodeOptions options;
    options.xDtype = DT_FLOAT16;
    options.xShape = {1, 8};
    options.yShape = {1, 8};
    options.obfCoefficient = 0.5F;
    auto node_def = MakeNodeDef(data, options);
    RUN_KERNEL(node_def, HOST, KERNEL_STATUS_INNER_ERROR);
    ExpectOutputUnchanged(data);
}

TEST_F(TEST_OBFUSCATION_CALCULATE_UT, SendFailure_HalfCoefficientInt8)
{
    CalculateTestData data;
    // x 为 [1, 16] INT8，16 字节；columnLen = 4，系数 0.5 -> 列内前 2 个元素混淆。
    data.param[0] = 4;
    NodeOptions options;
    options.xDtype = DT_INT8;
    options.xShape = {1, 16};
    options.yShape = {1, 16};
    options.obfCoefficient = 0.5F;
    auto node_def = MakeNodeDef(data, options);
    RUN_KERNEL(node_def, HOST, KERNEL_STATUS_INNER_ERROR);
    ExpectOutputUnchanged(data);
}

TEST_F(TEST_OBFUSCATION_CALCULATE_UT, RecvSuccess_MaxCoefficient)
{
    CalculateTestData data;
    data.fd[0] = kMockFd;
    auto payload = MakePayload(24, 0xA0);
    BuildCalcResp(0, 24, payload);
    InstallCalcMockOps();
    NodeOptions options;
    options.xShape = {1, 6};
    options.yShape = {1, 6};
    options.obfCoefficient = 1.0F;
    auto node_def = MakeNodeDef(data, options);
    RUN_KERNEL(node_def, HOST, KERNEL_STATUS_OK);
    EXPECT_EQ(CompareResult<uint8_t>(data.y, payload.data(), 24), true);
    ASSERT_GE(g_calcMock.sent.size(), sizeof(uint32_t));
    EXPECT_EQ(g_calcMock.sent.size(), 48U);
    uint32_t msgLenField = 0;
    ASSERT_EQ(memcpy_s(&msgLenField, sizeof(msgLenField), g_calcMock.sent.data(), sizeof(uint32_t)), 0);
    EXPECT_EQ(ntohl(msgLenField), 44U);
}

TEST_F(TEST_OBFUSCATION_CALCULATE_UT, RecvSuccess_ChunkedSendAndShortRecv)
{
    CalculateTestData data;
    data.fd[0] = kMockFd;
    auto payload = MakePayload(24, 0x55);
    BuildCalcResp(0, 24, payload);
    g_calcMock.sendChunk = 3;
    g_calcMock.recvChunk = 1;
    InstallCalcMockOps();
    NodeOptions options;
    options.xShape = {1, 6};
    options.yShape = {1, 6};
    options.obfCoefficient = 1.0F;
    auto node_def = MakeNodeDef(data, options);
    RUN_KERNEL(node_def, HOST, KERNEL_STATUS_OK);
    EXPECT_EQ(CompareResult<uint8_t>(data.y, payload.data(), 24), true);
    EXPECT_EQ(g_calcMock.sent.size(), 48U);
    // sendChunk=3：4 字节长度头分 2 次发送（3+1），44 字节报文体分 15 次发送（14×3+2），共 17 次。
    EXPECT_EQ(g_calcMock.sendCalls, 17);
    EXPECT_EQ(g_calcMock.recvCalls, 36);
}

TEST_F(TEST_OBFUSCATION_CALCULATE_UT, RecvSuccess_HalfCoefficientFloat16)
{
    CalculateTestData data;
    data.fd[0] = kMockFd;
    data.param[0] = 4;
    auto payload = MakePayload(8, 0x11);
    BuildCalcResp(0, 8, payload);
    InstallCalcMockOps();
    NodeOptions options;
    options.xDtype = DT_FLOAT16;
    options.xShape = {1, 8};
    options.yShape = {1, 8};
    options.obfCoefficient = 0.5F;
    auto node_def = MakeNodeDef(data, options);
    RUN_KERNEL(node_def, HOST, KERNEL_STATUS_OK);
    uint8_t expect[16] = {};
    ASSERT_EQ(memcpy_s(expect, sizeof(expect), payload.data(), 4), 0);
    ASSERT_EQ(memcpy_s(expect + 4, sizeof(expect) - 4, data.x + 4, 4), 0);
    ASSERT_EQ(memcpy_s(expect + 8, sizeof(expect) - 8, payload.data() + 4, 4), 0);
    ASSERT_EQ(memcpy_s(expect + 12, sizeof(expect) - 12, data.x + 12, 4), 0);
    EXPECT_EQ(CompareResult<uint8_t>(data.y, expect, 16), true);
    EXPECT_EQ(g_calcMock.sent.size(), 32U);
}

TEST_F(TEST_OBFUSCATION_CALCULATE_UT, SendFailed_LenSendError)
{
    CalculateTestData data;
    data.fd[0] = kMockFd;
    BuildCalcResp(0, 24, MakePayload(24, 0x21));
    g_calcMock.sendFailAt = 1;
    g_calcMock.sendFailErrno = EPIPE;
    InstallCalcMockOps();
    NodeOptions options;
    options.obfCoefficient = 1.0F;
    auto node_def = MakeNodeDef(data, options);
    RUN_KERNEL(node_def, HOST, KERNEL_STATUS_INNER_ERROR);
    ExpectOutputUnchanged(data);
    EXPECT_EQ(g_calcMock.sent.size(), 0U);
}

TEST_F(TEST_OBFUSCATION_CALCULATE_UT, SendFailed_BodySendError)
{
    CalculateTestData data;
    data.fd[0] = kMockFd;
    BuildCalcResp(0, 24, MakePayload(24, 0x21));
    g_calcMock.sendFailAt = 2;
    g_calcMock.sendFailErrno = ECONNRESET;
    InstallCalcMockOps();
    NodeOptions options;
    options.obfCoefficient = 1.0F;
    auto node_def = MakeNodeDef(data, options);
    RUN_KERNEL(node_def, HOST, KERNEL_STATUS_INNER_ERROR);
    ExpectOutputUnchanged(data);
    EXPECT_EQ(g_calcMock.sent.size(), sizeof(uint32_t));
}

TEST_F(TEST_OBFUSCATION_CALCULATE_UT, SendFailed_PeerClosed)
{
    CalculateTestData data;
    data.fd[0] = kMockFd;
    BuildCalcResp(0, 24, MakePayload(24, 0x21));
    g_calcMock.sendCloseAt = 1;
    InstallCalcMockOps();
    NodeOptions options;
    options.obfCoefficient = 1.0F;
    auto node_def = MakeNodeDef(data, options);
    RUN_KERNEL(node_def, HOST, KERNEL_STATUS_INNER_ERROR);
    ExpectOutputUnchanged(data);
    EXPECT_EQ(g_calcMock.sent.size(), 0U);
}

TEST_F(TEST_OBFUSCATION_CALCULATE_UT, SendFailed_FcntlGetFlError)
{
    CalculateTestData data;
    data.fd[0] = kMockFd;
    BuildCalcResp(0, 24, MakePayload(24, 0x21));
    g_calcMock.fcntlGetRet = -1;
    InstallCalcMockOps();
    NodeOptions options;
    options.obfCoefficient = 1.0F;
    auto node_def = MakeNodeDef(data, options);
    RUN_KERNEL(node_def, HOST, KERNEL_STATUS_INNER_ERROR);
    ExpectOutputUnchanged(data);
    EXPECT_EQ(g_calcMock.sendCalls, 0);
}

TEST_F(TEST_OBFUSCATION_CALCULATE_UT, SendRetry_OnEagain)
{
    CalculateTestData data;
    data.fd[0] = kMockFd;
    auto payload = MakePayload(24, 0x33);
    BuildCalcResp(0, 24, payload);
    g_calcMock.sendEagainAt = 1;
    InstallCalcMockOps();
    NodeOptions options;
    options.obfCoefficient = 1.0F;
    auto node_def = MakeNodeDef(data, options);
    RUN_KERNEL(node_def, HOST, KERNEL_STATUS_OK);
    EXPECT_EQ(CompareResult<uint8_t>(data.y, payload.data(), 24), true);
    EXPECT_EQ(g_calcMock.usleepCalls, 1);
    EXPECT_EQ(g_calcMock.usleepArg, aicpu::OBF_SOCKET_USLEEP_TIME);
}

TEST_F(TEST_OBFUSCATION_CALCULATE_UT, RecvFailed_ReadLenError)
{
    CalculateTestData data;
    data.fd[0] = kMockFd;
    BuildCalcResp(0, 24, MakePayload(24, 0x44));
    g_calcMock.recvFailAt = 1;
    g_calcMock.recvFailErrno = EINVAL;
    InstallCalcMockOps();
    NodeOptions options;
    options.obfCoefficient = 1.0F;
    auto node_def = MakeNodeDef(data, options);
    RUN_KERNEL(node_def, HOST, KERNEL_STATUS_INNER_ERROR);
    ExpectOutputUnchanged(data);
    EXPECT_EQ(g_calcMock.recvCalls, 1);
}

TEST_F(TEST_OBFUSCATION_CALCULATE_UT, RecvFailed_PeerClosedOnLen)
{
    CalculateTestData data;
    data.fd[0] = kMockFd;
    BuildCalcResp(0, 24, MakePayload(24, 0x44));
    g_calcMock.recvCloseAt = 1;
    InstallCalcMockOps();
    NodeOptions options;
    options.obfCoefficient = 1.0F;
    auto node_def = MakeNodeDef(data, options);
    RUN_KERNEL(node_def, HOST, KERNEL_STATUS_INNER_ERROR);
    ExpectOutputUnchanged(data);
    EXPECT_EQ(g_calcMock.recvCalls, 1);
}

TEST_F(TEST_OBFUSCATION_CALCULATE_UT, RecvFailed_ReadCaStatusError)
{
    CalculateTestData data;
    data.fd[0] = kMockFd;
    BuildCalcResp(0, 24, MakePayload(24, 0x44));
    g_calcMock.recvFailAt = 2;
    g_calcMock.recvFailErrno = EINVAL;
    InstallCalcMockOps();
    NodeOptions options;
    options.obfCoefficient = 1.0F;
    auto node_def = MakeNodeDef(data, options);
    RUN_KERNEL(node_def, HOST, KERNEL_STATUS_INNER_ERROR);
    ExpectOutputUnchanged(data);
    EXPECT_EQ(g_calcMock.recvCalls, 2);
}

TEST_F(TEST_OBFUSCATION_CALCULATE_UT, RecvFailed_CaStatusNonZero)
{
    CalculateTestData data;
    data.fd[0] = kMockFd;
    BuildCalcResp(7, 0, {});
    InstallCalcMockOps();
    NodeOptions options;
    options.obfCoefficient = 1.0F;
    auto node_def = MakeNodeDef(data, options);
    RUN_KERNEL(node_def, HOST, KERNEL_STATUS_INNER_ERROR);
    ExpectOutputUnchanged(data);
    EXPECT_EQ(g_calcMock.recvCalls, 2);
}

TEST_F(TEST_OBFUSCATION_CALCULATE_UT, RecvFailed_ReadCaReceiveLenError)
{
    CalculateTestData data;
    data.fd[0] = kMockFd;
    BuildCalcResp(0, 24, MakePayload(24, 0x44));
    g_calcMock.recvFailAt = 3;
    g_calcMock.recvFailErrno = EINVAL;
    InstallCalcMockOps();
    NodeOptions options;
    options.obfCoefficient = 1.0F;
    auto node_def = MakeNodeDef(data, options);
    RUN_KERNEL(node_def, HOST, KERNEL_STATUS_INNER_ERROR);
    ExpectOutputUnchanged(data);
    EXPECT_EQ(g_calcMock.recvCalls, 3);
}

TEST_F(TEST_OBFUSCATION_CALCULATE_UT, RecvFailed_CaReceiveLenExceedDataSize)
{
    CalculateTestData data;
    data.fd[0] = kMockFd;
    BuildCalcResp(0, 25, {});
    InstallCalcMockOps();
    NodeOptions options;
    options.obfCoefficient = 1.0F;
    auto node_def = MakeNodeDef(data, options);
    RUN_KERNEL(node_def, HOST, KERNEL_STATUS_INNER_ERROR);
    ExpectOutputUnchanged(data);
    EXPECT_EQ(g_calcMock.recvCalls, 3);
}

TEST_F(TEST_OBFUSCATION_CALCULATE_UT, RecvFailed_ReadObfDataError)
{
    CalculateTestData data;
    data.fd[0] = kMockFd;
    BuildCalcResp(0, 24, MakePayload(24, 0x44));
    g_calcMock.recvFailAt = 4;
    g_calcMock.recvFailErrno = EINVAL;
    InstallCalcMockOps();
    NodeOptions options;
    options.obfCoefficient = 1.0F;
    auto node_def = MakeNodeDef(data, options);
    RUN_KERNEL(node_def, HOST, KERNEL_STATUS_INNER_ERROR);
    ExpectOutputUnchanged(data);
    EXPECT_EQ(g_calcMock.recvCalls, 4);
}

TEST_F(TEST_OBFUSCATION_CALCULATE_UT, RecvRetry_OnEintr)
{
    CalculateTestData data;
    data.fd[0] = kMockFd;
    auto payload = MakePayload(24, 0x66);
    BuildCalcResp(0, 24, payload);
    g_calcMock.recvEintrAt = 1;
    InstallCalcMockOps();
    NodeOptions options;
    options.obfCoefficient = 1.0F;
    auto node_def = MakeNodeDef(data, options);
    RUN_KERNEL(node_def, HOST, KERNEL_STATUS_OK);
    EXPECT_EQ(CompareResult<uint8_t>(data.y, payload.data(), 24), true);
    EXPECT_EQ(g_calcMock.recvCalls, 5);
}
