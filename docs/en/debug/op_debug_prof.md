# Operator Debugging and Tuning

<!-- md-trans-meta sourceCommit=unknown translatedAt=2026-12-16T12:50:11.166Z pushedAt=2026-12-17T06:47:53.020Z nl=2 -->

## Debugging and Locating (AI Core Operator)

During operator runtime, if issues such as operator execution failure or precision exceptions occur, print the information of each stage, such as Kernel intermediate results, to analyze and locate the issue.

### 1. Method for Obtaining Logs on the Host

* **plog collection**

   After the program execution ends, view the logs in "$HOME/ascendc/log" by default. The host log file storage path is as follows:

   ```bash
   $HOME/ascend/log/debug/plog/plog-pid_*.log
   ```

   Enable the environment variable ASCEND_SLOG_PRINT_TO_STDOUT to print log logs directly to the screen (1: enable screen printing, 0: disable screen printing). The configuration example is as follows:

   ```bash
   export ASCEND_SLOG_PRINT_TO_STDOUT=1
   ```

   For log-related introduction, see [*Log Reference*](https://hiascend.com/en/document/redirect/CannCommunitylogref). For environment variable introduction, see [*Environment Variables*](https://hiascend.com/en/document/redirect/CannCommunityEnvRef).

* **aclnn exception error message collection**

   Use the aclGetRecentErrMsg API (see [*Runtime API*](https://hiascend.com/en/document/redirect/CannCommunityCppApi)) to obtain exception information during the aclnn API call. The usage method is as follows:

   ```bash
   printf(aclGetRecentErrMsg());
   ```

   The printed error message example is as follows:

   ```bash
   [PID:646612] 2026-01-24-11:53:44.671.727 AclNN_Parameter_Error(EZ1001): Expected a proper Tensor but got null for argument addmmTennsor.self.
   ```

### 2. Kernel Debugging

* **printf**

  This API supports printing Scalar type data, such as integers, characters, and Boolean types. For detailed introduction, see "Operator Debugging APIs > printf" in [*Ascend C APIs*](https://hiascend.com/en/document/redirect/CannCommunityAscendCApi).

  ```c++
  blockLength_ = tilingData->totalLength / AscendC::GetBlockNum();
  tileNum_ = tilingData->tileNum;
  tileLength_ = blockLength_ / tileNum_ / BUFFER_NUM;
  // Print the Block length computed by the current core.
  AscendC::PRINTF("Tiling blockLength is %llu\n", blockLength_);
  ```

* **DumpTensor**

  This API supports dumping the content of a specified Tensor and printing custom additional information, for example, the current line number. For details, see "Operator Debugging API > DumpTensor" in [*Ascend C API*](https://hiascend.com/en/document/redirect/CannCommunityAscendCApi).

  ```c++
  AscendC::LocalTensor<T> zLocal = outputQueueZ.DeQue<T>();
  // Print zLocal Tensor information.
  DumpTensor(zLocal, 0, 128);
  AscendC::DataCopy(outputGMZ[progress * tileLength_], zLocal, tileLength_);
  ```

For locating issues in complex use cases, such as operator hang and GM/UB access out-of-bounds, use **single-step debugging**. For specific operations, see the [msDebug](https://www.hiascend.com/en/document/redirect/CannCommunityToolMsdebug) operator debugging tool.

## Debugging and Locating (AI CPU Operator)

During operator runtime, if issues such as operator execution failure or precision exceptions occur, print the information of each stage, such as Kernel intermediate results, to analyze and locate the issue.

### 1. Method for Obtaining Logs on the Host

   See [Method for Obtaining Logs on the Host](#1-method-for-obtaining-logs-on-the-host) of the AI Core operator.

### 2. Kernel Debugging

* **KERNEL\_LOG macro**

  Use the following macros to print log information during operator execution, including DEBUG, INFO, WARN, and ERROR level logs.

  ```Cpp
  KERNEL_LOG_DEBUG(fmt, …)      // The fmt parameter indicates the format control string.
  KERNEL_LOG_INFO(fmt, …)
  KERNEL_LOG_WARN(fmt, …)
  KERNEL_LOG_ERROR(fmt, …)      // Print ERROR level logs by default.
  ```

  To print non-ERROR level logs, configure the environment variable `ASCEND_GLOBAL_LOG_LEVEL` in advance. For specific usage, see [*Environment Variables*](https://hiascend.com/en/document/redirect/CannCommunityEnvRef).

  The print example is as follows:

  ```c++
  Tensor* input0 = ctx.Input(kFirstInputIndex);
  Tensor* input1 = ctx.Input(kSecondInputIndex);
  Tensor* output = ctx.Output(0);

  if (input0 == nullptr || input1 == nullptr || output == nullptr) {
    // Print error information.
    KERNEL_LOG_ERROR("Invalid argument");
    return kParamInvalid;
  }

  int64_t num_elements = input0->NumElements();
  // Print the number of input elements.
  KERNEL_LOG_INFO("Num of elements is %ld", data_size);
  ```

## Performance Tuning

### Method 1 (for Atlas A2/A3 products)

During operator runtime, if issues such as execution precision degradation or abnormal memory usage occur, use the [msProf](https://www.hiascend.com/en/document/redirect/CannCommunityToolMsprof) performance analysis tool to analyze the metric data of each operator runtime stage (such as throughput, memory usage, and time consumption), determine the root cause of the issue, and optimize accordingly.

This chapter takes the [AddExample custom operator](../../../examples/add_example) as an example and mainly introduces two methods commonly used in operator tuning: on-board performance collection and pipeline chart simulation. Collect each pipeline metric when the operator runs on board to analyze the operator Bound scenario. Understand the simulation pipeline chart to optimize the internal pipeline of the operator.

1. Prerequisites.

   After completing operator development and compilation, assuming the use of the aclnn API call method, the directory where the generated operator executable file (test_aclnn_add_example) is located is `examples/add_example/examples/build/bin/` in this project.

2. Collect performance data.

   When collecting various pipeline metrics of the operator on-board runtime, enter the directory where the operator executable file is located and execute the following command:

   ```bash
   msprof op ./test_aclnn_add_example
   ```

   The collection results are in the `examples/add_example/examples/build/bin/OPPROF_*` directory in this project. After collection, the following information is printed:

    ``` text
    Op Name: AddExample_a1532827238e1555db7b997c7bce2928_high_performance_1
    Op Type: vector
    Task Duration(us): 97.861954
    Block Dim: 8
    Mix Block Dim:
    Device Id: 0
    Pid: 2776181
    Current Freq: 1800
    Rated Freq: 1800
    ```

   Among them, Task Duration is the time consumption of the current operator Kernel, and Block Dim is the number of cores for the current operator execution.

   For detailed metrics of various operator pipelines, refer to the `ArithmeticUtilization` file under `OPPROF_*`, which contains the proportion of various pipelines. For specific introduction, see the "Performance Data File > msprof op > ArithmeticUtilization (time consumption and proportion of cube and vector type instructions)" chapter in [msProf](https://www.hiascend.com/en/document/redirect/CannCommunityToolMsprof).

3. Collect the simulation pipeline chart.

   Before using the msProf tool for operator simulation tuning, execute the following command to configure the environment variables.

   ```bash
   export LD_LIBRARY_PATH=${INSTALL_DIR}/tools/simulator/Ascendxxxyy/lib:$LD_LIBRARY_PATH
   ```

   Modify the preceding environment variables according to the actual installation path of the CANN software package and the AI processor model.

   Then enter the directory where the operator executable file is located and execute the following command:

   ```bash
   msprof op simulator --output=$PWD/pipline_auto --kernel-name"AddExample" ./test_aclnn_add_example
   ```

   The collection result is in the `$PWD/pipeline_auto/OPPROF_**` directory of this project.
   Among them, the pipeline-related file path is `OPPROF**/simulator/visualize_data.bin`, which can be viewed with the [MindStudio Insight](https://www.hiascend.com/en/document/redirect/MindStudioInsight) tool.

### Method 2 (for Ascend 950PR&950DT products)

During operator development, if execution precision degradation or memory usage exceptions and other issues occur, use the [CANN Simulator](./cann_sim.md) simulation tool to analyze the instruction pipeline of the operator, to determine the root cause of the problem and perform targeted optimization.

This chapter takes the [AddExample custom operator](../../../examples/add_example) as an example and mainly introduces the use of the simulation tool and how to perform precision and performance tuning through the simulation tool.

1. Prerequisites.

   After completing operator development and compilation, assuming the use of the aclnn API call method, the directory where the generated operator executable file (test_aclnn_add_example) is located is `examples/add_example/examples/build/bin/` in this project.

2. Execute the simulation command to generate simulation data

   ```bash
   cannsim record ./test_aclnn_add_example -s Ascend950 --gen-report
   ```

   The simulation result is in the `examples/add_example/examples/build/bin/cannsim_*` directory of this project. The pipeline-related files are:

   ```bash
   trace_core0.json
   ```

3. Enter "chrome://tracing" in the Chrome browser and drag the generated instruction pipeline chart file (trace_core0.json) to the blank area to open it. For details about parameters, see the ["Simulation Result Analysis"](./cann_sim.md#simulation-result-analysis) chapter in CANN Simulator.
