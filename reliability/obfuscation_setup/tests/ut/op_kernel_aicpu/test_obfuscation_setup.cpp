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
 * \file test_obfuscation_setup.cpp
 * \brief ObfuscationSetup AI CPU kernel UT.
 *
 * 说明：本算子配置下限（cmd != 16）会走到 socket 通信，UT 通过
 * aicpu::SetSocketOpsForTest 注入 socket 系统调用桩，覆盖建连成功与失败、发送/接收成功与各失败分支；
 * 不注入桩时走默认真实系统调用（如无对端服务的建连失败分支）。
 */

#include <algorithm>
#include <arpa/inet.h>
#include <cerrno>
#include <cstdint>
#include <cstring>
#include <fcntl.h>
#include <string>
#include <sys/socket.h>
#include <unistd.h>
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
constexpr int32_t kCmdSetup = 1;
constexpr int32_t kCmdCloseFd = 16;
constexpr int32_t kThreadNum = 4;
constexpr float kObfCoefficient = 1.0F;
constexpr int32_t kInvalidLargeFd = 1 << 30;
constexpr uint32_t kAllInputNum = 6;
constexpr size_t kFdToCloseIdx = 0;
constexpr size_t kDataTypeIdx = 1;
constexpr size_t kHiddenSizeIdx = 2;
constexpr size_t kTpRankIdx = 3;
constexpr size_t kModelObfSeedIdIdx = 4;
constexpr size_t kDataObfSeedIdIdx = 5;
constexpr size_t kFdOutputIdx = 6;

// 构造 ObfuscationSetup 节点；input_num 可小于 6（用于触发输入缺失分支），with_attrs 为 false 时不写属性。
auto MakeNodeDef(const std::vector<void *> &datas, uint32_t input_num, bool with_attrs, int32_t cmd,
                 int32_t thread_num, float obf_coefficient)
{
    auto node_def = CpuKernelUtils::CreateNodeDef();
    vector<int64_t> shape = {1};
    vector<DataType> data_types = {DT_INT32, DT_INT32, DT_INT32, DT_INT32, DT_INT32, DT_INT32, DT_INT32};
    NodeDefBuilder builder(node_def.get(), "ObfuscationSetup", "ObfuscationSetup");
    builder.Input({"fd_to_close", data_types[0], shape, datas[kFdToCloseIdx]});
    if (input_num > kDataTypeIdx) {
        builder.Input({"data_type", data_types[1], shape, datas[kDataTypeIdx]});
    }
    if (input_num > kHiddenSizeIdx) {
        builder.Input({"hidden_size", data_types[2], shape, datas[kHiddenSizeIdx]});
    }
    if (input_num > kTpRankIdx) {
        builder.Input({"tp_rank", data_types[3], shape, datas[kTpRankIdx]});
    }
    if (input_num > kModelObfSeedIdIdx) {
        builder.Input({"model_obf_seed_id", data_types[4], shape, datas[kModelObfSeedIdIdx]});
    }
    if (input_num > kDataObfSeedIdIdx) {
        builder.Input({"data_obf_seed_id", data_types[5], shape, datas[kDataObfSeedIdIdx]});
    }
    builder.Output({"fd", data_types[6], shape, datas[kFdOutputIdx]});
    if (with_attrs) {
        builder.Attr("cmd", cmd).Attr("thread_num", thread_num).Attr("obf_coefficient", obf_coefficient);
    }
    return node_def;
}

struct SetupInputs {
    int32_t fd_to_close[1] = {0};
    int32_t data_type[1] = {0};
    int32_t hidden_size[1] = {128};
    int32_t tp_rank[1] = {0};
    int32_t model_obf_seed_id[1] = {1};
    int32_t data_obf_seed_id[1] = {1};
    int32_t fd[1] = {0};

    std::vector<void *> Datas()
    {
        return {reinterpret_cast<void *>(fd_to_close), reinterpret_cast<void *>(data_type),
                reinterpret_cast<void *>(hidden_size), reinterpret_cast<void *>(tp_rank),
                reinterpret_cast<void *>(model_obf_seed_id), reinterpret_cast<void *>(data_obf_seed_id),
                reinterpret_cast<void *>(fd)};
    }
};
constexpr int32_t kMockFd = 100;
constexpr uint32_t kSetupMsgHeadSize = 8;
constexpr uint32_t kObfConfigSize = 28;
constexpr uint32_t kSetupFrameSize = sizeof(uint32_t) + kSetupMsgHeadSize + kObfConfigSize;

struct SetupMockSocket {
    int32_t socketRet = kMockFd;
    int32_t socketCalls = 0;
    int32_t connectCalls = 0;
    int32_t connectFailTimes = 0;
    int32_t connectRet = 0;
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
    int32_t closeCalls = 0;
};

SetupMockSocket g_setupMock;

int32_t SetupMockSocketFn(int32_t domain, int32_t type, int32_t protocol)
{
    (void)domain;
    (void)type;
    (void)protocol;
    ++g_setupMock.socketCalls;
    return g_setupMock.socketRet;
}

int32_t SetupMockConnectFn(int32_t fd, const struct sockaddr *addr, socklen_t addrLen)
{
    (void)fd;
    (void)addr;
    (void)addrLen;
    ++g_setupMock.connectCalls;
    if (g_setupMock.connectFailTimes > 0) {
        --g_setupMock.connectFailTimes;
        return -1;
    }
    return g_setupMock.connectRet;
}

int32_t SetupMockFcntlFn(int32_t fd, int32_t cmd, int32_t arg)
{
    (void)fd;
    (void)arg;
    if (cmd == F_GETFL) {
        return g_setupMock.fcntlGetRet;
    }
    if (cmd == F_SETFL) {
        return g_setupMock.fcntlSetRet;
    }
    return 0;
}

ssize_t SetupMockSendFn(int32_t fd, const void *buf, size_t len, int32_t flags)
{
    (void)fd;
    (void)flags;
    ++g_setupMock.sendCalls;
    if (g_setupMock.sendFailAt == g_setupMock.sendCalls) {
        errno = g_setupMock.sendFailErrno;
        return -1;
    }
    if (g_setupMock.sendCloseAt == g_setupMock.sendCalls) {
        return 0;
    }
    if (g_setupMock.sendEagainAt == g_setupMock.sendCalls) {
        errno = EAGAIN;
        return -1;
    }
    size_t copyLen = len;
    if (g_setupMock.sendChunk > 0 && copyLen > g_setupMock.sendChunk) {
        copyLen = g_setupMock.sendChunk;
    }
    const uint8_t *data = reinterpret_cast<const uint8_t *>(buf);
    g_setupMock.sent.insert(g_setupMock.sent.end(), data, data + copyLen);
    return static_cast<ssize_t>(copyLen);
}

ssize_t SetupMockRecvFn(int32_t fd, void *buf, size_t len, int32_t flags)
{
    (void)fd;
    (void)flags;
    ++g_setupMock.recvCalls;
    if (g_setupMock.recvCloseAt == g_setupMock.recvCalls) {
        return 0;
    }
    if (g_setupMock.recvFailAt == g_setupMock.recvCalls) {
        errno = g_setupMock.recvFailErrno;
        return -1;
    }
    if (g_setupMock.recvEintrAt == g_setupMock.recvCalls) {
        errno = EINTR;
        return -1;
    }
    if (g_setupMock.recvOffset >= g_setupMock.recvData.size()) {
        return 0;
    }
    size_t remain = g_setupMock.recvData.size() - g_setupMock.recvOffset;
    size_t copyLen = std::min(len, remain);
    if (g_setupMock.recvChunk > 0 && copyLen > g_setupMock.recvChunk) {
        copyLen = g_setupMock.recvChunk;
    }
    if (memcpy_s(buf, len, g_setupMock.recvData.data() + g_setupMock.recvOffset, copyLen) != 0) {
        errno = EINVAL;
        return -1;
    }
    g_setupMock.recvOffset += copyLen;
    return static_cast<ssize_t>(copyLen);
}

int32_t SetupMockUsleepFn(uint32_t usec)
{
    ++g_setupMock.usleepCalls;
    g_setupMock.usleepArg = usec;
    return 0;
}

int32_t SetupMockCloseFn(int32_t fd)
{
    (void)fd;
    ++g_setupMock.closeCalls;
    return 0;
}

void InstallSetupMockOps()
{
    aicpu::SocketOps ops = aicpu::DefaultSocketOps();
    ops.socketFn = SetupMockSocketFn;
    ops.connectFn = SetupMockConnectFn;
    ops.fcntlFn = SetupMockFcntlFn;
    ops.sendFn = SetupMockSendFn;
    ops.recvFn = SetupMockRecvFn;
    ops.usleepFn = SetupMockUsleepFn;
    ops.closeFn = SetupMockCloseFn;
    aicpu::SetSocketOpsForTest(ops);
}

void AppendUint32(std::vector<uint8_t> &stream, uint32_t value)
{
    uint8_t buf[sizeof(uint32_t)] = {0};
    if (memcpy_s(buf, sizeof(buf), &value, sizeof(value)) != 0) {
        return;
    }
    stream.insert(stream.end(), buf, buf + sizeof(buf));
}

// 构造 setup 响应：4 字节网络序长度 + 4 字节 CA 状态（native 序）。
void BuildSetupResp(uint32_t caStatus)
{
    g_setupMock.recvData.clear();
    g_setupMock.recvOffset = 0;
    AppendUint32(g_setupMock.recvData, htonl(static_cast<uint32_t>(sizeof(int32_t))));
    AppendUint32(g_setupMock.recvData, caStatus);
}

uint32_t ReadSentMsgLenField()
{
    uint32_t lenField = 0;
    if (g_setupMock.sent.size() < sizeof(uint32_t)) {
        return 0;
    }
    if (memcpy_s(&lenField, sizeof(lenField), g_setupMock.sent.data(), sizeof(uint32_t)) != 0) {
        return 0;
    }
    return ntohl(lenField);
}
} // namespace

class TEST_OBFUSCATION_SETUP_UT : public testing::Test {
protected:
    void SetUp() override
    {
        g_setupMock = SetupMockSocket();
        aicpu::ResetSocketOpsForTest();
    }

    void TearDown() override
    {
        aicpu::ResetSocketOpsForTest();
        g_setupMock = SetupMockSocket();
    }
};

TEST_F(TEST_OBFUSCATION_SETUP_UT, ParamInvalid_MissingCmdAttr)
{
    SetupInputs inputs;
    auto node_def = MakeNodeDef(inputs.Datas(), kAllInputNum, false, 0, 0, 0.0F);
    RUN_KERNEL(node_def, HOST, KERNEL_STATUS_PARAM_INVALID);
    int32_t expect_fd[1] = {0};
    EXPECT_EQ(CompareResult<int32_t>(inputs.fd, expect_fd, 1), true);
}

TEST_F(TEST_OBFUSCATION_SETUP_UT, CloseFd_NegativeFdRejected)
{
    SetupInputs inputs;
    inputs.fd_to_close[0] = -1;
    auto node_def = MakeNodeDef(inputs.Datas(), kAllInputNum, true, kCmdCloseFd, kThreadNum, kObfCoefficient);
    RUN_KERNEL(node_def, HOST, KERNEL_STATUS_PARAM_INVALID);
    int32_t expect_fd[1] = {0};
    EXPECT_EQ(CompareResult<int32_t>(inputs.fd, expect_fd, 1), true);
}

TEST_F(TEST_OBFUSCATION_SETUP_UT, CloseFd_CloseFailed)
{
    SetupInputs inputs;
    inputs.fd_to_close[0] = kInvalidLargeFd;
    auto node_def = MakeNodeDef(inputs.Datas(), kAllInputNum, true, kCmdCloseFd, kThreadNum, kObfCoefficient);
    RUN_KERNEL(node_def, HOST, KERNEL_STATUS_INNER_ERROR);
    int32_t expect_fd[1] = {0};
    EXPECT_EQ(CompareResult<int32_t>(inputs.fd, expect_fd, 1), true);
}

TEST_F(TEST_OBFUSCATION_SETUP_UT, CloseFd_CloseSuccess)
{
    int32_t real_fd = open("/dev/null", O_RDONLY);
    ASSERT_GE(real_fd, 0);
    SetupInputs inputs;
    inputs.fd_to_close[0] = real_fd;
    auto node_def = MakeNodeDef(inputs.Datas(), kAllInputNum, true, kCmdCloseFd, kThreadNum, kObfCoefficient);
    RUN_KERNEL(node_def, HOST, KERNEL_STATUS_OK);
    // 关闭成功：该 fd 已不可用，且输出 fd 未被改写。
    errno = 0;
    EXPECT_EQ(fcntl(real_fd, F_GETFD), -1);
    EXPECT_EQ(errno, EBADF);
    int32_t expect_fd[1] = {0};
    EXPECT_EQ(CompareResult<int32_t>(inputs.fd, expect_fd, 1), true);
}

TEST_F(TEST_OBFUSCATION_SETUP_UT, Setup_GetTpRankMissingInput)
{
    SetupInputs inputs;
    // 只挂 3 个输入，ctx.Input(3) 为空，GetTpRank 失败后 Compute 返回内部错误。
    auto node_def = MakeNodeDef(inputs.Datas(), 3, true, kCmdSetup, kThreadNum, kObfCoefficient);
    RUN_KERNEL(node_def, HOST, KERNEL_STATUS_INNER_ERROR);
    int32_t expect_fd[1] = {0};
    EXPECT_EQ(CompareResult<int32_t>(inputs.fd, expect_fd, 1), true);
}

TEST_F(TEST_OBFUSCATION_SETUP_UT, Setup_CreateConnFailedWithoutPeer)
{
    SetupInputs inputs;
    // 未启动 PMCC 混淆引擎对端服务时，InitClient 建连失败，Compute 返回内部错误。
    auto node_def = MakeNodeDef(inputs.Datas(), kAllInputNum, true, kCmdSetup, kThreadNum, kObfCoefficient);
    RUN_KERNEL(node_def, HOST, KERNEL_STATUS_INNER_ERROR);
    int32_t expect_fd[1] = {0};
    EXPECT_EQ(CompareResult<int32_t>(inputs.fd, expect_fd, 1), true);
}

TEST_F(TEST_OBFUSCATION_SETUP_UT, Setup_SendRecvSuccess_SingleRecv)
{
    SetupInputs inputs;
    BuildSetupResp(0);
    InstallSetupMockOps();
    auto node_def = MakeNodeDef(inputs.Datas(), kAllInputNum, true, kCmdSetup, kThreadNum, kObfCoefficient);
    RUN_KERNEL(node_def, HOST, KERNEL_STATUS_OK);
    int32_t expect_fd[1] = {kMockFd};
    EXPECT_EQ(CompareResult<int32_t>(inputs.fd, expect_fd, 1), true);
    EXPECT_EQ(g_setupMock.socketCalls, 1);
    EXPECT_EQ(g_setupMock.connectCalls, 1);
    EXPECT_EQ(g_setupMock.sent.size(), static_cast<size_t>(kSetupFrameSize));
    EXPECT_EQ(ReadSentMsgLenField(), kSetupMsgHeadSize + kObfConfigSize);
    EXPECT_EQ(g_setupMock.closeCalls, 0);
}

TEST_F(TEST_OBFUSCATION_SETUP_UT, Setup_SendRecvSuccess_ChunkedSendAndShortRecv)
{
    SetupInputs inputs;
    BuildSetupResp(0);
    g_setupMock.sendChunk = 2;
    g_setupMock.recvChunk = 1;
    InstallSetupMockOps();
    auto node_def = MakeNodeDef(inputs.Datas(), kAllInputNum, true, kCmdSetup, kThreadNum, kObfCoefficient);
    RUN_KERNEL(node_def, HOST, KERNEL_STATUS_OK);
    int32_t expect_fd[1] = {kMockFd};
    EXPECT_EQ(CompareResult<int32_t>(inputs.fd, expect_fd, 1), true);
    EXPECT_EQ(g_setupMock.sent.size(), static_cast<size_t>(kSetupFrameSize));
    EXPECT_EQ(g_setupMock.sendCalls, 20);
    EXPECT_EQ(g_setupMock.recvCalls, 8);
}

TEST_F(TEST_OBFUSCATION_SETUP_UT, Setup_SendFailed_LenSendError)
{
    SetupInputs inputs;
    BuildSetupResp(0);
    g_setupMock.sendFailAt = 1;
    g_setupMock.sendFailErrno = EPIPE;
    InstallSetupMockOps();
    auto node_def = MakeNodeDef(inputs.Datas(), kAllInputNum, true, kCmdSetup, kThreadNum, kObfCoefficient);
    RUN_KERNEL(node_def, HOST, KERNEL_STATUS_INNER_ERROR);
    int32_t expect_fd[1] = {kMockFd};
    EXPECT_EQ(CompareResult<int32_t>(inputs.fd, expect_fd, 1), true);
    EXPECT_EQ(g_setupMock.sent.size(), 0U);
}

TEST_F(TEST_OBFUSCATION_SETUP_UT, Setup_SendFailed_DataSendError)
{
    SetupInputs inputs;
    BuildSetupResp(0);
    g_setupMock.sendFailAt = 2;
    g_setupMock.sendFailErrno = ECONNRESET;
    InstallSetupMockOps();
    auto node_def = MakeNodeDef(inputs.Datas(), kAllInputNum, true, kCmdSetup, kThreadNum, kObfCoefficient);
    RUN_KERNEL(node_def, HOST, KERNEL_STATUS_INNER_ERROR);
    int32_t expect_fd[1] = {kMockFd};
    EXPECT_EQ(CompareResult<int32_t>(inputs.fd, expect_fd, 1), true);
    EXPECT_EQ(g_setupMock.sent.size(), sizeof(uint32_t));
}

TEST_F(TEST_OBFUSCATION_SETUP_UT, Setup_SendFailed_PeerClosed)
{
    SetupInputs inputs;
    BuildSetupResp(0);
    g_setupMock.sendCloseAt = 1;
    InstallSetupMockOps();
    auto node_def = MakeNodeDef(inputs.Datas(), kAllInputNum, true, kCmdSetup, kThreadNum, kObfCoefficient);
    RUN_KERNEL(node_def, HOST, KERNEL_STATUS_INNER_ERROR);
    int32_t expect_fd[1] = {kMockFd};
    EXPECT_EQ(CompareResult<int32_t>(inputs.fd, expect_fd, 1), true);
    EXPECT_EQ(g_setupMock.sent.size(), 0U);
}

TEST_F(TEST_OBFUSCATION_SETUP_UT, Setup_SendFailed_FcntlGetFlError)
{
    SetupInputs inputs;
    BuildSetupResp(0);
    g_setupMock.fcntlGetRet = -1;
    InstallSetupMockOps();
    auto node_def = MakeNodeDef(inputs.Datas(), kAllInputNum, true, kCmdSetup, kThreadNum, kObfCoefficient);
    RUN_KERNEL(node_def, HOST, KERNEL_STATUS_INNER_ERROR);
    int32_t expect_fd[1] = {kMockFd};
    EXPECT_EQ(CompareResult<int32_t>(inputs.fd, expect_fd, 1), true);
    EXPECT_EQ(g_setupMock.sendCalls, 0);
}

TEST_F(TEST_OBFUSCATION_SETUP_UT, Setup_SendFailed_FcntlSetFlError)
{
    SetupInputs inputs;
    BuildSetupResp(0);
    g_setupMock.fcntlSetRet = -1;
    InstallSetupMockOps();
    auto node_def = MakeNodeDef(inputs.Datas(), kAllInputNum, true, kCmdSetup, kThreadNum, kObfCoefficient);
    RUN_KERNEL(node_def, HOST, KERNEL_STATUS_INNER_ERROR);
    int32_t expect_fd[1] = {kMockFd};
    EXPECT_EQ(CompareResult<int32_t>(inputs.fd, expect_fd, 1), true);
    EXPECT_EQ(g_setupMock.sendCalls, 0);
}

TEST_F(TEST_OBFUSCATION_SETUP_UT, Setup_SendRetry_OnEagain)
{
    SetupInputs inputs;
    BuildSetupResp(0);
    g_setupMock.sendEagainAt = 1;
    InstallSetupMockOps();
    auto node_def = MakeNodeDef(inputs.Datas(), kAllInputNum, true, kCmdSetup, kThreadNum, kObfCoefficient);
    RUN_KERNEL(node_def, HOST, KERNEL_STATUS_OK);
    EXPECT_EQ(g_setupMock.usleepCalls, 1);
    EXPECT_EQ(g_setupMock.usleepArg, aicpu::OBF_SOCKET_USLEEP_TIME);
    EXPECT_EQ(g_setupMock.sent.size(), static_cast<size_t>(kSetupFrameSize));
}

TEST_F(TEST_OBFUSCATION_SETUP_UT, Setup_RecvFailed_PeerClosed)
{
    SetupInputs inputs;
    BuildSetupResp(0);
    g_setupMock.recvCloseAt = 1;
    InstallSetupMockOps();
    auto node_def = MakeNodeDef(inputs.Datas(), kAllInputNum, true, kCmdSetup, kThreadNum, kObfCoefficient);
    RUN_KERNEL(node_def, HOST, KERNEL_STATUS_INNER_ERROR);
    EXPECT_EQ(g_setupMock.recvCalls, 1);
}

TEST_F(TEST_OBFUSCATION_SETUP_UT, Setup_RecvFailed_RecvError)
{
    SetupInputs inputs;
    BuildSetupResp(0);
    g_setupMock.recvFailAt = 1;
    g_setupMock.recvFailErrno = EINVAL;
    InstallSetupMockOps();
    auto node_def = MakeNodeDef(inputs.Datas(), kAllInputNum, true, kCmdSetup, kThreadNum, kObfCoefficient);
    RUN_KERNEL(node_def, HOST, KERNEL_STATUS_INNER_ERROR);
    EXPECT_EQ(g_setupMock.recvCalls, 1);
}

TEST_F(TEST_OBFUSCATION_SETUP_UT, Setup_RecvRetry_OnEintr)
{
    SetupInputs inputs;
    BuildSetupResp(0);
    g_setupMock.recvEintrAt = 1;
    InstallSetupMockOps();
    auto node_def = MakeNodeDef(inputs.Datas(), kAllInputNum, true, kCmdSetup, kThreadNum, kObfCoefficient);
    RUN_KERNEL(node_def, HOST, KERNEL_STATUS_OK);
    EXPECT_EQ(g_setupMock.recvCalls, 3);
}

TEST_F(TEST_OBFUSCATION_SETUP_UT, Setup_RecvFailed_PayloadClosed)
{
    SetupInputs inputs;
    BuildSetupResp(0);
    g_setupMock.recvData.resize(sizeof(uint32_t));
    InstallSetupMockOps();
    auto node_def = MakeNodeDef(inputs.Datas(), kAllInputNum, true, kCmdSetup, kThreadNum, kObfCoefficient);
    RUN_KERNEL(node_def, HOST, KERNEL_STATUS_INNER_ERROR);
    EXPECT_EQ(g_setupMock.recvCalls, 2);
}

TEST_F(TEST_OBFUSCATION_SETUP_UT, Setup_RecvFailed_InvalidLen)
{
    SetupInputs inputs;
    g_setupMock.recvData.clear();
    g_setupMock.recvOffset = 0;
    AppendUint32(g_setupMock.recvData, htonl(2U));
    InstallSetupMockOps();
    auto node_def = MakeNodeDef(inputs.Datas(), kAllInputNum, true, kCmdSetup, kThreadNum, kObfCoefficient);
    RUN_KERNEL(node_def, HOST, KERNEL_STATUS_INNER_ERROR);
    EXPECT_EQ(g_setupMock.recvCalls, 1);
}

TEST_F(TEST_OBFUSCATION_SETUP_UT, Setup_RecvFailed_CaStatusNonZero)
{
    SetupInputs inputs;
    BuildSetupResp(7);
    InstallSetupMockOps();
    auto node_def = MakeNodeDef(inputs.Datas(), kAllInputNum, true, kCmdSetup, kThreadNum, kObfCoefficient);
    RUN_KERNEL(node_def, HOST, KERNEL_STATUS_INNER_ERROR);
    EXPECT_EQ(g_setupMock.recvCalls, 2);
}

TEST_F(TEST_OBFUSCATION_SETUP_UT, Setup_CreateConn_SocketCreateFailed)
{
    SetupInputs inputs;
    g_setupMock.socketRet = -1;
    InstallSetupMockOps();
    auto node_def = MakeNodeDef(inputs.Datas(), kAllInputNum, true, kCmdSetup, kThreadNum, kObfCoefficient);
    RUN_KERNEL(node_def, HOST, KERNEL_STATUS_INNER_ERROR);
    int32_t expect_fd[1] = {0};
    EXPECT_EQ(CompareResult<int32_t>(inputs.fd, expect_fd, 1), true);
    EXPECT_EQ(g_setupMock.socketCalls, 1);
    EXPECT_EQ(g_setupMock.connectCalls, 0);
}

TEST_F(TEST_OBFUSCATION_SETUP_UT, Setup_CreateConn_FirstPathFailedThenSuccess)
{
    SetupInputs inputs;
    BuildSetupResp(0);
    g_setupMock.connectFailTimes = 1;
    g_setupMock.connectRet = 0;
    InstallSetupMockOps();
    auto node_def = MakeNodeDef(inputs.Datas(), kAllInputNum, true, kCmdSetup, kThreadNum, kObfCoefficient);
    RUN_KERNEL(node_def, HOST, KERNEL_STATUS_OK);
    int32_t expect_fd[1] = {kMockFd};
    EXPECT_EQ(CompareResult<int32_t>(inputs.fd, expect_fd, 1), true);
    EXPECT_EQ(g_setupMock.connectCalls, 2);
}

TEST_F(TEST_OBFUSCATION_SETUP_UT, Setup_CreateConn_AllPathsFailed)
{
    SetupInputs inputs;
    BuildSetupResp(0);
    g_setupMock.connectFailTimes = 2;
    InstallSetupMockOps();
    auto node_def = MakeNodeDef(inputs.Datas(), kAllInputNum, true, kCmdSetup, kThreadNum, kObfCoefficient);
    RUN_KERNEL(node_def, HOST, KERNEL_STATUS_INNER_ERROR);
    int32_t expect_fd[1] = {0};
    EXPECT_EQ(CompareResult<int32_t>(inputs.fd, expect_fd, 1), true);
    EXPECT_EQ(g_setupMock.connectCalls, 2);
}
