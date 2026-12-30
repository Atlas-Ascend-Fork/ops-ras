# ObfuscationSetup

## 产品支持情况

| 产品 | 是否支持 |
| :--- | :---: |
| <term>Ascend 960PR&960DT系列产品</term> | 待确认 |
| <term>Ascend 950PR&950DT系列产品</term> | × |
| <term>Atlas A3系列产品</term> | × |
| <term>Atlas A2系列产品</term> | √ |
| <term>Atlas 200I/500 A2推理产品</term> | × |
| <term>Atlas推理系列产品</term> | √ |
| <term>Atlas训练系列产品</term> | × |

> - 上表与仓内 [aclnnObfuscationSetup](docs/aclnnObfuscationSetup.md)、[aclnnObfuscationSetupV2](docs/aclnnObfuscationSetupV2.md) 的产品支持度保持一致；这两个文档未涉及 Ascend 960PR&960DT系列产品，该项待确认。

## 功能说明

- 算子功能：完成 PMCC（Privacy&Model Confidential Computing）模型混淆引擎的资源初始化与释放，硬件单元为 AI CPU。
  - 资源初始化（`cmd` 为 1 或 2）：与混淆引擎 CA 建立 unix socket 连接，向 CA/TA 下发 setup 配置（数据类型、隐藏层维度、tp rank、模型/数据混淆因子 id、线程数、精度模式、混淆系数），并将 socket 连接符写入输出 `fd`。
  - 资源释放（`cmd` 为 16）：关闭输入 `fd_to_close` 指定的 socket 连接符。
- 计算流程：
  1. 校验输入张量、`cmd` 属性与张量数据指针；`cmd == 16` 时直接关闭 `fd_to_close` 并返回。
  2. 读取 `tp_rank`，调用 `socket/connect` 依次尝试 `/home/HwHiAiUser/kms_proxy/pmcc_obf_socket`、`/tmp/pmcc_obf_socket` 建立连接。
  3. 把 setup 配置序列化为「4 字节消息类型 + 4 字节配置长度 + 配置体」发送给对端，再读回对端返回的长度与状态码，状态码非 0 视为失败。
- 实现归属：开源仓 `ops-ras` 的 AI CPU 实现位于 [op_kernel_aicpu](op_kernel_aicpu/)，是否进入内置包由 `cmake/config/aicpu_builtin_package_manifest.cmake` 中的 `obfuscation_setup=ON` 开关逐算子控制；未列入清单时运行期继续使用 canndev 内置实现。本次迁移不新增 `op_graph` 与 `op_host`（infershape）实现；canndev 源码与 CANN 安装包中均没有本算子的图模式算子原型（proto），因此本 PR **不提供图模式调用**，仅支持 aclnn 通路。

## 参数说明

| 参数名 | 输入/输出 | 描述 | 数据类型 | 数据格式 |
| :--- | :--- | :--- | :--- | :--- |
| fd_to_close | 输入 | 待关闭的 socket 连接符；`cmd` 为 16 时填写初始化返回的 fd，否则填 0。 | INT32 | ND |
| data_type | 输入 | Tensor 数据类型编号，取值范围 {0, 1, 2, 27}，分别表示 FLOAT、FLOAT16、INT8、BF16；仅在 `cmd` 为 1 或 2 时有效，否则填 0。 | INT32 | ND |
| hidden_size | 输入 | 隐藏层维度，取值范围 [1, 10000]；仅在 `cmd` 为 1 或 2 时有效，否则填 0。 | INT32 | ND |
| tp_rank | 输入 | TP rank，取值范围 [0, 1024]；仅在 `cmd` 为 1 或 2 时有效，否则填 0。 | INT32 | ND |
| model_obf_seed_id | 输入 | 模型混淆因子 id，用于 TA 从 TEE KMC 查询模型混淆因子；仅在 `cmd` 为 1 或 2 时有效，否则填 0。 | INT32 | ND |
| data_obf_seed_id | 输入 | 数据混淆因子 id，用于 TA 从 TEE KMC 查询数据混淆因子；仅在 `cmd` 为 1 或 2 时有效，否则填 0。 | INT32 | ND |
| fd | 输出 | 资源初始化返回的 socket 连接符，shape 为 [1]，不支持空 Tensor。 | INT32 | ND |

算子还携带以下属性，AI CPU 算子信息库不记录属性，故不在 opdef 中声明：

- `cmd`：setup 指令编号，取值 {1, 2, 16}。1 为普通模式资源初始化，2 为高精度模式资源初始化，16 为资源释放。
- `thread_num`：CA/TA 进行混淆处理使用的线程数，取值 {1, 2, 3, 4, 5, 6}，仅 `cmd` 为 1 或 2 时有效，否则填 0。
- `obf_coefficient`：混淆系数，取值范围 (0.0, 1.0]，仅 `cmd` 为 1 或 2 时有效，否则填 0.0；参与计算 `dim = ceil(hidden_size * obf_coefficient)` 后下发给引擎。

## 约束说明

- 运行依赖 NPU 卡内 localhost 上的 PMCC 混淆引擎对端服务：算子会依次连接 `/home/HwHiAiUser/kms_proxy/pmcc_obf_socket` 与 `/tmp/pmcc_obf_socket`，对端未就绪时算子返回内部错误。
- 本算子所有输入输出张量均为 `INT32`、`ND` 格式，且不做数据类型分发；输出 `fd` 的 shape 固定为 [1]。开源仓未提供 infershape / op_graph 实现；CANN 与 canndev 均无本算子的图模式算子原型，因此不支持图模式调用。
- `cmd` 为 1/2 成功返回的 socket 连接符需再以 `cmd = 16` 调用一次本算子释放，否则连接符泄漏。
- 开源仓仅提供 AI CPU 实现，是否进入内置包由 `cmake/config/aicpu_builtin_package_manifest.cmake` 的 `obfuscation_setup=ON` 开关控制；未开启时继续使用 canndev 内置实现。

## 调用说明

| 调用方式 | 样例代码 | 说明 |
| :--- | :--- | :--- |
| aclnn API | - | 通过 [aclnnObfuscationSetup](docs/aclnnObfuscationSetup.md)、[aclnnObfuscationSetupV2](docs/aclnnObfuscationSetupV2.md) 调用，仓内暂未提供 aclnn 样例代码。 |
| GE图模式 | - | 不支持。CANN 与 canndev 均未提供本算子的图模式算子原型（`REG_OP`），本 PR 不提供图模式样例；如需图模式，需另行补充 `op_graph/*_proto.h` 与 infershape 实现。 |
| PyTorch API | - | 不涉及。 |

## 自定义包安装

- 本算子没有 tiling 目标，按 `cmake/package.cmake` 的既有约定（与 ops-nn / ops-math / ops-transformer 一致），自定义包不会打包 `libcust_opmaster_rt2.0.so`。
- CANN 安装脚本把该库作为必选共享库校验，因此 AICPU-only 自定义包需要加 `--force` 跳过共享库校验后安装：
  `./<package>.run --quiet --nox11 --install-path=<CANN 安装路径> --force`

## 参考资源

无
