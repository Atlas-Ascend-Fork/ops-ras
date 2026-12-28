# Introduction

<!-- md-trans-meta sourceCommit=unknown translatedAt=2026-12-16T12:51:02.397Z pushedAt=2026-12-17T06:47:53.026Z nl=2 -->

CANN Simulator is a SoC-level chip simulation tool for operator development scenarios. It analyzes the precision and performance data (such as instruction execution status) of AI tasks running on the AI simulator at each stage. This tool helps users perform in-depth performance tuning. It enables developers to obtain verification results and performance feedback almost identical to a real chip even when the chip is unavailable or chip resources are scarce.

# Functions

This tool maintains binary compatibility with on-board execution (the same kernel can run on both the simulator and the AI processor). Its main purposes are as follows:

* Precision simulation: outputs bit-level precision results to assist users in completing operator precision verification.
* Performance simulation: outputs instruction pipeline diagrams to assist users in locating operator performance bottlenecks.

# Before Use

## Constraints

* Recommended environment configuration for the tool: 16-core CPU and 32 GB or more memory.
* For all example paths in this document, ensure that the running user has read or read/write permission.
* For security and least-privilege considerations, run this tool with a regular user account. Avoid using high-privilege accounts such as root.
* This tool depends on the CANN software package. Install the CANN software package before use. Driver and firmware installation is not required. Run the set_env.sh environment variable file of CANN using the source command. For security, do not modify the environment variables in set_env.sh after running the source command.
* Users should follow the least-privilege principle. For example, files input to the tool must not be writable by other users. In some scenarios with stricter security requirements, ensure that input files are not writable by group users.
* This tool is a development tool and is not recommended for production environments.
* The simulation function of the tool only supports single-device scenarios and cannot simulate multi-device environments. Only device 0 can be set in the code. Modifying the visible device ID will cause simulation failure.
* The simulation environment only supports AI Core compute operators (MC2 and HCCL operators are not supported).
* CANN Simulator is currently in the trial version phase and only supports the Ascend950PR chip. It is recommended to configure the simulator running environment with a 16-core CPU and 32 GB or more memory.
* Simulation on the arm environment is not supported.

## Environment Preparation

CANN Simulator is integrated in the CANN toolkit package. Refer to [Environment Deployment](../install/quick_install.md) to complete the software package installation.

# Quick Start

The following uses [add_examples](../../../examples/add_example/) as an example to describe operator simulation in detail.

## Operator Compilation

* Refer to [Operator Call](../invocation/quick_op_invocation.md) to complete the operator build and installation of add_example.

```bash
# Note: Enter the project root directory and run the following compile command. The command is for reference only. For details, see the operator call description.
bash build.sh --pkg --soc=ascend950 --vendor_name=custom --ops=add_example
# Install the custom operator package.
./build_out/cann-ops-ras-${vendor_name}_linux-${arch}.run
```

* Refer to [aclnn call](../invocation/quick_op_invocation.md) to complete the compilation of test_aclnn_add_example.cpp and generate the executable file test_aclnn_add_example.

## Executing Simulation Command

```bash
cannsim record ./test_aclnn_add_example -s Ascend950 --gen-report
```

The simulation tool execution log file is in the examples/add_example/examples/build/bin/cannsim_* directory. The execution log file is cannsim.log.

The print information in the example can be seen from the simulation tool log file:

```bash
mean result[0] is: 2.000000
mean result[1] is: 2.000000
mean result[2] is: 2.000000
...
```

## Viewing Performance Pipeline File

The simulation performance pipeline file is in the `examples/add_example/examples/build/bin/cannsim_*/report/results/kernel_*/core_*` directory of this project. The pipeline-related files are:

```bash
trace_core0.json
```

Enter "chrome://tracing" in the Chrome browser, and drag the generated instruction pipeline diagram file (trace_core0.json) to the blank area to open it. For parameter details, see the "Simulation Result Parsing" section.

# Simulation Execution

## Command Function

Execute the application in the simulation environment.

## Command Format

cannsim record [options] user_app

## Parameters

Table 1 Simulation execution parameters

|Parameter|Required/Optional|Description|
| --- | --- | --- |
|-s or --soc-version | Required | Specifies the target chip version to simulate (for example, Ascend950).|
|-o or --output | Optional | Path where the generated files are stored. It can be configured as an absolute path or a relative path, and the user running the tool must have read/write permission. If the path is not specified, data is saved in the current directory by default.|
|-g or --gen-report | Optional | Enables automatic parsing after simulation is complete and generates an analysis report. Automatic parsing is disabled by default.|
|-u or --user-option | Optional | User-defined operator parameters, passed to the operator program as command line options.|
|-n or --core-id | Optional | AI Core for which logs are enabled during simulation. The format is the same as report -n: 'all', '0-2,12-14', '5'. All cores are enabled by default. When used with -g and not specified, it falls back to core 0.|
|user_app|Required|Operator program or command to run (for example, ./app, python train.py, bash run.sh).|

## Example

1. Complete operator development and compilation.
2. Execute the simulation command. Refer to the following usage example.

    ```bash
    # Method 1: Enable simulation and save the output to the ./output directory. /path/to/app is the operator program.
    $ cannsim record /path/to/app -o ./output -s Ascend950

    # Method 2: Enable simulation and generate a report for subsequent performance analysis.
    $ cannsim record /path/to/app -o ./output -s Ascend950 --gen-report
    ```

3. After the command is complete, a folder named "cannsim_{timestamp}_${user_app}" is generated in the default path or the specified "output" directory. The structure example is as follows:

    ```text
    ├─cannsim_{timestamp}_${user_app}
    ├── log
    │   ├── AIC_0_0_0_0_ChiWrap.log0
    │   ├── ccum_0_0_2.txt0
    │   ├── hha_0_0_0_states.log
    │   ├── L2Buf_0_0_0_0.txt0
    │   ├── L2cache_stats.log
    │   ├── lpddr_state0.log
    │   ├── ManyRing_0_0_0_0DatPerf.txt0
    │   ├── sdmam_0_0_0_debug.log0
    │   ├── sllc_chip_0_die_0_1_0_0_perf.log
    │   ├── STARS_ChiWrapper_0_1.log0
    │   ├── Tg_Log_File_0_0.txt
    │   ├── UB_0_0_2_0_ChiWrap.log0
    │   └── ub_log
    │       ├── UB_0_0_2_BA_0_statis.log
    ├── log_ca
    │   ├── core0.cubecore0_su_perf_summary_log
    │   ├── core0_summary_log
    │   ├── core0.wrapper_log.dump
    │   ├── mcu_log.dump
    │   ├── stars_log0_0.dump
    │   └── stars_log0_1.dump
    ```

4. The user can obtain the operator execution result and perform precision comparison. The result example is as follows.

    The following output is only an example of the precision comparison result of Ascend C single-operator direct call. It may vary slightly by version. Use the actual output as the standard.

    ```bash
    INFO:root:[INFO] compare data case[ case001]
    INFO:root:---------------RESULT---------------
    INFO:root:['case_name', 'wrong_num', 'total_num', 'result', 'task_duration']
    INFO:root:[' case001', 0, 65536, 'Success']
    ```

5. View the operator instruction pipeline diagram. Refer to Simulation Result Parsing.

# Simulation Result Parsing

## Command Function

Generate a visualized instruction pipeline diagram.

## Command Format

cannsim report [options]

## Parameters

Table 1 Simulation result parsing parameters

|Parameter | Required/Optional | Description|
| --- | --- | --- |
|-e or --export | Required | Simulation execution result directory, specified to the cannsim_{timestamp}_${user_app} level. It can be configured as an absolute path or a relative path, and the running user must have read/write permission.|
|-o or --output | Optional | Output directory of the instruction pipeline diagram. It can be configured as an absolute path or a relative path, and the running user must have read/write permission. If the path is not specified, it is the same as the export directory by default.|
|-n or --core-id | Optional | Specifies the core ID for generating the instruction pipeline. Supported formats: 'all', '0-2,12-14', '5'. If not specified, the instruction pipeline of core 0 is generated by default.|
|-f or --object-file | Optional | Device object file path, used to assist in generating the report.|

## Example

1. Refer to simulation execution, run operator simulation, and compare the output example to ensure the corresponding result is executed correctly.
2. Execute the simulation result parsing command. Refer to the following execution example.

    ```bash
    Generate a performance analysis report under the current directory (only core 0 is analyzed by default).
    cannsim report -e /path/to/cannsim_{timestamp}_${user_app}

    Generate performance analysis reports for core 0, core 1, core 11, and core 12 under the specified directory.
    cannsim report -e /path/to/cannsim_{timestamp}_${user_app} -o /path/to/report -n '0-1, 11-12'
    ```

3. After the command is executed, the corresponding pipeline file is generated under the directory configured by output. The file format is json. The output result example is as follows:

    ```text
    trace_core0.json
    trace_core1.json
    ...
    ```

4. View simulation result.
    Enter "chrome://tracing" in the Chrome browser, and drag the generated instruction pipeline diagram file (trace.json) to the blank area to open it. Enter the shortcut keys on the keyboard (W: zoom in, S: zoom out, A: move left, D: move right) to view it.
    ![instruction pipeline diagram](../figures/instruction_pipeline_diagram.png)

    Table 2 Key field description

    |Field|Field meaning|
    | --- | --- |
    |VECTOR|Vector operation unit.|
    |SCALAR|Scalar operation unit.|
    |Cube|Matrix multiplication operation unit.|
    |MTE1|Data transfer pipeline. Data transfer direction: L1 -> {L0A/L0B, UBUF}.|
    |MTE2|Data transfer pipeline. Data transfer direction: {DDR/GM, L2} -> {L1, L0A/B, UBUF}.|
    |MTE3|Data transfer pipeline. Data transfer direction: UBUF -> {DDR/GM, L2, L1}, L1 -> {DDR/L2}.|
    |FIXP|Data movement pipeline. The data movement direction is: FIXPIPE L0C -> OUT/L1. (Only Atlas A2 products support display.)|
    |FLOWCTRL|Control flow instruction.|
    |ICACHELOAD|View the missed ICache.|
# Querying Help Information

## Command Function

Query tool help information.

## Command Format

Query tool help information:

```bash
cannsim --help
```

Query the help information of the record subcommand of the tool:

```bash
cannsim record --help
```

Query the help information of the report subcommand of the tool:

```bash
cannsim report --help
```

## Parameters

None

## Example

1. Log in to the Host-side server.
2. Run the following command.

    ```bash
    cannsim --help
    ```

## Outputs

```text
Usage: cannsim [OPTIONS] COMMAND [ARGS]...

Command-line tool for performance simulation analysis on Ascend hardware.
The simulation emulates real Ascend hardware behavior—including compute
units, memory hierarchy, and scheduling—enabling accurate performance
modeling without physical devices.

Examples:
$ cannsim record ./app -s Ascend910B -o ./output
$ cannsim report -e ./output/sim -o ./output/trace.json

Note:
- Input app must be a valid AscendOps-built executable.
- Output directories are auto-created.
- `trace.json` is compatible with Chrome tracing tools.
- Advanced reporting features (e.g., HTML, diagrams) are planned but not yet available.

Options:
--help  Show this message and exit.

Commands:
record  Run user application in AscendOps simulation environment.
report  Command-line interface for generating performance reports.

```
