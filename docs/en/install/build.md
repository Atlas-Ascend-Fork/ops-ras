# build Parameters

<!-- md-trans-meta sourceCommit=unknown translatedAt=2026-12-16T12:51:40.282Z pushedAt=2026-12-17T06:47:53.032Z nl=2 -->

## Introduction

build.sh is the build script of this project. By default, it is located in the project root directory. It automatically compiles, links, and configures the source code, and finally generates executable files, library files, or other target files that can be installed or run directly. Specifically, the script implements multiple functions by configuring different parameters, including building multiple target libraries (for example, libophost_ras.so), compiling operator packages, and executing unit tests.

## Instructions

1. **Environment variables**

   Complete the environment variable configuration by referring to [Environment Preparation](../install/quick_install.md).

   ```bash
   # Default path installation, using the root user as an example
   source /usr/local/Ascend/cann/set_env.sh
   ```

2. **Build command format**

   Take the operator package compilation command as an example. The format is as follows, where `--vendor_name` and `--ops` are optional in this scenario.

   ```bash
   bash build.sh --pkg --soc=${soc_version} [--vendor_name=${vendor_name}] [--ops=${op_list}]
   ```

   For the meanings of all parameters, see the Parameters section below. Select appropriate parameters based on the actual situation.

## Parameters

build.sh supports multiple functions. Run the following command to view all function parameters.

```bash
bash build.sh --help
```

| Parameter              | Required/Optional  | Parameters                                                                        |
|------------------|--------|-----------------------------------------------------------------------------|
| -j${n}           | Optional     | Specifies the number of compilation threads. ${n} is the specific number of threads, and the default value is 8. If the number of threads exceeds the number of CPU cores, it is automatically adjusted to the number of CPU cores.   |
| -v               | Optional     | Views the CMake compilation configuration information.                                                              |
| -O${n}          | Optional     | Specifies the compilation optimization level. Supports O0/O1/O2/O3 (for example, -O3). ${n} is the optimization level identifier.                                |
| -u               | Optional     | Enables the unit test (UT) compilation mode and compiles all UT targets.                                                    |
| --help, -h       | Optional     | Prints the script help information.                                                               |
| --ops           | Optional     | Specifies the operators to be compiled, for example, mat_mul_v3 and mse_loss. Multiple operators are separated by commas ",". Cannot be used together with --ophost, --opapi, or --opgraph. |
| --soc           | Optional     | Specifies the NPU model. Only one NPU model is supported per compilation.                                                   |
| --jit           | Optional     | When configured, indicates that the binary files of operators are not compiled.                                                        |
| --static        | Optional     | When configured, indicates that static library files are generated, including libcann_ras_static.a and aclnn API header files. Used together with the --pkg parameter to generate a static library package.|
| --vendor_name   | Optional     | Specifies the name of the custom operator package. The default value is custom.                                                   |
| --build-type    | Optional     | Enables the debug mode. Optional types: Release/Debug. The default is Release. When the value is Debug, it cannot be used together with --mssanitizer, --oom, or --dump_cce.         |
| --cov           | Optional     | Enables coverage statistics.                                                           |
| --noexec        | Optional     | Only compiles the unit test binary files and does not automatically run the compiled UT executable files.                                            |
| --opkernel      | Optional     | Compiles the binary kernel.                                                                  |
| --pkg           | Optional     | Generates an installation package. Cannot be used together with -u (UT mode), --ophost, --opapi, or --opgraph.                         |
| --pkg-type      | Optional     | Installation package format: run/deb/rpm/all. The default is run. Must be used together with --pkg. deb/rpm/all support only built-in, non-static operator packages. |
| --asan          | Optional     | Enables the host-side ASAN (AddressSanitizer) memory detection function.                                           |
| --valgrind      | Optional     | Reserved parameter. Developers do not need to pay attention to it for now.                                                           |
| --make_clean    | Optional     | Performs basic cleanup (cleans compilation artifacts). The script exits after execution.                                                 |
| --make_clean_all | Optional     | Performs a full cleanup operation (deletes all compilation-related files). The script exits after the operation.                                   |
| --ophost        | Optional     | Compiles the libophost_ras.so library. Cannot be used together with --pkg or --ops.                                  |
| --opapi         | Optional     | Compiles the libopapi_ras.so library. Cannot be used together with --pkg or --ops.                                   |
| --opgraph       | Optional     | Compiles the libopgraph_ras.so library. Cannot be used together with --pkg or --ops.                                 |
| --run_example    | Optional     | Compiles the samples of the specified operators and modes and executes the compiled executable files. Use --run_example --help to view the usage.     |
| --genop          | Optional     | Creates the initial directory of an AI Core custom operator.                                                           |
| --genop_aicpu    | Optional     | Creates the initial directory of an AI CPU custom operator.                                                            |
| --experimental   | Optional     | Compiles the user operators in the experimental directory.                                                           |
| --mssanitizer   | Optional     | Enables the kernel-side mssanitizer memory detection function. Cannot be used together with --oom or --dump_cce.                                                   |
| --oom           | Optional     | Enables the kernel-side oom memory detection function. Cannot be used together with --mssanitizer or --dump_cce.                                                  |
| --dump_cce      | Optional     | Enables the kernel-side function of dumping precompiled files. Cannot be used together with --mssanitizer or --oom.                                                      |
| --cann_3rd_lib_path| Optional   | The directory where third-party libraries are stored in offline compilation scenarios.                                                   |