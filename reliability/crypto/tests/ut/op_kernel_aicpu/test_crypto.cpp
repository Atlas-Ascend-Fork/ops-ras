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
 * \file test_crypto.cpp
 * \brief Crypto 算子 AI CPU kernel UT
 */

#include <algorithm>
#include <arpa/inet.h>
#include <cerrno>
#include <cstdint>
#include <cstring>
#include <memory>
#include <sys/socket.h>
#include <vector>

#include "gtest/gtest.h"

#include "aicpu/obfuscation_socket_util.h"
#include "cpu_kernel_utils.h"
#include "node_def_builder.h"
#include "securec.h"
#include "utils/aicpu_test_utils.h"
#include "../../../op_kernel_aicpu/crypto_aicpu.h"

using namespace std;
using namespace aicpu;

namespace {

constexpr uint32_t kCryptoSuccess = 0;
constexpr uint32_t kCryptoFailure = 10006;
constexpr size_t kKeySize = 16;
constexpr size_t kIvSize = 16;
constexpr size_t kTagSize = 16;
constexpr size_t kMsgSize = 64;
constexpr size_t kOpConfigWords = 6;

constexpr uint32_t kVersionA2A3 = 1;
constexpr uint32_t kVersionA5 = 2;
constexpr uint32_t kModeLoadKey = 0;
constexpr uint32_t kModeEncrypt = 1;
constexpr uint32_t kModeDecrypt = 2;
constexpr uint32_t kAlgAesCtr128 = 1;
constexpr uint32_t kAlgAesGcm128 = 2;
constexpr uint32_t kKeyTypeRaw = 1;

// NIST SP 800-38A F.5.1 CTR-AES128.Encrypt
const uint8_t kCtrKey[kKeySize] = {0x2b, 0x7e, 0x15, 0x16, 0x28, 0xae, 0xd2, 0xa6,
                                   0xab, 0xf7, 0x15, 0x88, 0x09, 0xcf, 0x4f, 0x3c};
const uint8_t kCtrIv[kIvSize] = {0xf0, 0xf1, 0xf2, 0xf3, 0xf4, 0xf5, 0xf6, 0xf7,
                                 0xf8, 0xf9, 0xfa, 0xfb, 0xfc, 0xfd, 0xfe, 0xff};
const uint8_t kCtrPlaintext[kMsgSize] = {
    0x6b, 0xc1, 0xbe, 0xe2, 0x2e, 0x40, 0x9f, 0x96, 0xe9, 0x3d, 0x7e, 0x11, 0x73, 0x93, 0x17, 0x2a,
    0xae, 0x2d, 0x8a, 0x57, 0x1e, 0x03, 0xac, 0x9c, 0x9e, 0xb7, 0x6f, 0xac, 0x45, 0xaf, 0x8e, 0x51,
    0x30, 0xc8, 0x1c, 0x46, 0xa3, 0x5c, 0xe4, 0x11, 0xe5, 0xfb, 0xc1, 0x19, 0x1a, 0x0a, 0x52, 0xef,
    0xf6, 0x9f, 0x24, 0x45, 0xdf, 0x4f, 0x9b, 0x17, 0xad, 0x2b, 0x41, 0x7b, 0xe6, 0x6c, 0x37, 0x10};
const uint8_t kCtrCiphertext[kMsgSize] = {
    0x87, 0x4d, 0x61, 0x91, 0xb6, 0x20, 0xe3, 0x26, 0x1b, 0xef, 0x68, 0x64, 0x99, 0x0d, 0xb6, 0xce,
    0x98, 0x06, 0xf6, 0x6b, 0x79, 0x70, 0xfd, 0xff, 0x86, 0x17, 0x18, 0x7b, 0xb9, 0xff, 0xfd, 0xff,
    0x5a, 0xe4, 0xdf, 0x3e, 0xdb, 0xd5, 0xd3, 0x5e, 0x5b, 0x4f, 0x09, 0x02, 0x0d, 0xb0, 0x3e, 0xab,
    0x1e, 0x03, 0x1d, 0xda, 0x2f, 0xbe, 0x03, 0xd1, 0x79, 0x21, 0x70, 0xa0, 0xf3, 0x00, 0x9c, 0xee};

// GCM 标准测试向量（64 字节明文、96 bit IV、无 AAD）
const uint8_t kGcmKey[kKeySize] = {0xfe, 0xff, 0xe9, 0x92, 0x86, 0x65, 0x73, 0x1c,
                                   0x6d, 0x6a, 0x8f, 0x94, 0x67, 0x30, 0x83, 0x08};
const uint8_t kGcmIv[kIvSize] = {0xca, 0xfe, 0xba, 0xbe, 0xfa, 0xce, 0xdb, 0xad,
                                 0xde, 0xca, 0xf8, 0x88, 0x00, 0x00, 0x00, 0x00};
const uint8_t kGcmPlaintext[kMsgSize] = {
    0xd9, 0x31, 0x32, 0x25, 0xf8, 0x84, 0x06, 0xe5, 0xa5, 0x59, 0x09, 0xc5, 0xaf, 0xf5, 0x26, 0x9a,
    0x86, 0xa7, 0xa9, 0x53, 0x15, 0x34, 0xf7, 0xda, 0x2e, 0x4c, 0x30, 0x3d, 0x8a, 0x31, 0x8a, 0x72,
    0x1c, 0x3c, 0x0c, 0x95, 0x95, 0x68, 0x09, 0x53, 0x2f, 0xcf, 0x0e, 0x24, 0x49, 0xa6, 0xb5, 0x25,
    0xb1, 0x6a, 0xed, 0xf5, 0xaa, 0x0d, 0xe6, 0x57, 0xba, 0x63, 0x7b, 0x39, 0x1a, 0xaf, 0xd2, 0x55};
const uint8_t kGcmCiphertext[kMsgSize] = {
    0x42, 0x83, 0x1e, 0xc2, 0x21, 0x77, 0x74, 0x24, 0x4b, 0x72, 0x21, 0xb7, 0x84, 0xd0, 0xd4, 0x9c,
    0xe3, 0xaa, 0x21, 0x2f, 0x2c, 0x02, 0xa4, 0xe0, 0x35, 0xc1, 0x7e, 0x23, 0x29, 0xac, 0xa1, 0x2e,
    0x21, 0xd5, 0x14, 0xb2, 0x54, 0x66, 0x93, 0x1c, 0x7d, 0x8f, 0x6a, 0x5a, 0xac, 0x84, 0xaa, 0x05,
    0x1b, 0xa3, 0x0b, 0x39, 0x6a, 0x0a, 0xac, 0x97, 0x3d, 0x58, 0xe0, 0x91, 0x47, 0x3f, 0x59, 0x85};
const uint8_t kGcmTag[kTagSize] = {0x4d, 0x5c, 0x2a, 0xf3, 0x27, 0xcd, 0x64, 0xa6,
                                   0x2c, 0xf3, 0x5a, 0xbd, 0x2b, 0xa6, 0xfa, 0xb4};

// 统一使用 securec 的 memcpy_s，拷贝失败时记录用例失败。
void CopyBytes(void* dest, size_t destMax, const void* src, size_t count)
{
    if (memcpy_s(dest, destMax, src, count) != 0) {
        ADD_FAILURE() << "memcpy_s failed";
    }
}

struct CryptoTestBuffers {
    uint8_t key[kKeySize] = {};
    uint8_t input[kMsgSize] = {};
    uint8_t output[kMsgSize] = {};
    uint8_t iv[kIvSize] = {};
    uint32_t opConfig[kOpConfigWords] = {};
    uint8_t tag[kTagSize] = {};
    uint32_t out[1] = {0xFFFFFFFFu};

    CryptoTestBuffers()
    {
        CopyBytes(key, kKeySize, kCtrKey, kKeySize);
        CopyBytes(input, kMsgSize, kCtrPlaintext, kMsgSize);
        CopyBytes(iv, kIvSize, kCtrIv, kIvSize);
        FillOpConfig(opConfig, kVersionA2A3, kModeEncrypt, kAlgAesCtr128);
    }

    static void FillOpConfig(uint32_t (&cfg)[kOpConfigWords], uint32_t version, uint32_t mode, uint32_t algType,
                             uint32_t keyType = kKeyTypeRaw, uint32_t keyId = 0, uint32_t deviceId = 0)
    {
        cfg[0] = version;
        cfg[1] = mode;
        cfg[2] = algType;
        cfg[3] = keyType;
        cfg[4] = keyId;
        cfg[5] = deviceId;
    }
};

struct CryptoNodeSpec {
    DataType textDtype = DT_UINT8;
    std::vector<int64_t> inputShape = {static_cast<int64_t>(kMsgSize)};
    std::vector<int64_t> outputShape = {static_cast<int64_t>(kMsgSize)};
    std::vector<int64_t> keyShape = {static_cast<int64_t>(kKeySize)};
    std::vector<int64_t> ivShape = {static_cast<int64_t>(kIvSize)};
    std::vector<int64_t> opConfigShape = {static_cast<int64_t>(kOpConfigWords)};
    std::vector<int64_t> tagShape = {static_cast<int64_t>(kTagSize)};
    void* keyData = nullptr;
    void* inputData = nullptr;
    void* outputData = nullptr;
    void* ivData = nullptr;
    void* opConfigData = nullptr;
    void* tagData = nullptr;
    void* outData = nullptr;
};

CryptoNodeSpec MakeCryptoSpec(CryptoTestBuffers& buffers)
{
    CryptoNodeSpec spec;
    spec.keyData = buffers.key;
    spec.inputData = buffers.input;
    spec.outputData = buffers.output;
    spec.ivData = buffers.iv;
    spec.opConfigData = buffers.opConfig;
    spec.tagData = buffers.tag;
    spec.outData = buffers.out;
    return spec;
}

std::shared_ptr<NodeDef> CreateCryptoNodeDef(const CryptoNodeSpec& spec)
{
    auto node_def = CpuKernelUtils::CreateNodeDef();
    const std::vector<int64_t> statusShape = {1};
    NodeDefBuilder builder(node_def.get(), "Crypto", "Crypto");
    builder.Input({"key", DT_UINT8, spec.keyShape, spec.keyData})
        .Input({"inputText", spec.textDtype, spec.inputShape, spec.inputData})
        .Input({"outputText", spec.textDtype, spec.outputShape, spec.outputData})
        .Input({"iv", DT_UINT8, spec.ivShape, spec.ivData})
        .Input({"opConfig", DT_UINT32, spec.opConfigShape, spec.opConfigData})
        .Input({"tag", DT_UINT8, spec.tagShape, spec.tagData})
        .Output({"out", DT_UINT32, statusShape, spec.outData});
    return node_def;
}

void ExpectBytesEqual(uint8_t* actual, const uint8_t* expect, size_t size)
{
    std::vector<uint8_t> expected(expect, expect + size);
    EXPECT_TRUE((CompareResult<uint8_t>(actual, expected.data(), static_cast<uint64_t>(size))));
}

void PrepareGcmBuffers(CryptoTestBuffers& buffers, uint32_t mode)
{
    CopyBytes(buffers.key, kKeySize, kGcmKey, kKeySize);
    CopyBytes(buffers.iv, kIvSize, kGcmIv, kIvSize);
    CryptoTestBuffers::FillOpConfig(buffers.opConfig, kVersionA2A3, mode, kAlgAesGcm128);
    if (mode == kModeDecrypt) {
        CopyBytes(buffers.input, kMsgSize, kGcmCiphertext, kMsgSize);
        CopyBytes(buffers.tag, kTagSize, kGcmTag, kTagSize);
    } else {
        CopyBytes(buffers.input, kMsgSize, kGcmPlaintext, kMsgSize);
    }
}

constexpr int32_t kUdsMockFd = 200;

struct CryptoMockUds {
    int32_t socketRet = kUdsMockFd;
    int32_t socketCalls = 0;
    int32_t connectRet = 0;
    int32_t connectCalls = 0;
    int32_t closeCalls = 0;
    int32_t lastCloseFd = -1;
    int32_t writeCalls = 0;
    int32_t writeFailAt = -1;
    std::vector<uint8_t> written;
    int32_t readCalls = 0;
    int32_t readFailAt = -1;
    int32_t readFailErrno = EINVAL;
    size_t readChunk = 0;
    std::vector<uint8_t> readData;
    size_t readOffset = 0;
    bool autoBuildResp = false;
    uint32_t respRetCode = 0;
    std::vector<uint8_t> respKey;
};

CryptoMockUds g_udsMock;

aicpu::crypto::UdsReqMsgHead ParseWrittenReq()
{
    aicpu::crypto::UdsReqMsgHead req = {};
    const size_t reqSize = sizeof(aicpu::crypto::UdsReqMsgHead);
    if (g_udsMock.written.size() < sizeof(uint32_t) + reqSize) {
        return req;
    }
    CopyBytes(&req, sizeof(req), g_udsMock.written.data() + sizeof(uint32_t), reqSize);
    return req;
}

std::vector<uint8_t> BuildUdsRespFromWritten()
{
    aicpu::crypto::UdsReqMsgHead req = ParseWrittenReq();
    aicpu::crypto::UdsRespMsgHead resp = {};
    const uint32_t keyLen = static_cast<uint32_t>(g_udsMock.respKey.size());
    const uint32_t bodyLen = static_cast<uint32_t>(sizeof(aicpu::crypto::UdsRespMsgHead)) + keyLen;
    resp.version = req.version;
    resp.opCode = static_cast<uint32_t>(aicpu::crypto::KMS_PROXY_H2D_ENC_KEY_RSP);
    resp.bodyLen = bodyLen;
    resp.retCode = g_udsMock.respRetCode;
    resp.sessionId = req.sessionId;
    resp.deviceId = req.deviceId;
    resp.algId = req.algId;
    resp.count = 1;
    resp.keyId = req.keyId;
    resp.keyType = 0;
    resp.keyLen = keyLen;

    std::vector<uint8_t> stream(sizeof(uint32_t) + bodyLen);
    uint32_t networkLen = htonl(bodyLen);
    CopyBytes(stream.data(), stream.size(), &networkLen, sizeof(uint32_t));
    CopyBytes(stream.data() + sizeof(uint32_t), stream.size() - sizeof(uint32_t), &resp, sizeof(resp));
    if (keyLen > 0) {
        CopyBytes(stream.data() + sizeof(uint32_t) + sizeof(resp),
            stream.size() - sizeof(uint32_t) - sizeof(resp), g_udsMock.respKey.data(), keyLen);
    }
    return stream;
}

int32_t CryptoMockSocketFn(int32_t domain, int32_t type, int32_t protocol)
{
    (void)domain;
    (void)type;
    (void)protocol;
    ++g_udsMock.socketCalls;
    return g_udsMock.socketRet;
}

int32_t CryptoMockConnectFn(int32_t fd, const struct sockaddr *addr, socklen_t addrLen)
{
    (void)fd;
    (void)addr;
    (void)addrLen;
    ++g_udsMock.connectCalls;
    if (g_udsMock.connectRet == -1) {
        errno = ECONNREFUSED;
    }
    return g_udsMock.connectRet;
}

int32_t CryptoMockCloseFn(int32_t fd)
{
    ++g_udsMock.closeCalls;
    g_udsMock.lastCloseFd = fd;
    return 0;
}

ssize_t CryptoMockWriteFn(int32_t fd, const void *buf, size_t len)
{
    (void)fd;
    ++g_udsMock.writeCalls;
    if (g_udsMock.writeFailAt == g_udsMock.writeCalls) {
        errno = EPIPE;
        return -1;
    }
    const uint8_t *data = reinterpret_cast<const uint8_t *>(buf);
    g_udsMock.written.insert(g_udsMock.written.end(), data, data + len);
    return static_cast<ssize_t>(len);
}

ssize_t CryptoMockReadFn(int32_t fd, void *buf, size_t len)
{
    (void)fd;
    ++g_udsMock.readCalls;
    if (g_udsMock.readFailAt == g_udsMock.readCalls) {
        errno = g_udsMock.readFailErrno;
        return -1;
    }
    if (g_udsMock.autoBuildResp && g_udsMock.readOffset == 0 && g_udsMock.readData.empty()) {
        g_udsMock.readData = BuildUdsRespFromWritten();
    }
    if (g_udsMock.readOffset >= g_udsMock.readData.size()) {
        return 0;
    }
    size_t remain = g_udsMock.readData.size() - g_udsMock.readOffset;
    size_t copyLen = std::min(len, remain);
    if (g_udsMock.readChunk > 0 && copyLen > g_udsMock.readChunk) {
        copyLen = g_udsMock.readChunk;
    }
    CopyBytes(buf, len, g_udsMock.readData.data() + g_udsMock.readOffset, copyLen);
    g_udsMock.readOffset += copyLen;
    return static_cast<ssize_t>(copyLen);
}

void InstallUdsMockOps()
{
    aicpu::SocketOps ops = aicpu::DefaultSocketOps();
    ops.socketFn = CryptoMockSocketFn;
    ops.connectFn = CryptoMockConnectFn;
    ops.closeFn = CryptoMockCloseFn;
    ops.writeFn = CryptoMockWriteFn;
    ops.readFn = CryptoMockReadFn;
    aicpu::SetSocketOpsForTest(ops);
}

void PrepareLoadKeyBuffers(CryptoTestBuffers &buffers, uint32_t version, uint32_t algType)
{
    CryptoTestBuffers::FillOpConfig(buffers.opConfig, version, kModeLoadKey, algType);
}

void ExpectLoadKeyRequest(const CryptoTestBuffers &buffers, uint32_t version, uint32_t algType)
{
    const size_t reqSize = sizeof(aicpu::crypto::UdsReqMsgHead);
    ASSERT_EQ(g_udsMock.written.size(), sizeof(uint32_t) + reqSize);
    uint32_t lenField = 0;
    CopyBytes(&lenField, sizeof(lenField), g_udsMock.written.data(), sizeof(uint32_t));
    EXPECT_EQ(ntohl(lenField), static_cast<uint32_t>(reqSize));
    aicpu::crypto::UdsReqMsgHead req = ParseWrittenReq();
    EXPECT_EQ(req.version, version);
    EXPECT_EQ(req.opCode, static_cast<uint32_t>(aicpu::crypto::KMS_PROXY_H2D_ENC_KEY_REQ));
    EXPECT_EQ(req.bodyLen, static_cast<uint32_t>(reqSize));
    EXPECT_EQ(req.deviceId, buffers.opConfig[5]);
    EXPECT_EQ(req.algId, algType);
    EXPECT_EQ(req.count, 1U);
    EXPECT_EQ(req.keyId, buffers.opConfig[4]);
}
} // namespace

class TEST_CRYPTO_UT : public testing::Test {
protected:
    void SetUp() override
    {
        g_udsMock = CryptoMockUds();
        aicpu::ResetSocketOpsForTest();
    }

    void TearDown() override
    {
        aicpu::ResetSocketOpsForTest();
        g_udsMock = CryptoMockUds();
    }
};

TEST_F(TEST_CRYPTO_UT, CtrEncryptUint8A2A3Success)
{
    CryptoTestBuffers buffers;
    auto spec = MakeCryptoSpec(buffers);
    auto node_def = CreateCryptoNodeDef(spec);
    RUN_KERNEL(node_def, HOST, KERNEL_STATUS_OK);
    EXPECT_EQ(buffers.out[0], kCryptoSuccess);
    ExpectBytesEqual(buffers.output, kCtrCiphertext, kMsgSize);
}

TEST_F(TEST_CRYPTO_UT, CtrDecryptUint8A5Success)
{
    CryptoTestBuffers buffers;
    CopyBytes(buffers.input, kMsgSize, kCtrCiphertext, kMsgSize);
    CryptoTestBuffers::FillOpConfig(buffers.opConfig, kVersionA5, kModeDecrypt, kAlgAesCtr128);
    auto spec = MakeCryptoSpec(buffers);
    auto node_def = CreateCryptoNodeDef(spec);
    RUN_KERNEL(node_def, HOST, KERNEL_STATUS_OK);
    EXPECT_EQ(buffers.out[0], kCryptoSuccess);
    ExpectBytesEqual(buffers.output, kCtrPlaintext, kMsgSize);
}

TEST_F(TEST_CRYPTO_UT, GcmEncryptDoubleA2A3Success)
{
    CryptoTestBuffers buffers;
    PrepareGcmBuffers(buffers, kModeEncrypt);
    auto spec = MakeCryptoSpec(buffers);
    spec.textDtype = DT_DOUBLE;
    spec.inputShape = {static_cast<int64_t>(kMsgSize / sizeof(double))};
    spec.outputShape = {static_cast<int64_t>(kMsgSize / sizeof(double))};
    auto node_def = CreateCryptoNodeDef(spec);
    RUN_KERNEL(node_def, HOST, KERNEL_STATUS_OK);
    EXPECT_EQ(buffers.out[0], kCryptoSuccess);
    ExpectBytesEqual(buffers.output, kGcmCiphertext, kMsgSize);
    ExpectBytesEqual(buffers.tag, kGcmTag, kTagSize);
}

TEST_F(TEST_CRYPTO_UT, GcmDecryptInt32A5Success)
{
    CryptoTestBuffers buffers;
    PrepareGcmBuffers(buffers, kModeDecrypt);
    CryptoTestBuffers::FillOpConfig(buffers.opConfig, kVersionA5, kModeDecrypt, kAlgAesGcm128);
    auto spec = MakeCryptoSpec(buffers);
    spec.textDtype = DT_INT32;
    spec.inputShape = {static_cast<int64_t>(kMsgSize / sizeof(int32_t))};
    spec.outputShape = {static_cast<int64_t>(kMsgSize / sizeof(int32_t))};
    auto node_def = CreateCryptoNodeDef(spec);
    RUN_KERNEL(node_def, HOST, KERNEL_STATUS_OK);
    EXPECT_EQ(buffers.out[0], kCryptoSuccess);
    ExpectBytesEqual(buffers.output, kGcmPlaintext, kMsgSize);
}

TEST_F(TEST_CRYPTO_UT, GcmDecryptWrongTagInvalid)
{
    CryptoTestBuffers buffers;
    PrepareGcmBuffers(buffers, kModeDecrypt);
    buffers.tag[0] ^= 0x01;
    auto spec = MakeCryptoSpec(buffers);
    auto node_def = CreateCryptoNodeDef(spec);
    RUN_KERNEL(node_def, HOST, KERNEL_STATUS_PARAM_INVALID);
    EXPECT_EQ(buffers.out[0], kCryptoFailure);
}

TEST_F(TEST_CRYPTO_UT, OpConfigSizeInvalid)
{
    CryptoTestBuffers buffers;
    auto spec = MakeCryptoSpec(buffers);
    spec.opConfigShape = {5};
    auto node_def = CreateCryptoNodeDef(spec);
    RUN_KERNEL(node_def, HOST, KERNEL_STATUS_PARAM_INVALID);
    EXPECT_EQ(buffers.out[0], kCryptoFailure);
}

TEST_F(TEST_CRYPTO_UT, ModeInvalid)
{
    CryptoTestBuffers buffers;
    CryptoTestBuffers::FillOpConfig(buffers.opConfig, kVersionA2A3, 3, kAlgAesCtr128);
    auto spec = MakeCryptoSpec(buffers);
    auto node_def = CreateCryptoNodeDef(spec);
    RUN_KERNEL(node_def, HOST, KERNEL_STATUS_PARAM_INVALID);
    EXPECT_EQ(buffers.out[0], kCryptoFailure);
}

TEST_F(TEST_CRYPTO_UT, VersionInvalid)
{
    CryptoTestBuffers buffers;
    CryptoTestBuffers::FillOpConfig(buffers.opConfig, 3, kModeEncrypt, kAlgAesCtr128);
    auto spec = MakeCryptoSpec(buffers);
    auto node_def = CreateCryptoNodeDef(spec);
    RUN_KERNEL(node_def, HOST, KERNEL_STATUS_PARAM_INVALID);
    EXPECT_EQ(buffers.out[0], kCryptoFailure);
}

TEST_F(TEST_CRYPTO_UT, KeyTypeInvalid)
{
    CryptoTestBuffers buffers;
    CryptoTestBuffers::FillOpConfig(buffers.opConfig, kVersionA2A3, kModeEncrypt, kAlgAesCtr128, 2);
    auto spec = MakeCryptoSpec(buffers);
    auto node_def = CreateCryptoNodeDef(spec);
    RUN_KERNEL(node_def, HOST, KERNEL_STATUS_PARAM_INVALID);
    EXPECT_EQ(buffers.out[0], kCryptoFailure);
}

TEST_F(TEST_CRYPTO_UT, AlgTypeInvalid)
{
    CryptoTestBuffers buffers;
    CryptoTestBuffers::FillOpConfig(buffers.opConfig, kVersionA2A3, kModeEncrypt, 3);
    auto spec = MakeCryptoSpec(buffers);
    auto node_def = CreateCryptoNodeDef(spec);
    RUN_KERNEL(node_def, HOST, KERNEL_STATUS_PARAM_INVALID);
    EXPECT_EQ(buffers.out[0], kCryptoFailure);
}

TEST_F(TEST_CRYPTO_UT, KeyLenInvalid)
{
    CryptoTestBuffers buffers;
    auto spec = MakeCryptoSpec(buffers);
    spec.keyShape = {8};
    auto node_def = CreateCryptoNodeDef(spec);
    RUN_KERNEL(node_def, HOST, KERNEL_STATUS_PARAM_INVALID);
    EXPECT_EQ(buffers.out[0], kCryptoFailure);
}

TEST_F(TEST_CRYPTO_UT, IvTooShortInvalid)
{
    CryptoTestBuffers buffers;
    auto spec = MakeCryptoSpec(buffers);
    spec.ivShape = {12};
    auto node_def = CreateCryptoNodeDef(spec);
    RUN_KERNEL(node_def, HOST, KERNEL_STATUS_PARAM_INVALID);
    EXPECT_EQ(buffers.out[0], kCryptoFailure);
}

TEST_F(TEST_CRYPTO_UT, GcmTagTooShortInvalid)
{
    CryptoTestBuffers buffers;
    PrepareGcmBuffers(buffers, kModeEncrypt);
    auto spec = MakeCryptoSpec(buffers);
    spec.tagShape = {8};
    auto node_def = CreateCryptoNodeDef(spec);
    RUN_KERNEL(node_def, HOST, KERNEL_STATUS_PARAM_INVALID);
    EXPECT_EQ(buffers.out[0], kCryptoFailure);
}

TEST_F(TEST_CRYPTO_UT, GcmTagNullDataInvalid)
{
    CryptoTestBuffers buffers;
    PrepareGcmBuffers(buffers, kModeEncrypt);
    auto spec = MakeCryptoSpec(buffers);
    spec.tagData = nullptr;
    auto node_def = CreateCryptoNodeDef(spec);
    RUN_KERNEL(node_def, HOST, KERNEL_STATUS_PARAM_INVALID);
    EXPECT_EQ(buffers.out[0], kCryptoFailure);
}

TEST_F(TEST_CRYPTO_UT, KeyNullDataInvalid)
{
    CryptoTestBuffers buffers;
    auto spec = MakeCryptoSpec(buffers);
    spec.keyData = nullptr;
    auto node_def = CreateCryptoNodeDef(spec);
    RUN_KERNEL(node_def, HOST, KERNEL_STATUS_PARAM_INVALID);
    EXPECT_EQ(buffers.out[0], kCryptoFailure);
}

TEST_F(TEST_CRYPTO_UT, InputTextNullDataInvalid)
{
    CryptoTestBuffers buffers;
    auto spec = MakeCryptoSpec(buffers);
    spec.inputData = nullptr;
    auto node_def = CreateCryptoNodeDef(spec);
    RUN_KERNEL(node_def, HOST, KERNEL_STATUS_PARAM_INVALID);
    EXPECT_EQ(buffers.out[0], kCryptoFailure);
}

TEST_F(TEST_CRYPTO_UT, OutputTextNullDataInvalid)
{
    CryptoTestBuffers buffers;
    auto spec = MakeCryptoSpec(buffers);
    spec.outputData = nullptr;
    auto node_def = CreateCryptoNodeDef(spec);
    RUN_KERNEL(node_def, HOST, KERNEL_STATUS_PARAM_INVALID);
    EXPECT_EQ(buffers.out[0], kCryptoFailure);
}

TEST_F(TEST_CRYPTO_UT, IvNullDataInvalid)
{
    CryptoTestBuffers buffers;
    auto spec = MakeCryptoSpec(buffers);
    spec.ivData = nullptr;
    auto node_def = CreateCryptoNodeDef(spec);
    RUN_KERNEL(node_def, HOST, KERNEL_STATUS_PARAM_INVALID);
    EXPECT_EQ(buffers.out[0], kCryptoFailure);
}

TEST_F(TEST_CRYPTO_UT, OpConfigNullDataInvalid)
{
    CryptoTestBuffers buffers;
    auto spec = MakeCryptoSpec(buffers);
    spec.opConfigData = nullptr;
    auto node_def = CreateCryptoNodeDef(spec);
    RUN_KERNEL(node_def, HOST, KERNEL_STATUS_PARAM_INVALID);
    EXPECT_EQ(buffers.out[0], kCryptoFailure);
}

TEST_F(TEST_CRYPTO_UT, OutputTextSmallerThanInputTextInvalid)
{
    CryptoTestBuffers buffers;
    auto spec = MakeCryptoSpec(buffers);
    spec.outputShape = {32};
    auto node_def = CreateCryptoNodeDef(spec);
    RUN_KERNEL(node_def, HOST, KERNEL_STATUS_PARAM_INVALID);
    EXPECT_EQ(buffers.out[0], kCryptoFailure);
}

TEST_F(TEST_CRYPTO_UT, InputLenExceedsInt32RangeInvalid)
{
    CryptoTestBuffers buffers;
    auto spec = MakeCryptoSpec(buffers);
    spec.inputShape = {static_cast<int64_t>(0x80000000LL)};
    spec.outputShape = {static_cast<int64_t>(0x80000000LL)};
    auto node_def = CreateCryptoNodeDef(spec);
    RUN_KERNEL(node_def, HOST, KERNEL_STATUS_PARAM_INVALID);
    EXPECT_EQ(buffers.out[0], kCryptoFailure);
}

TEST_F(TEST_CRYPTO_UT, StatusOutputNullDataInvalid)
{
    CryptoTestBuffers buffers;
    auto spec = MakeCryptoSpec(buffers);
    spec.outData = nullptr;
    auto node_def = CreateCryptoNodeDef(spec);
    RUN_KERNEL(node_def, HOST, KERNEL_STATUS_PARAM_INVALID);
}

TEST_F(TEST_CRYPTO_UT, LoadKeyUdsSuccessCtrA2A3)
{
    CryptoTestBuffers buffers;
    PrepareLoadKeyBuffers(buffers, kVersionA2A3, kAlgAesCtr128);
    std::vector<uint8_t> expectedKey(kKeySize);
    for (size_t i = 0; i < kKeySize; ++i) {
        expectedKey[i] = static_cast<uint8_t>(0x90 + i);
    }
    g_udsMock.autoBuildResp = true;
    g_udsMock.respKey = expectedKey;
    InstallUdsMockOps();
    auto spec = MakeCryptoSpec(buffers);
    auto node_def = CreateCryptoNodeDef(spec);
    RUN_KERNEL(node_def, HOST, KERNEL_STATUS_OK);
    EXPECT_EQ(buffers.out[0], kCryptoSuccess);
    ExpectBytesEqual(buffers.key, expectedKey.data(), kKeySize);
    ExpectLoadKeyRequest(buffers, kVersionA2A3, kAlgAesCtr128);
    EXPECT_EQ(g_udsMock.socketCalls, 1);
    EXPECT_EQ(g_udsMock.connectCalls, 1);
    EXPECT_EQ(g_udsMock.closeCalls, 1);
    EXPECT_EQ(g_udsMock.lastCloseFd, kUdsMockFd);
}

TEST_F(TEST_CRYPTO_UT, LoadKeyUdsSuccessGcmA5ChunkedRead)
{
    CryptoTestBuffers buffers;
    PrepareLoadKeyBuffers(buffers, kVersionA5, kAlgAesGcm128);
    std::vector<uint8_t> expectedKey(kKeySize, 0x5A);
    g_udsMock.autoBuildResp = true;
    g_udsMock.respKey = expectedKey;
    g_udsMock.readChunk = 8;
    InstallUdsMockOps();
    auto spec = MakeCryptoSpec(buffers);
    auto node_def = CreateCryptoNodeDef(spec);
    RUN_KERNEL(node_def, HOST, KERNEL_STATUS_OK);
    EXPECT_EQ(buffers.out[0], kCryptoSuccess);
    ExpectBytesEqual(buffers.key, expectedKey.data(), kKeySize);
    ExpectLoadKeyRequest(buffers, kVersionA5, kAlgAesGcm128);
    // 4 字节长度首包 + 64 字节响应体按 8 字节分片读取。
    EXPECT_EQ(g_udsMock.readCalls, 9);
    EXPECT_EQ(g_udsMock.closeCalls, 1);
}

TEST_F(TEST_CRYPTO_UT, LoadKeyUdsFailurePeerConnectFailed)
{
    CryptoTestBuffers buffers;
    PrepareLoadKeyBuffers(buffers, kVersionA2A3, kAlgAesCtr128);
    g_udsMock.connectRet = -1;
    InstallUdsMockOps();
    auto spec = MakeCryptoSpec(buffers);
    auto node_def = CreateCryptoNodeDef(spec);
    RUN_KERNEL(node_def, HOST, KERNEL_STATUS_PARAM_INVALID);
    EXPECT_EQ(buffers.out[0], kCryptoFailure);
    EXPECT_EQ(g_udsMock.socketCalls, 1);
    EXPECT_EQ(g_udsMock.connectCalls, 1);
    EXPECT_EQ(g_udsMock.closeCalls, 1);
    EXPECT_EQ(g_udsMock.lastCloseFd, kUdsMockFd);
    ExpectBytesEqual(buffers.key, kCtrKey, kKeySize);
}

TEST_F(TEST_CRYPTO_UT, LoadKeyUdsFailureSocketCreateFailed)
{
    CryptoTestBuffers buffers;
    PrepareLoadKeyBuffers(buffers, kVersionA5, kAlgAesCtr128);
    g_udsMock.socketRet = -1;
    InstallUdsMockOps();
    auto spec = MakeCryptoSpec(buffers);
    auto node_def = CreateCryptoNodeDef(spec);
    RUN_KERNEL(node_def, HOST, KERNEL_STATUS_PARAM_INVALID);
    EXPECT_EQ(buffers.out[0], kCryptoFailure);
    EXPECT_EQ(g_udsMock.socketCalls, 1);
    EXPECT_EQ(g_udsMock.connectCalls, 0);
    EXPECT_EQ(g_udsMock.closeCalls, 0);
}

TEST_F(TEST_CRYPTO_UT, LoadKeyUdsFailureWriteError)
{
    CryptoTestBuffers buffers;
    PrepareLoadKeyBuffers(buffers, kVersionA2A3, kAlgAesCtr128);
    g_udsMock.autoBuildResp = true;
    g_udsMock.respKey.assign(kKeySize, 0x22);
    g_udsMock.writeFailAt = 1;
    InstallUdsMockOps();
    auto spec = MakeCryptoSpec(buffers);
    auto node_def = CreateCryptoNodeDef(spec);
    RUN_KERNEL(node_def, HOST, KERNEL_STATUS_PARAM_INVALID);
    EXPECT_EQ(buffers.out[0], kCryptoFailure);
    EXPECT_EQ(g_udsMock.readCalls, 0);
    EXPECT_EQ(g_udsMock.closeCalls, 1);
}

TEST_F(TEST_CRYPTO_UT, LoadKeyUdsFailureReadError)
{
    CryptoTestBuffers buffers;
    PrepareLoadKeyBuffers(buffers, kVersionA2A3, kAlgAesCtr128);
    g_udsMock.autoBuildResp = true;
    g_udsMock.respKey.assign(kKeySize, 0x33);
    g_udsMock.readFailAt = 1;
    InstallUdsMockOps();
    auto spec = MakeCryptoSpec(buffers);
    auto node_def = CreateCryptoNodeDef(spec);
    RUN_KERNEL(node_def, HOST, KERNEL_STATUS_PARAM_INVALID);
    EXPECT_EQ(buffers.out[0], kCryptoFailure);
    EXPECT_EQ(g_udsMock.writeCalls, 2);
    EXPECT_EQ(g_udsMock.closeCalls, 1);
}

TEST_F(TEST_CRYPTO_UT, LoadKeyUdsFailureRespRetCodeNonZero)
{
    CryptoTestBuffers buffers;
    PrepareLoadKeyBuffers(buffers, kVersionA5, kAlgAesGcm128);
    g_udsMock.autoBuildResp = true;
    g_udsMock.respKey.assign(kKeySize, 0x44);
    g_udsMock.respRetCode = 300007U;
    InstallUdsMockOps();
    auto spec = MakeCryptoSpec(buffers);
    auto node_def = CreateCryptoNodeDef(spec);
    RUN_KERNEL(node_def, HOST, KERNEL_STATUS_PARAM_INVALID);
    EXPECT_EQ(buffers.out[0], kCryptoFailure);
    EXPECT_EQ(g_udsMock.closeCalls, 1);
    ExpectBytesEqual(buffers.key, kCtrKey, kKeySize);
}
