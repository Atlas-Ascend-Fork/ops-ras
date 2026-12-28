# AI Core Operator Development Guide

<!-- md-trans-meta sourceCommit=unknown translatedAt=2026-12-16T12:51:46.819Z pushedAt=2026-12-17T06:47:53.035Z nl=2 -->

> **Note:**
>
> 1. For details about the basic concepts involved in operator development, such as Tiling, Kernel, and Ascend C APIs, refer to [*Ascend C Operator Development*](https://hiascend.com/en/document/redirect/CannCommunityOpdevAscendC).
> 2. AI Core operators are developed using the Ascend C language and run on AI Core hardware units. AI CPU operators are developed using the C++ language and run on AI CPU hardware units. To contribute AI CPU operators, refer to [AI CPU Operator Development Guide](./aicpu_develop_guide.md).
> 3. For operators contributed based on the [Ascend/samples](https://gitee.com/ascend/samples/tree/master) repository, refer to [Appendix > Operator Project Migration](#operator-project-migration) to migrate existing operators to this project.

This development guide uses the `AddExample` operator as an example to introduce the new operator development process and the deliverables involved. For the complete sample code, see the `examples` directory of the project.

1. [Project Creation](#project-creation): Before developing an operator, complete environment deployment and create the operator directory to facilitate subsequent operator compilation and deployment.
2. [Operator Definition](#operator-definition): Determine the operator function and prototype definition.

3. [Tiling Implementation](#tiling-implementation): Implement the operator Tiling function on the host side.

4. [Kernel Implementation](#kernel-implementation): Implement the operator kernel function on the device side.

5. [aclnn Adaptation](#aclnn-adaptation): For custom operators, the aclnn API call is recommended, and binary release must be completed in advance. **If the operator is called in graph mode**, refer to [Graph Mode Adaptation Guide](./graph_develop_guide.md).

6. [Build and Deployment](#build-and-deployment): Complete the build and installation of the custom operator through the project build script.

7. [Operator Verification](#operator-verification): Verify the custom operator function through common operator call methods.

## Project Creation

**1. Environment Deployment**

Before developing an operator, refer to [Environment Deployment](../install/quick_install.md) to complete basic environment setup.

**2. Directory Creation**

Directory creation is an important step in operator development. It provides a unified directory structure and file organization for subsequent code writing, compilation, and debugging.

Use `build.sh` to quickly create the operator directory. Go to the project root directory and run the following command:

```bash
# Create the specified operator directory, for example, bash build.sh --genop=examples/add_example
# ${op_class} indicates the operator type, such as the reliability type.
# ${op_name} indicates the lowercase underscore form of the operator name. For example, the `AddExample` operator corresponds to add_example.
bash build.sh --genop=${op_class}/${op_name}
```

After the command is executed successfully, the following prompt information is displayed:

```bash
Create the initial directory for ${op_name} under ${op_class} success
```

After creation, the directory structure is as follows:

```text
${op_name}                              # Replace with the lowercase underscore form of the actual operator name
├── examples                            # Operator call examples
│   ├── test_aclnn_${op_name}.cpp       # aclnn call example of the operator
├── op_host                             # Host-side implementation
│   ├── ${op_name}_def.cpp              # Operator information library, defining basic operator information such as name, input/output, and data type
│   ├── ${op_name}_infershape.cpp       # InferShape implementation, implementing operator shape inference to derive the output shape at runtime
│   ├── ${op_name}_tiling.cpp           # Tiling implementation, dividing tensors into multiple small blocks and performing parallel computation by data type
│   └── CMakeLists.txt                  # Host-side cmakelist file
└── op_kernel                           # Device-side Kernel implementation
│   ├── ${op_name}_tiling_key.h         # Tilingkey file, defining the key of the Tiling strategy to identify different division methods
│   ├── ${op_name}_tiling_data.h        # Tilingdata file, storing configuration data related to the Tiling strategy, such as block size and parallelism
│   ├── ${op_name}.cpp                  # Kernel entry file, containing the main function and scheduling logic
│   └── ${op_name}.h                    # Kernel implementation file, defining the Kernel header file, including function declarations, structure definitions, and logic implementation
├── tests                               # UT implementation
│   ├── ut                              # tiling/kernel/aclnn UT implementation
└── CMakeLists.txt                      # Operator cmakelist entry
```

After creating the operator project using the preceding command, to manually delete the newly created operator project, also delete the newly added add_subdirectory(${op_class}) in the CMakeLists.txt in the same directory as the operator project.

## Operator Definition

Operator definition requires two deliverables: `README.md` and `${op_name}_def.cpp`

**Deliverable 1: README.md**

Before developing an operator, determine the function and computation logic of the target operator.

Using the custom `AddExample` operator description as an example, refer to [AddExample Operator Description](../../../examples/add_example/README_en.md).

**Deliverable 2: ${op_name}_def.cpp**

Operator information library.

Using the custom `AddExample` operator description as an example, refer to [AddExample Operator Information Library](../../../examples/add_example/op_host/add_example_def.cpp).

## Tiling Implementation

### Tiling Introduction

Because the internal storage space of the AI Core in the NPU is limited, the entire tensor data cannot be loaded into the computation unit for processing at once. Therefore, the input tensor must be split into multiple small blocks (Tiles) and computed block by block. This process is called Tiling.

The algorithm that guides data splitting is called the Tiling policy or Tiling algorithm. It determines how to split the input data into multiple computation blocks and guides the Kernel on how to allocate memory and schedule computation tasks. Information is transferred between Tiling and Kernel through the `TilingData` structure.

### Code Implementation

Tiling requires three deliverables: `${op_name}_tiling.cpp`, `${op_name}_tiling_key.h`, and `${op_name}_tiling_data.h`

**Deliverable 1: ${op_name}_tiling.cpp**

Main splitting logic of Tiling.

To view the detailed implementation, refer to [add_example_tiling.cpp](../../../examples/add_example/op_host/add_example_tiling.cpp).

```CPP
// ${op_name}_tiling.cpp
// 1. Tiling needs to obtain runtime environment information, including the available core count and UB (Unified Buffer) size, and pass the obtained information to CompileInfo. The automatically generated aclnn does not call this function and directly returns ge::GRAPH_SUCCESS.
static ge::graphStatus TilingParse(gert::TilingParseContext* context)
{
    return ge::GRAPH_SUCCESS;
    // If the aclnn API is written manually, complete the parse function by following the steps below.
    // // 1.1 Obtain environment information.
    // auto compileInfo = context->GetCompiledInfo<CompileInfo>();
    // OP_CHECK_NULL_WITH_CONTEXT(context, compileInfo);
    // auto platformInfo = context->GetPlatformInfo();
    // auto ascendcPlatform = platform_ascendc::PlatformAscendC(platformInfo);
    // // 1.2 Obtain the available core count.
    // compileInfo->totalCoreNum = ascendcPlatform.GetCoreNumAiv();
    // // 1.3 Obtain the UB size.
    // uint64_t ubSizePlatForm;
    // ascendcPlatform.GetCoreMemSize(platform_ascendc::CoreMemType::UB, ubSizePlatForm);
    // compileInfo->ubSize = static_cast<int64_t>(ubSizePlatForm);
    // ...
    // return ge::GRAPH_SUCCESS;
}

// 2. Main entry of Tiling computation.
static ge::graphStatus TilingFunc(gert::TilingContext* context){
    // 2.1 Obtain platform information.
    uint64_t ubSize;
    int64_t coreNum;
    OP_CHECK_IF(
        GetPlatformInfo(context, ubSize, coreNum) != ge::GRAPH_SUCCESS, OP_LOGE(context, "GetPlatformInfo error"),
        return ge::GRAPH_FAILED);

    // 2.2 Obtain input information.
    // Obtain the shape information of the input tensor.
    auto inputX = context->GetInputShape(0);
    OP_CHECK_NULL_WITH_CONTEXT(context, inputX);

    // If the input shape is a scalar, convert it to {1}. Otherwise, keep the original shape unchanged.
    auto inputShapeX = EnsureNotScalar(inputX->GetStorageShape());

    // Obtain the description information of the input tensor.
    auto inputDesc = context->GetInputDesc(0);
    OP_CHECK_NULL_WITH_CONTEXT(context, inputDesc);

    // Obtain the data type.
    dataType = inputDesc->GetDataType();

    // 2.3 Compute Tiling parameters (design them manually according to the operator function).
    ...

    // 2.4 Set TilingData information.
    ${op_name}TilingData* tiling = context->GetTilingData<${op_name}TilingData>();
    OP_CHECK_NULL_WITH_CONTEXT(context, tiling);
    OP_CHECK_IF(
        memset_s(tiling, sizeof(${op_name}TilingData), 0, sizeof(${op_name}TilingData)) != EOK,
        OP_LOGE(context, "set tiling data error"), return ge::GRAPH_FAILED);
    tiling->totalLength = totalIdx;
    tiling->tileNum = TILE_NUM;

    // 2.5 Set WorkspaceSize (optional).
    size_t* currentWorkspace = context->GetWorkspaceSizes(1);
    OP_CHECK_NULL_WITH_CONTEXT(context, currentWorkspace);
    currentWorkspace[0] = WS_SYS_SIZE;
}

// 3. Tiling registration entry.
IMPL_OP_OPTILING(${op_name}).Tiling(TilingFunc).TilingParse<CompileInfo>(TilingParse);
```

**Deliverable 2: ${op_name}_tiling_key.h**

TilingKey is a method of distinguishing kernel code within an operator to differentiate different implementations. The kernel side can use TilingKey to select different algorithm logic.

To view the detailed implementation, refer to [add_example_tiling_key.h](../../../examples/add_example/op_kernel/add_example_tiling_key.h).

```CPP
// ${op_name}_tiling_key.h
ASCENDC_TPL_ARGS_DECL(
    ${op_name},
    ASCENDC_TPL_UINT_DECL(schMode, 1, ASCENDC_TPL_UI_LIST, ELEMENTWISE_TPL_SCH_MODE_0, ELEMENTWISE_TPL_SCH_MODE_1));

ASCENDC_TPL_SEL(ASCENDC_TPL_ARGS_SEL(
    ASCENDC_TPL_UINT_SEL(schMode, ASCENDC_TPL_UI_LIST, ELEMENTWISE_TPL_SCH_MODE_0, ELEMENTWISE_TPL_SCH_MODE_1)));
```

**Deliverable 3: ${op_name}_tiling_data.h**

Parameters related to the splitting algorithm, such as the total data size and the number of data blocks per core, are stored through a structure.

To view the detailed implementation, refer to [add_example_tiling_data.h](../../../examples/add_example/op_kernel/add_example_tiling_data.h).

```CPP
// ${op_name}_tiling_data.h
struct ${op_name}TilingData {
    int64_t totalLength;
    int64_t tileNum;
};
```

To implement complex parameter combinations for branch selection (involving multiple TilingKey scenarios), refer to "Operator Implementation > Engineering Operator Development > Host-side Tiling Implementation > Tiling Template Programming" in [*Ascend C Operator Development*](https://hiascend.com/en/document/redirect/CannCommunityOpdevAscendC).

## Kernel Implementation

### Kernel Introduction

Kernel is the core part of operator execution on the NPU. It is responsible for loading, computing, and storing tensor data, and is the final carrier of operator function implementation. The Kernel implementation must work closely with the Tiling policy, and perform memory allocation and computation scheduling according to the `TilingData` and `TilingKey` information provided by Tiling.

Kernel implementation includes the following steps. The entire process is connected through the `Process` function to implement the complete operator process.

```mermaid
graph LR
    H([Kernel Function Definition]) -->A([Define Kernel Class])
    A -->B([Initialization Function<br>Init])
    B -->C([Main Processing Function<br>Process])
    subgraph C [Main Processing Function Process]
        D([Data Copy-in<br>CopyIn]) -->E([Computation<br>Compute]) -->F([Data Copy-out<br>CopyOut])
    end
    F -->G([Kernel Execution Complete])
```

### Code Implementation

Kernel requires two deliverables: `${op_name}.cpp` and `${op_name}.h`

> Note:
>
> 1. ```${op_name}.cpp``` is the kernel entry function and can only be placed in the `${op_name}/op_kernel` directory.
> 2. The ```${op_name}.h``` file can be placed in the corresponding directory according to different SoCs or templates, for example, `${op_name}/op_kernel/arch22`, `${op_name}/op_kernel/arch35`, or `${op_name}/op_kernel/impl`.

**Deliverable 1: ${op_name}.cpp**

The kernel entry file, which contains the main function and scheduling logic.

To view the detailed implementation, refer to [add_example.cpp](../../../examples/add_example/op_kernel/add_example.cpp).

```CPP
// 1. Kernel function definition.
// schMode is a template parameter used to support computation paths of different data types (such as float and int32).
// __global__ __aicore__ indicates that this function is a global function and can be executed on the AI Core.
template <uint32_t schMode>
__global__ __aicore__ void add_example(GM_ADDR x, GM_ADDR y, GM_ADDR z, GM_ADDR workspace, GM_ADDR tiling){
    ....
    // Tiling registration entry.
    REGISTER_TILING_DEFAULT(AddExampleTilingData);

    // Obtain TilingData through a macro.
    GET_TILING_DATA_WITH_STRUCT(AddExampleTilingData, tilingData, tiling);

    // Instantiate the Kernel object according to TilingKey and complete the computation.
    if constexpr (schMode == static_cast<uint32_t>(AddExampleTilingKey::TILING_KEY_EXAMPLE_FLOAT)) { // The float data type takes this branch.
        NsAddExample::AddExample<float> op;     // Obtain the operator Kernel instance.
        op.Init(x, y, z, &tilingData);          // Initialize the operator Kernel instance.
        op.Process();                           // Execute the operator Kernel instance.
    }
    ....
}
```

**Deliverable 2: ${op_name}.h**

Defines the kernel header file, which contains function declarations, structure definitions, and logic implementation.

To view the detailed implementation, refer to [add_example.h](../../../examples/add_example/op_kernel/add_example.h).

```C++
// 2. Define the Kernel class.
template <typename T>
class AddExample
{
public:
    // Default constructor. __aicore__ indicates that this function runs on the AI Core.
    __aicore__ inline AddExample(){};
    // Initialization function, used to set input/output addresses and compute Tiling split information.
    __aicore__ inline void Init(GM_ADDR x, GM_ADDR y, GM_ADDR z, const AddExampleTilingData* tilingData);
    // Main processing function, executing data copy and computation.
    __aicore__ inline void Process();

private:
    // Function for copying data from GM to LM.
    __aicore__ inline void CopyIn(int32_t progress);
    // Function for copying data from LM to GM.
    __aicore__ inline void CopyOut(int32_t progress);
    // Function for executing computation. datalength indicates the length of the data currently processed.
    __aicore__ inline void Compute(const int32_t dataLength);

private:
    // Pipeline object, used to manage the data flow (the pipeline of copy and computation).
    TPipe pipe_;
    // Input queue X, copied from GM to LM. BUFFER_NUM indicates the buffer quantity. Double buffering is enabled to achieve pipeline parallelism, and the value is 2.
    TQue<QuePosition::VECIN, BUFFER_NUM> inputQueueX_;
    // Input queue Y, copied from GM to LM. BUFFER_NUM indicates the buffer quantity. Double buffering is enabled to achieve pipeline parallelism, and the value is 2.
    TQue<QuePosition::VECIN, BUFFER_NUM> inputQueueY_;
    // Output queue Z, copied from LM to GM. BUFFER_NUM indicates the buffer quantity. Double buffering is enabled here to achieve pipeline parallelism, and the value is 2.
    TQue<QuePosition::VECOUT, BUFFER_NUM> outputQueueZ_;

    // GM address of input X.
    GlobalTensor<T> inputGMX_;
    // GM address of input Y.
    GlobalTensor<T> inputGMY_;
    // GM address of input Z.
    GlobalTensor<T> outputGMZ_;

    // Total data length.
    int64_t blockLength_ = 0;
    // Number of blocks into which each block is divided.
    int64_t tileNum_ = 0;
    // Data length processed by each tile.
    int64_t tileLength_ = 0;
    ...
};

// 3. Initialization function Init.
template <typename T>
__aicore__ inline void AddExample<T>::Init(GM_ADDR x, GM_ADDR y, GM_ADDR z, const AddExampleTilingData* tilingData)
{
    // 3.1 Initialize member variables.
    blockLength_ = tilingData->totalLength / AscendC::GetBlockNum();
    ...
    // 3.2 Initialize GM addresses.
    inputGMX.SetGlobalBuffer((__gm__ T*)x + blockLength_ * AscendC::GetBlockIdx(), blockLength_);
    ...
    // 3.3 Initialize queue lengths.
    pipe.InitBuffer(inputQueueX, BUFFER_NUM, tileLength_ * sizeof(T));
    ...
}

// 4. Main processing function Process.
template <typename T>
__aicore__ inline void AddExample<T>::Process()
{
    // Compute the number of data processing loops for the current core.
    int32_t loopCount = tileNum_ * BUFFER_NUM;
    for (int32_t i = 0; i < loopCount; i++) {
        CopyIn(i);              // Data copy-in.
        Compute(i);             // Computation.
        CopyOut(i);             // Data copy-out.
    }
}
...
```

## aclnn Adaptation

After operator development and compilation are complete, the aclnn API (a set of C-based APIs) is automatically generated. The aclnn API can be called directly in an application to call the operator.

To implement this call method, generate the binary package corresponding to the operator in advance and configure the binary compilation json file.

Take the `AddExample` operator as an example. In the `scripts/kernel/binary_config` directory, register the NPU model and implementation mode of the operator in [ascendc_config.json](../../../scripts/kernel/binary_config/ascendc_config.json). The example is as follows. Enter the actual name and compute_units.

```json
{"name":"AddExample", "compute_units": ["${soc_version}"], "auto_sync":true, "impl_mode" : "high_performance"}
```

## Build and Deployment

After operator development is complete, build the operator project to generate the custom operator installation package \*\.run. Perform the following operations:

1. **Prepare the environment.**

    Refer to [Project Creation](#project-creation) to complete the basic environment setup. Check whether the operator development deliverables are complete and located in the corresponding operator classification directory.

2. **Compile the custom operator package.**

    Take the `AddExample` operator as an example. Assume that the development deliverables are in the `examples` directory. For the complete code, see the [add_example](../../../examples/add_example) directory.

    > Note: Compilation depends on third-party open-source software. In online scenarios, it is downloaded automatically. In offline compilation scenarios, install it manually. For details, refer to [Offline Compilation](../install/compile.md#offline-compilation).

    ```bash
    # Compile the specified operator, for example, --ops=add_example
    bash build.sh --pkg --soc=${soc_version} --vendor_name=${vendor_name} --ops=${op_list}
    ```

    If the following information is displayed, the compilation is successful:

    ```bash
    Self-extractable archive "cann-ops-ras-${vendor_name}_linux-${arch}.run" successfully created.
    ```

3. **Install the custom operator package.**

    ```bash
    # Install the run package
    ./build_out/cann-ops-ras-${vendor_name}_linux-${arch}.run
    ```

    The custom operator package is installed in the `${ASCEND_HOME_PATH}/opp/vendors` path. `${ASCEND_HOME_PATH}` indicates the CANN software installation directory, which can be configured in environment variables in advance.

4. **(Optional) Uninstall the custom operator package.**

    After the custom operator package is installed, `uninstall.sh` is generated in the `${ASCEND_HOME_PATH}/opp/vendors/${vendor_name}_ras/scripts` directory. Use this script to uninstall the custom operator package. The command is as follows:

    ```bash
    bash ${ASCEND_HOME_PATH}/opp/vendors/${vendor_name}_ras/scripts/uninstall.sh
    ```

## Operator Verification

Before verifying the operator, ensure that the environment variable has been configured. The command is as follows:

```bash
export LD_LIBRARY_PATH=${ASCEND_HOME_PATH}/opp/vendors/${vendor_name}_ras/op_api/lib:${LD_LIBRARY_PATH}
```

- **UT Verification**

  During operator development, quick verification can be performed through UT verification (such as Tiling). For details of the implementation, refer to [Tiling UT](../../../examples/add_example/tests/ut/op_host/test_add_example_tiling.cpp).

- **aclnn Call Verification**

  After the developed operator is compiled and deployed, verify its function through the aclnn method. For details, refer to [Operator Call Method](../invocation/op_invocation.md).

## Appendix

### Operator Project Migration

Because the [Ascend/samples](https://gitee.com/ascend/samples/tree/master) project differs from this project (refer to [Project Creation](#project-creation)), the operator implementation deliverables and their quantities are different. Refer to the following table to migrate the operator samples in the `operator` directory.

<table border="1">
  <tr>
    <th>Ascend/samples</th>
    <th>This project</th>
    <th>Migration method</th>
    <th>Code example</th>
  </tr>
  <tr>
    <td rowspan="4">op_host/{op_name}.cpp</td>
    <td>op_host/{op_name}_def.cpp</td>
    <td>Separate the operator prototype description part from the original op_host/{op_name}.cpp.</td>
    <td><a href="#op_host/{op_name}_def.cpp">op_host/{op_name}_def.cpp</a>
    </td>
  </tr>
  <tr>
    <td>op_host/{op_name}_infershape.cpp</td>
    <td>(Optional) Separate the shape inference part from the original op_host/{op_name}.cpp.</td>
    <td><a href="#op_host/{op_name}_infershape.cpp">op_host/{op_name}_infershape.cpp</a>
    </td>
  </tr>
  <tr>
    <td>op_host/{op_name}_tiling.cpp</td>
    <td>Retain only TilingFunc in the original op_host/{op_name}.cpp.</td>
    <td><a href="#op_host/{op_name}_tiling.cpp">op_host/{op_name}_tiling.cpp</a></td>
  </tr>
  <tr>
    <td>op_graph/{op_name}_graph_infer.cpp</td>
    <td>(Optional) Separate the type inference part from the original op_host/{op_name}.cpp.</td>
    <td><a href="#op_graph/{op_name}_graph_infer.cpp">op_graph/{op_name}_graph_infer.cpp</a></td>
  </tr>
  <tr>
    <td>op_host/{op_name}_tiling.h</td>
    <td>op_kernel/{op_name}_tiling_data.h</td>
    <td>Change the macro-defined Tiling structure definition in the original op_host directory to a standard C++ definition.</td>
    <td><a href="#op_kernel/{op_name}_tiling_data.h">op_kernel/{op_name}_tiling_data.h</a></td>
  </tr>
  <tr>
    <td rowspan="2">op_kernel/{op_name}.cpp</td>
    <td>op_kernel/{op_name}.h</td>
    <td>Retain the implemented operator class definition part of the Kernel implementation in the original op_host/{op_name}.cpp.</td>
    <td><a href="#op_kernel/{op_name}.h">op_kernel/{op_name}.h</a></td>
  </tr>
  <tr>
    <td>op_kernel/{op_name}.cpp</td>
    <td>Migrate the kernel function of the Kernel implementation in the original op_host/{op_name}.cpp to the cpp file. At the same time:
      <li>Add REGISTER_TILING_DEFAULT call registration for the Tiling structure, and use GET_TILING_DATA_WITH_STRUCT to obtain TilingData.</li>
      <li>Add a Tiling template to support template parameter passing, and select different Kernel-side implementations according to the template parameter branch.</li>
    </td>
    <td><a href="#op_kernel/{op_name}.cpp">op_kernel/{op_name}.cpp</a></td>
  </tr>
  <tr>
    <td>op_kernel/tiling_key_{op_name}.h</td>
    <td>op_kernel/{op_name}_tiling_key.h</td>
    <td>Retain the template parameter definition of the operator in the original op_kernel/tiling_key_{op_name}.h. If op_kernel/tiling_key_{op_name}.h does not exist, add the definition of template parameters and template parameter combinations.</td>
    <td><a href="#op_kernel/{op_name}_tiling_key.h">op_kernel/{op_name}_tiling_key.h</a></td>
  </tr>
</table>

<div id="op_host/{op_name}_def.cpp">
<p style="font-size:18px;"><b>op_host/{op_name}_def.cpp</b></p>
</div>

Migrate the operator information library content from the original ${op_name}.cpp to this file. Remove the SetInferShape and SetTiling content.

```CPP
// Operator information library content in the original ${op_name}.cpp
namespace ops {
class AddCustom : public OpDef {
public:
    explicit AddCustom(const char *name) : OpDef(name)
    {
        this->Input("x")
        ....
        this->Output("z")
            .ParamType(REQUIRED)
            .DataType({ge::DT_FLOAT16, ge::DT_FLOAT})
            .Format({ge::FORMAT_ND, ge::FORMAT_ND});

        this->SetInferShape(ge::InferShape).SetInferDataType(ge::InferDataType);   // SetInferShape needs to be removed.
        this->AICore()
            .SetTiling(optiling::TilingFunc)                                       // SetTiling needs to be removed.
            .AddConfig("ascend910")
            .AddConfig("ascend310p")
            .AddConfig("ascend310b")
            .AddConfig("ascend910b");
    }
};
OP_ADD(AddCustom);
} // namespace ops

// After migration to op_host/{op_name}_def.cpp, the code contains no SetInferShape or SetTiling content.
namespace ops {
class AddCustom : public OpDef {
public:
    explicit AddCustom(const char *name) : OpDef(name)
    {
        this->Input("x")
        ....
        this->Output("z")
            .ParamType(REQUIRED)
            .DataType({ge::DT_FLOAT16, ge::DT_FLOAT})
            .Format({ge::FORMAT_ND, ge::FORMAT_ND});

        this->AICore()
            .AddConfig("ascend910")
            .AddConfig("ascend310p")
            .AddConfig("ascend310b")
            .AddConfig("ascend910b");
    }
};
OP_ADD(AddCustom);
} // namespace ops
```

<div id="op_host/{op_name}_infershape.cpp">
<p style="font-size:18px;"><b>op_host/{op_name}_infershape.cpp</b></p>
</div>

The graph mode scenario requires adapting this file. Migrate the shape inference part from the original ${op_name}.cpp to this file independently, and call the API IMPL_OP_INFERSHAPE to complete InferShape registration.

```CPP
// InferShape in the original ${op_name}.cpp
namespace ge {
static graphStatus InferShape(gert::InferShapeContext *context)
{
    const gert::Shape *x1_shape = context->GetInputShape(0);
    gert::Shape *y_shape = context->GetOutputShape(0);
    *y_shape = *x1_shape;
    return GRAPH_SUCCESS;
}
} // namespace ge

// After migration to op_host/{op_name}_infershape.cpp, call the API IMPL_OP_INFERSHAPE to complete InferShape registration.
namespace ge {
static graphStatus InferShape(gert::InferShapeContext *context)
{
    const gert::Shape *x1_shape = context->GetInputShape(0);
    gert::Shape *y_shape = context->GetOutputShape(0);
    *y_shape = *x1_shape;
    return GRAPH_SUCCESS;
}
IMPL_OP_INFERSHAPE(AddCustom).InferShape(InferShape);   // InferShape registration is completed in this file.
} // namespace ge
```

<div id="op_host/{op_name}_tiling.cpp">
<p style="font-size:18px;"><b>op_host/{op_name}_tiling.cpp</b></p>
</div>

After migrating TilingFunc from the original ${op_name}.cpp to this file, call the API IMPL_OP_OPTILING to complete TilingFunc registration.
After the macro-defined TilingData structure is changed to a standard C++ structure, TilingFunc no longer assigns values to structure member variables using tiling.set_xxx. Instead, it assigns values directly to the member variables.
If template parameters and template parameter combinations are newly defined, TilingFunc must also configure the template parameter tilingKey.
Refer to [add_example_tiling.cpp](../../../examples/add_example/op_host/add_example_tiling.cpp).

```CPP
// TilingFunc in the original ${op_name}.cpp
namespace optiling {
const uint32_t BLOCK_DIM = 8;
const uint32_t DEFAULT_TILE_NUM = 8;
constexpr int MIN_LENGTH_FOR_SPLIT = 2048;
static ge::graphStatus TilingFunc(gert::TilingContext *context)
{
    TilingData tiling;
    uint32_t totalLength = context->GetInputShape(0)->GetOriginShape().GetShapeSize();
    ge::DataType dtype_x = context->GetInputDesc(0)->GetDataType();
    ge::DataType dtype_y = context->GetInputDesc(1)->GetDataType();
    ge::DataType dtype_z = context->GetOutputDesc(0)->GetDataType();
    ....
    tiling.set_totalLength(totalLength);
    tiling.SaveToBuffer(context->GetRawTilingData()->GetData(), context->GetRawTilingData()->GetCapacity());
    context->GetRawTilingData()->SetDataSize(tiling.GetDataSize());
    const uint64_t tilingKey = GET_TPL_TILING_KEY(D_T_X, D_T_Y, D_T_Z, TILE_NUM, IS_SPLIT); // Template parameter tilingkey configuration.
    context->SetTilingKey(tilingKey);
    size_t *currentWorkspace = context->GetWorkspaceSizes(1);
    currentWorkspace[0] = 0;
    return ge::GRAPH_SUCCESS;
}
} // namespace optiling

// After migration to op_host/{op_name}_tiling.cpp, call the API IMPL_OP_OPTILING to complete TilingFunc registration, and directly assign values to structure member variables.
namespace optiling {
const uint32_t BLOCK_DIM = 8;
const uint32_t DEFAULT_TILE_NUM = 8;
constexpr int MIN_LENGTH_FOR_SPLIT = 2048;
static ge::graphStatus TilingFunc(gert::TilingContext *context)
{
    // TilingData tiling;
    TilingData* tiling = context->GetTilingData<TilingData>();
    uint32_t totalLength = context->GetInputShape(0)->GetOriginShape().GetShapeSize();
    ge::DataType dtype_x = context->GetInputDesc(0)->GetDataType();
    ge::DataType dtype_y = context->GetInputDesc(1)->GetDataType();
    ge::DataType dtype_z = context->GetOutputDesc(0)->GetDataType();
    ....
    tiling->totalLength = totalLength;   // Directly assign values to structure member variables.
    // tiling.set_totalLength(totalLength);   // No longer use tiling.set_xxx for assignment.
    // tiling.SaveToBuffer(context->GetRawTilingData()->GetData(), context->GetRawTilingData()->GetCapacity());
    // context->GetRawTilingData()->SetDataSize(tiling.GetDataSize());
    const uint64_t tilingKey = GET_TPL_TILING_KEY(D_T_X, D_T_Y, D_T_Z, TILE_NUM, IS_SPLIT); // Template parameter tilingkey configuration.
    context->SetTilingKey(tilingKey);
    size_t *currentWorkspace = context->GetWorkspaceSizes(1);
    currentWorkspace[0] = 0;
    return ge::GRAPH_SUCCESS;
}
IMPL_OP_OPTILING(AddCustom).Tiling(TilingFunc);   // TilingFunc registration is completed in this file.
} // namespace optiling
```

<div id="op_graph/{op_name}_graph_infer.cpp">
<p style="font-size:18px;"><b>op_graph/{op_name}_graph_infer.cpp</b></p>
</div>
The graph mode scenario requires adapting this file. After migrating the type inference from the original ${op_name}.cpp to this file independently, call the API IMPL_OP to complete InferDataType registration.

```CPP
// InferDataType in the original ${op_name}.cpp
namespace ge {
static graphStatus InferDataType(gert::InferDataTypeContext *context)
{
    const auto inputDataType = context->GetInputDataType(0);
    context->SetOutputDataType(0, inputDataType);
    return ge::GRAPH_SUCCESS;
}
} // namespace ge

// After migration to op_graph/{op_name}_graph_infer.cpp, call the API IMPL_OP to complete InferDataType registration.
namespace ge {
static graphStatus InferDataType(gert::InferDataTypeContext *context)
{
    const auto inputDataType = context->GetInputDataType(0);
    context->SetOutputDataType(0, inputDataType);
    return ge::GRAPH_SUCCESS;
}
IMPL_OP(AddCustom).InferDataType(InferDataType);   // InferDataType function registration is completed in this file.
} // namespace ge
```

<div id="op_kernel/{op_name}_tiling_data.h">
<p style="font-size:18px;"><b>op_kernel/{op_name}_tiling_data.h</b></p>
</div>

```CPP
// Macro-defined TilingData structure in the original op_host/{op_name}_tiling.h
namespace optiling {
BEGIN_TILING_DATA_DEF(TilingData)
TILING_DATA_FIELD_DEF(uint32_t, totalLength);
END_TILING_DATA_DEF;

REGISTER_TILING_DATA_CLASS(XXX, TilingData)
} // namespace optiling

// After migration to op_kernel/{op_name}_tiling_data.h, change it to a standard C++ structure.
struct TilingData {
    uint32_t  totalLength;
};
```

<div id="op_kernel/{op_name}.h">
<p style="font-size:18px;"><b>op_kernel/{op_name}.h</b></p>
</div>

Retain the operator class definition part of the kernel implementation in the original op_host/{op_name}.cpp.

<div id="op_kernel/{op_name}.cpp">
<p style="font-size:18px;"><b>op_kernel/{op_name}.cpp</b></p>
</div>

```CPP
// Kernel function implementation in the original op_kernel/{op_name}.cpp
template<int D_T_X, int D_T_Y, int D_T_Z, int TILE_NUM, int IS_SPLIT>
 __global__ __aicore__ void add_custom(GM_ADDR x, GM_ADDR y, GM_ADDR z, GM_ADDR workspace, GM_ADDR tiling)
{
    GET_TILING_DATA(tiling_data, tiling);
    if(D_T_X == ADD_TPL_FP32 && D_T_Y == ADD_TPL_FP32 && D_T_Z == ADD_TPL_FP32){
        KernelAdd<float, float, float> op;
        op.Init(x, y, z, tiling_data.totalLength, TILE_NUM);
        op.Process1();
    }else if(D_T_X == ADD_TPL_FP16 && D_T_Y == ADD_TPL_FP16 && D_T_Z == ADD_TPL_FP16){
        KernelAdd<half, half, half> op;
        if(IS_SPLIT == 0){
            op.Init(x, y, z, tiling_data.totalLength, TILE_NUM);
            op.Process1();
        }else if(IS_SPLIT == 1){
            op.Init(x, y, z, tiling_data.totalLength, TILE_NUM);
            op.Process2();
        }
    }
}

// After migration to op_kernel/{op_name}.cpp, add REGISTER_TILING_DEFAULT call registration for the Tiling structure, and use GET_TILING_DATA_WITH_STRUCT to obtain TilingData.
template<int D_T_X, int D_T_Y, int D_T_Z, int TILE_NUM, int IS_SPLIT>
 __global__ __aicore__ void add_custom(GM_ADDR x, GM_ADDR y, GM_ADDR z, GM_ADDR workspace, GM_ADDR tiling)
{
    // GET_TILING_DATA(tiling_data, tiling);
    REGISTER_TILING_DEFAULT(TilingData);   // Add REGISTER_TILING_DEFAULT call registration for the TilingData structure.
    GET_TILING_DATA_WITH_STRUCT(TilingData, tiling_data, tiling);   // The macro GET_TILING_DATA_WITH_STRUCT obtains TilingData.
    if(D_T_X == ADD_TPL_FP32 && D_T_Y == ADD_TPL_FP32 && D_T_Z == ADD_TPL_FP32){
        KernelAdd<float, float, float> op;
        op.Init(x, y, z, tiling_data.totalLength, TILE_NUM);
        op.Process1();
    }else if(D_T_X == ADD_TPL_FP16 && D_T_Y == ADD_TPL_FP16 && D_T_Z == ADD_TPL_FP16){
        KernelAdd<half, half, half> op;
        if(IS_SPLIT == 0){
            op.Init(x, y, z, tiling_data.totalLength, TILE_NUM);
            op.Process1();
        }else if(IS_SPLIT == 1){
            op.Init(x, y, z, tiling_data.totalLength, TILE_NUM);
            op.Process2();
        }
    }
}
```

<div id="op_kernel/{op_name}_tiling_key.h">
<p style="font-size:18px;"><b>op_kernel/{op_name}_tiling_key.h</b></p>
</div>

Retain the template parameter definition of the operator in the original op_kernel/tiling_key_{op_name}.h. If op_kernel/tiling_key_{op_name}.h does not exist, refer to [add_example_tiling_key.h](../../../examples/add_example/op_kernel/add_example_tiling_key.h) to add the definition of template parameters and template parameter combinations.
