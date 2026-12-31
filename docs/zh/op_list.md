# 算子列表

> 说明：
>
> - **算子目录**：目录名为算子名小写下划线形式，每个目录承载该算子所有交付件，包括代码实现、examples、文档等，目录介绍参见[项目目录](./install/dir_structure.md)。
>
> - **算子执行硬件单元**：大部分算子运行在AI Core，少部分算子运行在AI CPU。默认情况下，项目中提到的算子一般指AI Core算子。关于AI Core和AI CPU详细介绍参见《[Ascend C算子开发](https://hiascend.com/document/redirect/CannCommunityOpdevAscendC)》中“概念原理和术语 > 硬件架构与数据处理原理”。
> - **算子接口列表**：为方便调用算子，CANN提供一套C API执行算子，一般以aclnn为前缀，全量接口参见[aclnn列表](op_api_list.md)。
> - **V版本演进说明**：部分算子存在多个V版本，使用时选择最高V版本即可（高版本算子已兼容低版本算子的所有能力）。

项目提供的所有算子分类和算子列表如下：

<table><thead>
  <tr>
    <th rowspan="2">算子分类</th>
    <th rowspan="2">算子目录</th>
    <th colspan="2">算子实现</th>
    <th>aclnn调用</th>
    <th>图模式调用</th>
    <th rowspan="2">算子执行硬件单元</th>
    <th rowspan="2">说明</th>
  </tr>
  <tr>
    <th>op_kernel</th>
    <th>op_host</th>
    <th>op_api</th>
    <th>op_graph</th>
  </tr></thead>
<tbody>
  <tr>
    <td>可靠性</td>
    <td><a href="../../reliability/matmul_abft_verify">matmul_abft_verify</a></td>
    <td>√</td>
    <td>√</td>
    <td>√</td>
    <td>-</td>
    <td>AI Core</td>
    <td>基于V-ABFT对预先计算的矩阵乘结果进行容错检测。</td>
  </tr>
  <tr>
    <td>可靠性</td>
    <td><a href="../../reliability/crypto">crypto</a></td>
    <td>√</td>
    <td>√</td>
    <td>√</td>
    <td>-</td>
    <td>AI CPU</td>
    <td>调用AI CPU加解密算子，按输入参数执行。</td>
  </tr>
  <tr>
    <td>可靠性</td>
    <td><a href="../../reliability/obfuscation_setup">obfuscation_setup</a></td>
    <td>√</td>
    <td>√</td>
    <td>√</td>
    <td>-</td>
    <td>AI CPU</td>
    <td>完成模型混淆引擎的资源初始化和释放。</td>
  </tr>
  <tr>
    <td>可靠性</td>
    <td><a href="../../reliability/obfuscation_calculate">obfuscation_calculate</a></td>
    <td>√</td>
    <td>√</td>
    <td>√</td>
    <td>-</td>
    <td>AI CPU</td>
    <td>将张量发送至模型混淆引擎进行混淆处理。</td>
  </tr>
</tbody>
</table>

> - **AI CPU 算子实现归属**：算子的 AI CPU 实现位于其目录下的 `op_kernel_aicpu/`，是否进入内置包由 `cmake/config/aicpu_builtin_package_manifest.cmake` 逐算子控制；未列入清单时继续使用 canndev 内置实现。在 CANN 与 canndev 中均无图模式算子原型的算子不提供图模式调用，`op_graph` 列保持“-”。
