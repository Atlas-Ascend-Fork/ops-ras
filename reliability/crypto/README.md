# Crypto

## 产品支持情况

| 产品 | 是否支持 |
| :--- | :---: |
| <term>Ascend 960PR&960DT系列产品</term> | 待确认 |
| <term>Ascend 950PR&950DT系列产品</term> | × |
| <term>Atlas A3系列产品</term> | √ |
| <term>Atlas A2系列产品</term> | √ |
| <term>Atlas 200I/500 A2推理产品</term> | × |
| <term>Atlas推理系列产品</term> | × |
| <term>Atlas训练系列产品</term> | × |

> - 上表与仓内 [aclnnCrypto](docs/aclnnCrypto.md) 的产品支持度保持一致；该文档未涉及 Ascend 960PR&960DT系列产品，该项待确认。

## 功能说明

- 算子功能：分为读秘钥与加解密两部分，硬件单元为 AI CPU。
  - 读秘钥（`opConfig.mode = 0`）：通过 UDS 向 KMS-proxy 按 `key_id`、`alg_type`、`device_id` 请求密钥，并写入输入张量 `key`。
  - 加解密（`opConfig.mode = 1` 加密、`2` 解密）：使用 `key` 中的 128 位密钥，按 `opConfig.alg_type` 选择 AES_CTR_128 或 AES_GCM_128 对 `inputText` 做加解密，结果写入输入/输出张量 `outputText`，AES_GCM_128 的认证标签写入 `tag`。
- 计算流程：
  1. 校验状态输出 `out`、`opConfig`（长度必须为 24 字节，取值必须在支持范围内）、`key`；`mode` 不为 0 时继续校验 `inputText`、`outputText`（容量不小于 `inputText`）、`iv`（不小于 16 字节）以及 AES_GCM_128 所需的 `tag`（不小于 16 字节）。
  2. 校验算法相关参数：密钥长度为 16，`inputText` 字节数不超过 INT32 上限，AES_GCM_128 且非读秘钥时 `tag` 必须非空。
  3. `mode = 0` 时建立 unix socket 连接 /home/HwHiAiUser/kms_proxy/kmsproxy_uds_socket，发送「请求头 + 算法参数」并解析响应头与密钥体，回写 `key`；否则按 `version`（1 为 A2/A3、2 为 A5）与 `alg_type` 分发到 AES_CTR_128 / AES_GCM_128 加解密。
  4. 全过程失败时 `out[0]` 保持为 10006（`CRYPTO_FAILURE`），成功时置 0。
- 实现归属：开源仓 `ops-ras` 的 AI CPU 实现位于 [op_kernel_aicpu](op_kernel_aicpu/)，是否进入内置包由 `cmake/config/aicpu_builtin_package_manifest.cmake` 中的 `crypto=ON` 开关逐算子控制；未列入清单时运行期继续使用 canndev 内置实现。本次迁移不新增 `op_graph` 与 `op_host`（infershape）实现；canndev 源码与 CANN 安装包中均没有本算子的图模式算子原型（proto），因此本 PR **不提供图模式调用**，仅支持 aclnn 通路。

## 参数说明

| 参数名 | 输入/输出 | 描述 | 数据类型 | 数据格式 |
| :--- | :--- | :--- | :--- | :--- |
| key | 输入 | 加解密使用的密钥，字节数必须为 16；`mode = 0` 时作为密钥写入目标。不支持空 Tensor。 | UINT8 | ND |
| inputText | 输入 | 加解密输入的明文或密文，与 `outputText` 字节数一致；`mode = 0` 时可为空。 | UINT8、INT8、INT16、INT32、INT64、FLOAT、FLOAT16、BFLOAT16、DOUBLE | ND |
| outputText | 输入/输出 | 加解密输出的密文或明文，写回该张量所在缓冲区，字节数不小于 `inputText`；`mode = 0` 时可为空。 | 同 inputText | ND |
| iv | 输入 | 加解密使用的初始向量，字节数不小于 16（AES_GCM_128 使用前 12 字节作为 nonce）；`mode = 0` 时可为空。 | UINT8 | ND |
| opConfig | 输入 | 算子参数设置，结构为 `{version, mode, alg_type, key_type, key_id, device_id}`，共 6 个元素（24 字节）。不支持空 Tensor。 | UINT32 | ND |
| tag | 输入/输出 | 加解密使用的认证标签，`alg_type = 2`（AES_GCM_128）且 `mode` 为 1 或 2 时不能为空且字节数不小于 16；`mode = 0` 或 `alg_type = 1`（AES_CTR_128）时可为空且不被使用。 | UINT8 | ND |
| aad | 输入/输出 | 辅助信息，当前仅支持空 Tensor，算子不读取该参数。 | UINT8 | ND |
| out | 输出 | 状态码，0 表示成功，10006 表示入参非法或加解密失败。shape 为 (1)，不支持空 Tensor。 | UINT32 | ND |

`opConfig` 各字段取值与含义：

- `version`：算子版本，取值 {1, 2}，1 表示支持 A2/A3 的版本，2 表示支持 A5 的版本。
- `mode`：工作模式，取值 {0, 1, 2}，0 表示读取密钥，1 表示加密，2 表示解密。
- `alg_type`：算法类型，取值 {1, 2}，1 表示 AES_CTR_128，2 表示 AES_GCM_128。
- `key_type`：密钥类型，当前仅支持 1，表示密钥保存在 `key` 指向的张量内。
- `key_id`：密钥 id，取值范围 [0, UINT32_MAX]，仅在 `mode = 0` 时用于向 KMS-proxy 请求密钥。
- `device_id`：设备 id，取值范围 [0, 63]，仅在 `mode = 0` 时用于向 KMS-proxy 请求密钥。

## 约束说明

- 读密钥依赖 NPU 卡内 localhost 上的 KMS-proxy 对端服务：算子通过 unix socket 连接 /home/HwHiAiUser/kms_proxy/kmsproxy_uds_socket，对端未就绪时算子返回失败（`out[0] = 10006`）。加解密（`mode` 为 1 或 2）且 `key_type = 1` 时不访问该服务。
- `opConfig` 长度必须等于 24 字节（`sizeof(OpConfig)`），否则算子直接返回失败；`key_type` 当前仅支持 1，`key` 字节数必须为 16，`iv` 字节数不小于 16，AES_GCM_128 的 `tag` 字节数不小于 16。
- `outputText` 以输入张量形式传入并由算子原地写入，`inputText` 与 `outputText` 必须同时提供且 `outputText` 字节数不小于 `inputText`；`inputText` 字节数不得超过 INT32 上限。
- 本算子所有张量均为 ND 格式，不做数据格式转换；`inputText` / `outputText` 的 dtype 只影响张量元素计数，加解密按字节数处理。
- 开源仓未提供 infershape / op_graph 实现；canndev 源码与 CANN 安装包中都没有本算子的图模式算子原型，因此不支持图模式调用，只支持 aclnn API；AI CPU 实现依赖 OpenSSL libcrypto 与 securec。
- 开源仓仅提供 AI CPU 实现，是否进入内置包由 `cmake/config/aicpu_builtin_package_manifest.cmake` 的 `crypto=ON` 开关控制；未开启时继续使用 canndev 内置实现。

## 编译依赖

- AI CPU 实现使用 OpenSSL 的 `EVP_*` 与 `RAND_bytes`，依赖通过 `cmake/modules/Findcrypto.cmake` 解析（`find_package(crypto MODULE)`，与仓内其它依赖一致）。解析分两步：device 侧（aarch64 交叉编译）先尝试 opensdk 自带 CMake 包导出的 `crypto_static` / `crypto` 目标（canndev 侧就是把它链进 `libcpu_kernels.so`），拿不到再按文件查找 `openssl/evp.h` 与 libcrypto；本仓最终把 libcrypto 链进 `libras_aicpu_kernels.so`。
- 可显式指定 OpenSSL 位置：`-DCRYPTO_ROOT=<openssl 安装前缀>`（或环境变量 `RAS_CRYPTO_ROOT`），也可直接给 `-DCRYPTO_INCLUDE_DIR` / `-DCRYPTO_STATIC_LIBRARY` / `-DCRYPTO_SHARED_LIBRARY`。优先使用静态库 `libcrypto.a`；显式给出 `CRYPTO_ROOT` / `RAS_CRYPTO_ROOT` 时跳过 opensdk 阶段。
- device 侧（aarch64 交叉编译）只在上述显式路径与 CANN/opensdk 路径中查找，不回落系统默认路径，避免把 host 的 libcrypto 链进 device 侧 `.so`；两步都找不到时只打印 WARNING 并跳过 crypto 的 device 构建（不注册 op_def、不生成 kernel 对象、不登记额外链接库），其余算子的 AICPU 构建与打包不受影响。要让 crypto 进入包，device 侧必须提供 opensdk 的 crypto，或 aarch64 的 libcrypto 与头文件。
- `find_path` / `find_library` 结果会缓存，device 构建与 host UT 请使用不同的 build 目录。
- host UT（`tests/ut/op_kernel_aicpu`）未解析到 OpenSSL 时，会把 crypto 的 kernel 源与用例从 UT 目标中剔除并打印提示，其余算子的 UT 不受影响。
- 当前 `cmake/config/aicpu_builtin_package_manifest.cmake` 未打开 `crypto`；自定义包（`ENABLE_CUSTOM`）不受清单限制，但同样需要 crypto 依赖可解析，否则按上一条跳过（此时自定义包内不含 crypto）。

## 调用说明

| 调用方式 | 样例代码 | 说明 |
| :--- | :--- | :--- |
| aclnn API | - | 通过 [aclnnCrypto](docs/aclnnCrypto.md) 调用，仓内暂未提供 aclnn 样例代码。 |
| GE图模式 | - | 不支持。CANN 与 canndev 均未提供本算子的图模式算子原型（`REG_OP`），本 PR 不提供图模式样例；如需图模式，需另行补充 `op_graph/*_proto.h` 与 infershape 实现。 |
| PyTorch API | - | 不涉及。 |

## 自定义包安装

- 本算子没有 tiling 目标，按 `cmake/package.cmake` 的既有约定（与 ops-nn / ops-math / ops-transformer 一致），自定义包不会打包 `libcust_opmaster_rt2.0.so`。
- CANN 安装脚本把该库作为必选共享库校验，因此 AICPU-only 自定义包需要加 `--force` 跳过共享库校验后安装：
  `./<package>.run --quiet --nox11 --install-path=<CANN 安装路径> --force`

## 参考资源

- [aclnnCrypto](docs/aclnnCrypto.md)
