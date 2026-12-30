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
 * \file obfuscation_socket_util.h
 * \brief ObfuscationSetup / ObfuscationCalculate 共用的 unix socket 通道工具
 *
 * 源实现是独立的 obfuscation_socket_util.cc。该文件名不匹配 *_aicpu.cpp 的收集规则，
 * 且两个算子共用一份时会把同一组符号重复链进同一个 libras_aicpu_kernels.so，
 * 因此这里改为 header-only 内联实现；通信与错误处理逻辑与源侧保持一致。
 *
 * 为便于 UT 注入 socket 系统调用桩，这里提供 SocketOps 函数指针表以及
 * GetSocketOps / DefaultSocketOps / SetSocketOpsForTest / ResetSocketOpsForTest。
 * 默认表项全部转发真实系统调用，默认路径行为、错误码与日志与源侧逐行等价。
 */

#ifndef OPS_RAS_COMMON_AICPU_OBFUSCATION_SOCKET_UTIL_H
#define OPS_RAS_COMMON_AICPU_OBFUSCATION_SOCKET_UTIL_H

#include <arpa/inet.h>
#include <fcntl.h>
#include <netinet/in.h>
#include <netinet/tcp.h>
#include <sys/socket.h>
#include <sys/un.h>
#include <unistd.h>

#include <cerrno>
#include <cstddef>
#include <cstdint>
#include <cstring>
#include <string>
#include <vector>

#include "log.h"

namespace aicpu {

static const uint32_t OBF_SOCKET_USLEEP_TIME = 1000;
static const int32_t OBF_SOCKET_ERROR = -1;
static const uint32_t OBF_ERRNO_BUF_SIZE = 128;
static const char *const OBF_SOCKET_PATH = "/tmp/pmcc_obf_socket";
static const char *const OBF_SOCKET_PATH_V2 = "/home/HwHiAiUser/kms_proxy/pmcc_obf_socket";

// socket 系统调用函数指针表。默认实现直接调用真实系统调用；UT 可通过
// SetSocketOpsForTest 替换并通过 ResetSocketOpsForTest 复位。
struct SocketOps {
    int32_t (*socketFn)(int32_t domain, int32_t type, int32_t protocol);
    int32_t (*connectFn)(int32_t fd, const struct sockaddr *addr, socklen_t addrLen);
    int32_t (*fcntlFn)(int32_t fd, int32_t cmd, int32_t arg);
    ssize_t (*sendFn)(int32_t fd, const void *buf, size_t len, int32_t flags);
    ssize_t (*recvFn)(int32_t fd, void *buf, size_t len, int32_t flags);
    int32_t (*usleepFn)(uint32_t usec);
    int32_t (*closeFn)(int32_t fd);
    ssize_t (*writeFn)(int32_t fd, const void *buf, size_t len);
    ssize_t (*readFn)(int32_t fd, void *buf, size_t len);
};

namespace socket_util_detail {

inline int32_t RealSocket(int32_t domain, int32_t type, int32_t protocol)
{
    return static_cast<int32_t>(::socket(domain, type, protocol));
}

inline int32_t RealConnect(int32_t fd, const struct sockaddr *addr, socklen_t addrLen)
{
    return static_cast<int32_t>(::connect(fd, addr, addrLen));
}

inline int32_t RealFcntl(int32_t fd, int32_t cmd, int32_t arg)
{
    return ::fcntl(fd, cmd, arg);
}

inline ssize_t RealSend(int32_t fd, const void *buf, size_t len, int32_t flags)
{
    return ::send(fd, buf, len, flags);
}

inline ssize_t RealRecv(int32_t fd, void *buf, size_t len, int32_t flags)
{
    return ::recv(fd, buf, len, flags);
}

inline int32_t RealUsleep(uint32_t usec)
{
    return static_cast<int32_t>(::usleep(static_cast<useconds_t>(usec)));
}

inline int32_t RealClose(int32_t fd)
{
    return static_cast<int32_t>(::close(fd));
}

inline ssize_t RealWrite(int32_t fd, const void *buf, size_t len)
{
    return ::write(fd, buf, len);
}

inline ssize_t RealRead(int32_t fd, void *buf, size_t len)
{
    return ::read(fd, buf, len);
}

// strerror 非可重入，多线程下结果不可预期；改用 strerror_r，并兼容 GNU / XSI 两种签名。
inline const char *ErrnoToStr(int32_t errNum, char *buf, size_t bufLen)
{
    if (buf == nullptr || bufLen == 0) {
        return "";
    }
    buf[0] = '\0';
#if defined(_GNU_SOURCE) && defined(__GLIBC__)
    return strerror_r(errNum, buf, bufLen);
#else
    if (strerror_r(errNum, buf, bufLen) != 0) {
        return "unknown error";
    }
    return buf;
#endif
}

} // namespace socket_util_detail

inline SocketOps DefaultSocketOps()
{
    SocketOps ops = {};
    ops.socketFn = &socket_util_detail::RealSocket;
    ops.connectFn = &socket_util_detail::RealConnect;
    ops.fcntlFn = &socket_util_detail::RealFcntl;
    ops.sendFn = &socket_util_detail::RealSend;
    ops.recvFn = &socket_util_detail::RealRecv;
    ops.usleepFn = &socket_util_detail::RealUsleep;
    ops.closeFn = &socket_util_detail::RealClose;
    ops.writeFn = &socket_util_detail::RealWrite;
    ops.readFn = &socket_util_detail::RealRead;
    return ops;
}

inline SocketOps &MutableSocketOps()
{
    static SocketOps ops = DefaultSocketOps();
    return ops;
}

inline const SocketOps &GetSocketOps()
{
    return MutableSocketOps();
}

inline void SetSocketOpsForTest(const SocketOps &ops)
{
    MutableSocketOps() = ops;
}

inline void ResetSocketOpsForTest()
{
    MutableSocketOps() = DefaultSocketOps();
}

class Socket {
public:
    static int32_t InitClient(int32_t &sock)
    {
        const SocketOps &ops = GetSocketOps();
        struct sockaddr_un addr = {};
        if ((sock = ops.socketFn(AF_UNIX, SOCK_STREAM, 0)) == -1) {
            KERNEL_LOG_ERROR("[ObfuscationSetUpKernel] Socket creation error");
            return OBF_SOCKET_ERROR;
        }

        addr.sun_family = AF_UNIX;
        std::vector<std::string> socketPaths = {OBF_SOCKET_PATH_V2, OBF_SOCKET_PATH};
        for (const auto &path : socketPaths) {
            path.copy(addr.sun_path, sizeof(addr.sun_path) - 1);
            addr.sun_path[path.size()] = '\0';
            if (ops.connectFn(sock, reinterpret_cast<struct sockaddr *>(&addr), sizeof(addr)) != -1) {
                return 0;
            }
        }
        KERNEL_LOG_ERROR("[ObfuscationSetUpKernel] Socket creation error");
        return OBF_SOCKET_ERROR;
    }

    static int32_t NonBlocking(int32_t fd)
    {
        const SocketOps &ops = GetSocketOps();
        int32_t flags = ops.fcntlFn(fd, F_GETFL, 0);
        if (flags == OBF_SOCKET_ERROR) {
            KERNEL_LOG_ERROR("[ObfuscationCalculateKernel] Call fcntl F_GETFL error.");
            return OBF_SOCKET_ERROR;
        }
        if (ops.fcntlFn(fd, F_SETFL, flags | O_NONBLOCK) == -1) {
            KERNEL_LOG_ERROR("[ObfuscationCalculateKernel] Call fcntl F_SETFL error.");
            return OBF_SOCKET_ERROR;
        }
        return 0;
    }

    static int32_t SendData(int32_t fd, unsigned char *buf, uint64_t len)
    {
        if (Socket::NonBlocking(fd) == OBF_SOCKET_ERROR) {
            KERNEL_LOG_ERROR("[ObfuscationCalculateKernel] Failed to set socket to non-blocking mode.");
            return OBF_SOCKET_ERROR;
        }
        const SocketOps &ops = GetSocketOps();
        ssize_t actSendLen;
        uint64_t tmpSendLen = 0;
        while (tmpSendLen < len) {
            actSendLen = ops.sendFn(fd, buf + tmpSendLen, len - tmpSendLen, 0);
            if (actSendLen < 0) {
                if (errno == EAGAIN || errno == EWOULDBLOCK) {
                    char errBuf[OBF_ERRNO_BUF_SIZE] = {0};
                    KERNEL_LOG_WARN("[ObfuscationCalculateKernel] send data errno is %s.",
                                    socket_util_detail::ErrnoToStr(errno, errBuf, sizeof(errBuf)));
                    (void)ops.usleepFn(OBF_SOCKET_USLEEP_TIME);
                    continue;
                }
                KERNEL_LOG_ERROR("[ObfuscationCalculateKernel] net_send error.");
                return OBF_SOCKET_ERROR;
            } else if (actSendLen == 0) {
                KERNEL_LOG_ERROR("[ObfuscationCalculateKernel] Connection closed by peer.");
                return OBF_SOCKET_ERROR;
            }
            tmpSendLen += static_cast<uint64_t>(actSendLen);
        }
        return 0;
    }

    static int32_t RecvData(int32_t fd, unsigned char *buf, uint64_t len)
    {
        const SocketOps &ops = GetSocketOps();
        ssize_t nread;
        uint64_t tmpReadLen = 0;
        uint64_t remainReadLen = len;
        uint64_t minSize = 0;
        while (remainReadLen > minSize) {
            nread = ops.recvFn(fd, buf + tmpReadLen, len - tmpReadLen, 0);
            if (nread == 0) {
                KERNEL_LOG_ERROR("[ObfuscationCalculateKernel] Socket shut down.");
                return OBF_SOCKET_ERROR;
            }
            if (nread < 0) {
                if (EINTR == errno || EAGAIN == errno) {
                    continue;
                } else {
                    char errBuf[OBF_ERRNO_BUF_SIZE] = {0};
                    KERNEL_LOG_ERROR("[ObfuscationCalculateKernel] [%s] socket error.",
                                     socket_util_detail::ErrnoToStr(errno, errBuf, sizeof(errBuf)));
                    return OBF_SOCKET_ERROR;
                }
            }
            tmpReadLen += static_cast<uint64_t>(nread);
            remainReadLen -= static_cast<uint64_t>(nread);
        }
        return 0;
    }
};

} // namespace aicpu

#endif // OPS_RAS_COMMON_AICPU_OBFUSCATION_SOCKET_UTIL_H
