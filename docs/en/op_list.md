# Operator List

<!-- md-trans-meta sourceCommit=unknown translatedAt=2026-12-16T12:53:50.868Z pushedAt=2026-12-17T06:47:53.059Z nl=2 -->

> Description:
>
> - **Operator directory**: The directory name is the lowercase underscore form of the operator name. Each directory contains all deliverables of the operator, including code implementation, examples, and documents. For details about the directory, see [Project Directory](./install/dir_structure.md).
>
> - **Operator execution hardware unit**: Most operators run on AI Core, and a few run on AI CPU. By default, operators mentioned in the project refer to AI Core operators. For details about AI Core and AI CPU, see "Concepts, Principles, and Terms > Hardware Architecture and Data Processing Principles" in [*Ascend C Operator Development*](https://hiascend.com/en/document/redirect/CannCommunityOpdevAscendC).
> - **Operator API list**: To facilitate operator calls, CANN provides a set of C APIs for executing operators, generally prefixed with aclnn. For the full list of APIs, see [aclnn List](op_api_list.md).
> - **V version evolution description**: Some operators have multiple V versions. Use the highest V version (a higher version is compatible with all capabilities of lower versions).

All operator categories and operators provided by the project are as follows:

<table><thead>
  <tr>
    <th rowspan="2">Operator Category</th>
    <th rowspan="2">Operator Directory</th>
    <th colspan="2">Operator Implementation</th>
    <th>aclnn Call</th>
    <th>Graph Mode Call</th>
    <th rowspan="2">Operator Execution Hardware Unit</th>
    <th rowspan="2">Description</th>
  </tr>
  <tr>
    <th>op_kernel</th>
    <th>op_host</th>
    <th>op_api</th>
    <th>op_graph</th>
  </tr></thead>
<tbody>
  <tr>
    <td>Reliability</td>
    <td><a href="../../reliability/matmul_abft_verify">matmul_abft_verify</a></td>
    <td>√</td>
    <td>√</td>
    <td>√</td>
    <td>-</td>
    <td>AI Core</td>
    <td>Performs fault-tolerant detection on precomputed matrix multiplication results based on V-ABFT.</td>
  </tr>
</tbody>
</table>
