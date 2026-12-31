# ObfuscationCalculate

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

> - 上表与仓内 [aclnnObfuscationCalculate](docs/aclnnObfuscationCalculate.md)、[aclnnObfuscationCalculateV2](docs/aclnnObfuscationCalculateV2.md) 的产品支持度保持一致；这两个文档未涉及 Ascend 960PR&960DT系列产品，该项待确认。

## 功能说明

- 算子功能：将输入张量 `x` 发送至 PMCC（Privacy&Model Confidential Computing，模型混淆计算）混淆引擎，由引擎 CA 调用 TA 完成张量混淆，返回 shape 与 `x` 一致的混淆结果张量 `y`，硬件单元为 AI CPU。
- 计算流程：
  1. 校验输入输出张量与属性：`fd`、`x`、`param`、`y` 非空，`cmd`、`obf_coefficient` 属性存在，`obf_coefficient` 取值在 (0.0, 1.0]，`x` 的 dtype 属于 FLOAT、FLOAT16、BFLOAT16、INT8，`param` 不小于 0。
  2. 按 `ceil(param * obf_coefficient)` 计算每列参与混淆的元素数 `obfColumnLen`。
  3. `obf_coefficient` 为 1.0 时整张量作为待混淆数据；否则按列从 `x` 中抽取每列前 `obfColumnLen` 个元素拼接待混淆数据。
  4. 通过输入 `fd` 指定的 unix socket 连接，把待混淆数据按「4 字节消息类型（固定为 2）+ 4 字节 msgTotalSize」报文头和「4 字节 cmd + 4 字节 columnLen + 4 字节 inputDataBytes」消息头序列化后，按最大 40MB 分片发送给引擎；每片发送后依次读回长度、CA 状态码、返回数据长度与返回数据，状态码非 0 或长度越界即失败。
  5. 读回的混淆数据写回 `y`：整张量模式下直接拷贝；按列模式下写回每列前 `obfColumnLen` 个元素，每列其余元素沿用 `x` 中的原值。
- 实现归属：开源仓 `ops-ras` 的 AI CPU 实现位于 [op_kernel_aicpu](op_kernel_aicpu/)，是否进入内置包由 `cmake/config/aicpu_builtin_package_manifest.cmake` 中的 `obfuscation_calculate=ON` 开关逐算子控制；未列入清单时运行期继续使用 canndev 内置实现。本次迁移不新增 `op_graph` 与 `op_host`（infershape）实现；canndev 源码与 CANN 安装包中均没有本算子的图模式算子原型（proto），因此本 PR **不提供图模式调用**，仅支持 aclnn 通路。

## 参数说明

| 参数名 | 输入/输出 | 描述 | 数据类型 | 数据格式 |
| :--- | :--- | :--- | :--- | :--- |
| fd | 输入 | unix socket 连接符，由 ObfuscationSetup 资源初始化返回，shape 为 [1]。 | INT32 | ND |
| x | 输入 | 待混淆处理的张量，不支持空 Tensor。 | FLOAT、FLOAT16、BFLOAT16、INT8 | ND |
| param | 输入 | 列长度参数，表示每列元素个数，取值不小于 0；列切分要求元素总数可被该值整除。 | INT32 | ND |
| y | 输出 | 混淆处理后的张量，shape 与数据类型同 `x`，不支持空 Tensor。 | FLOAT、FLOAT16、BFLOAT16、INT8 | ND |

算子还携带以下属性，AI CPU 算子信息库不记录属性，故不在 opdef 中声明：

- `cmd`：混淆指令编号，当前版本仅支持 1。
- `obf_coefficient`：混淆系数，取值范围 (0.0, 1.0]，表示每列中参与混淆的元素比例；取 1.0 时整张量参与混淆。

## 约束说明

- 运行依赖 NPU 卡内 localhost 上的 PMCC 混淆引擎对端服务：`ObfuscationSetup` 会依次连接 `/home/HwHiAiUser/kms_proxy/pmcc_obf_socket` 与 `/tmp/pmcc_obf_socket`，对端未就绪时 `ObfuscationSetup` 建连失败，`ObfuscationCalculate` 的 socket 收发也会失败并返回内部错误。
- 该算子需与 `ObfuscationSetup` 配套使用：先调用 `ObfuscationSetup` 完成资源初始化并获取连接符 `fd`，再多次调用 `ObfuscationCalculate` 处理张量，最后以 `cmd = 16` 调用 `ObfuscationSetup` 释放连接符。
- `x` 与 `y` 必须同时提供，且 `y` 的数据字节数不小于 `x`；`param` 必须满足数据字节数可被其整除且元素总数可被其整除，否则算子返回参数非法。
- 本算子所有张量均为 ND 格式，不做数据类型分发；`x` / `y` 的 dtype 仅用于确定元素字节数，数据按字节处理。
- 开源仓未提供 infershape / op_graph 实现；CANN 与 canndev 均无本算子的图模式算子原型，因此不支持图模式调用，只支持 aclnn API。
- 开源仓仅提供 AI CPU 实现，是否进入内置包由 `cmake/config/aicpu_builtin_package_manifest.cmake` 的 `obfuscation_calculate=ON` 开关控制；未开启时继续使用 canndev 内置实现。

## 调用说明

| 调用方式 | 样例代码 | 说明 |
| :--- | :--- | :--- |
| aclnn API | - | 通过 [aclnnObfuscationCalculate](docs/aclnnObfuscationCalculate.md)、[aclnnObfuscationCalculateV2](docs/aclnnObfuscationCalculateV2.md) 调用，仓内暂未提供 aclnn 样例代码。 |
| GE图模式 | - | 不支持。CANN 与 canndev 均未提供本算子的图模式算子原型（`REG_OP`），本 PR 不提供图模式样例；如需图模式，需另行补充 `op_graph/*_proto.h` 与 infershape 实现。 |
| PyTorch API | - | 不涉及。 |

## 自定义包安装

- 本算子没有 tiling 目标，按 `cmake/package.cmake` 的既有约定（与 ops-nn / ops-math / ops-transformer 一致），自定义包不会打包 `libcust_opmaster_rt2.0.so`。
- CANN 安装脚本把该库作为必选共享库校验，因此 AICPU-only 自定义包需要加 `--force` 跳过共享库校验后安装：
  `./<package>.run --quiet --nox11 --install-path=<CANN 安装路径> --force`

## 参考资源

- [aclnnObfuscationCalculate](docs/aclnnObfuscationCalculate.md)
- [aclnnObfuscationCalculateV2](docs/aclnnObfuscationCalculateV2.md)
