# Project Directory

<!-- md-trans-meta sourceCommit=unknown translatedAt=2026-12-16T12:53:08.108Z pushedAt=2026-12-17T06:47:53.047Z nl=2 -->

> Some directories listed in this chapter are optional. Refer to the actual deliverables. In particular, the **single-operator directory** differs across use cases. The details are as follows:
>
> - If the op_host directory is missing, the operator may call the op_host implementation of another operator. For the call logic, see the source code implementation in the op_api directory of that operator. If needed, developers are welcome to contribute the operator by referring to the [contribution guide](../../../CONTRIBUTING_en.md).
> - If the op_api directory is missing, the operator does not support aclnn calls yet.
> - If the op_graph or op_kernel directory is missing, the operator does not support graph mode calls yet or has no Ascend C Kernel implementation yet.

The full project directory hierarchy is described as follows:

```text
├── cmake                                               # Project compilation directory
│   ├── modules                                         # CMake Find module directory
│   │   ├── FindOPBASE.cmake                            # OPBASE dependency lookup
│   │   ├── Findaicpu.cmake                             # aicpu dependency lookup
│   │   ├── Finddlog.cmake                              # dlog dependency lookup
│   │   ├── Findmetadef.cmake                           # metadef dependency lookup
│   │   ├── Findnnopbase.cmake                          # nnopbase dependency lookup
│   │   ├── Findplatform.cmake                          # platform dependency lookup
│   │   ├── Findruntime.cmake                           # runtime dependency lookup
│   │   ├── Findsecurec.cmake                           # securec dependency lookup
│   │   └── Findtilingapi.cmake                         # tilingapi dependency lookup
│   ├── third_party                                     # Third-party dependency CMake configuration directory
│   │   ├── build                                       # Third-party dependency build directory (including patches, etc.)
│   │   ├── abseil-cpp.cmake                            # abseil-cpp dependency configuration
│   │   ├── ascend_protobuf.cmake                       # protobuf dependency configuration
│   │   ├── eigen.cmake                                 # eigen dependency configuration
│   │   ├── gtest.cmake                                 # gtest dependency configuration
│   │   ├── makeself-fetch.cmake                        # makeself fetch configuration
│   │   └── nlohmann_json.cmake                         # nlohmann_json dependency configuration
│   ├── Third_Party_Open_Source_Software_List.yaml      # Third-party open-source software list
│   ├── aclnn_ops_ras.h.in                              # aclnn aggregate header file template
│   ├── custom_kernel.cmake                             # Custom Kernel compilation configuration
│   ├── dependencies.cmake                              # Project dependency management
│   ├── func.cmake                                      # Common CMake function definition
│   ├── gen_ops_info.cmake                              # Operator information generation script
│   ├── intf_pub_linux.cmake                            # Linux API release configuration
│   ├── intf_pub_llt_gccnative.cmake                    # LLT GCC Native API release configuration
│   ├── makeself_built_in.cmake                         # makeself built-in configuration
│   ├── makeself_custom.cmake                           # makeself custom configuration
│   ├── opbuild.cmake                                   # Operator build configuration
│   ├── package.cmake                                   # Packaging configuration
│   ├── runtimeKB.cmake                                 # Runtime knowledge base configuration
│   ├── static.cmake                                    # Static library compilation configuration
│   ├── symbol.cmake                                    # Symbol export configuration
│   ├── ut.cmake                                        # UT test compilation configuration
│   └── variables.cmake                                 # Global variable definition
├── common                                              # Project common header files and common code
│   ├── CMakeLists.txt
│   ├── act                                             # Activation-related common implementation
│   │   ├── epilogue                                    # Epilogue processing (such as dequantization, SwishGLU quantization, etc.)
│   │   ├── matmul                                      # Matrix multiplication related implementation (block, kernel, policy, tile)
│   │   ├── prologue                                    # Prologue processing (such as Cast, broadcast, etc.)
│   │   └── utils                                       # Common tools (architecture detection, coordinate tools, etc.)
│   ├── inc                                             # Common header file directory
│   │   ├── common                                      # Common definition
│   │   ├── framework                                   # Framework adaptation header file
│   │   ├── op_api                                      # op_api related header file
│   │   ├── op_graph                                    # op_graph related header file
│   │   ├── op_host                                     # op_host and Tiling common header file
│   │   ├── op_kernel                                   # op_kernel related header file
│   │   └── op_util.h                                   # Operator tool header file
│   ├── src                                             # Common code directory
│   │   ├── framework                                   # Framework adaptation implementation
│   │   └── op_host                                     # op_host common implementation
│   └── stub                                            # Stub implementation directory
│       ├── CMakeLists.txt
│       ├── inc/framework                               # Framework Stub header file
│       └── op_api                                      # op_api Stub implementation (aclnn_kernels, level0)
├── reliability                                         # RAS operator category directory (reliability, availability, maintainability operators)
│   ├── CMakeLists.txt                                  # reliability directory CMakeList entry
│   ├── ${op_name}                                      # Operator project directory. ${op_name} represents the operator name (lowercase underscore form), such as crypto, obfuscation_calculate, obfuscation_setup
│   │   ├── CMakeLists.txt                              # Operator CMakeList entry
│   │   ├── docs                                        # Operator documentation directory
│   │   │   ├── aclnn${OpName}.md                       # Operator aclnn API introduction document. ${OpName} represents the operator name (upper camel case form)
│   │   │   └── aclnn${OpName}V2.md                     # Optional. V2 version API document
│   │   ├── op_host                                     # Host-side implementation
│   │   │   ├── CMakeLists.txt                          # Host-side CMakeList file
│   │   │   ├── ${op_name}_tiling.cpp                   # Optional. Tiling implementation (divides tensors into multiple small blocks and performs parallel computation by data type). If the file does not exist, it indicates no Tiling implementation in the corresponding scenario
│   │   │   ├── ${op_name}_tiling_${sub_case}.cpp       # Optional. Tiling optimization for certain sub-scenarios. ${sub_case} represents the sub-scenario, such as ${op_name}_tiling_arch35 for the arch35 architecture. If the file does not exist, it indicates the operator has no specific Tiling strategy for the corresponding sub-scenario. Note: the Tiling implementation file name must contain the `_tiling` identifier to be recognized by the compilation system and participate in compilation
│   │   │   ├── ${op_name}_tiling_${sub_case}.h         # Optional. Header file used by the Tiling implementation in the ${sub_case} sub-scenario
│   │   │   ├── ${op_name}_aicpu_infershape.cpp         # Optional. InferShape implementation in the AI CPU scenario
│   │   │   └── op_api                                  # Operator aclnn implementation file directory
│   │   │       ├── aclnn_${op_name}.cpp                # Operator aclnn API implementation file
│   │   │       ├── aclnn_${op_name}.h                  # Operator aclnn API implementation header file
│   │   │       ├── ${op_name}.cpp                      # Operator l0 API implementation file
│   │   │       └── ${op_name}.h                        # Operator l0 API implementation header file
│   │   └── tests                                       # Operator test case directory
│   │       ├── CMakeLists.txt
│   │       └── ut                                      # UT test case
│   │           ├── CMakeLists.txt                      # UT use case CMakeList file
│   │           └── op_host                             # op_host test case directory
│   │               ├── CMakeLists.txt
│   │               ├── test_aclnn_${op_name}.cpp       # Operator aclnn test case file
│   │               └── test_${op_name}_infershape.cpp  # Operator InferShape test case file
│   └── ...
├── docs                                                # Project related documentation directory
│   ├── QUICKSTART.md                                   # Quick start guide
│   ├── README.md                                       # Documentation overview
│   ├── en                                              # English documentation directory
│   └── zh                                              # Chinese documentation directory
│       ├── context                                     # Basic concepts and context documentation (data type, data structure, directory structure, etc.)
│       ├── debug                                       # Debugging related documentation
│       ├── develop                                     # Development guide (AI Core, AI CPU, graph development)
│       ├── figures                                     # Documentation image resources
│       ├── invocation                                  # Operator call description
│       ├── op_api_list.md                              # op_api API list
│       └── op_list.md                                  # Operator list
├── examples                                            # End-to-end operator development and call examples
│   ├── add_example                                     # AI Core operator example directory
│   │   ├── CMakeLists.txt                              # Operator compilation configuration file
│   │   ├── README.md                                   # Example introduction document
│   │   ├── examples                                    # Operator usage example directory
│   │   ├── op_graph                                    # Operator graph construction related directory
│   │   ├── op_host                                     # Operator information library, Tiling, InferShape related implementation directory
│   │   ├── op_kernel                                   # Operator Kernel directory
│   │   └── tests                                       # Operator test case directory
│   ├── add_example_aicpu                               # AI CPU operator example directory
│   │   ├── CMakeLists.txt                              # Operator compilation configuration file
│   │   ├── README.md                                   # Example introduction document
│   │   ├── examples                                    # Operator usage example directory
│   │   ├── op_graph                                    # Operator graph construction related directory
│   │   ├── op_host                                     # Operator information library, InferShape related implementation
│   │   ├── op_kernel_aicpu                             # Operator Kernel directory
│   │   └── tests                                       # Operator test case directory
│   ├── fast_kernel_launch_example                      # Lightweight, high-performance operator development project template
│   │   ├── ascend_ops                                  # Example operator implementation directory
│   │   ├── cmake                                       # Build-related cmake script directory
│   │   ├── CMakeLists.txt                              # Operator compilation configuration file
│   │   ├── csrc                                        # C/C++ extension source code directory
│   │   ├── README.md                                   # Lightweight, high-performance operator development project description
│   │   ├── requirements.txt
│   │   ├── setup.py                                    # Build script
│   │   └── tests                                       # Test case directory
│   ├── CMakeLists.txt
│   └── README.md                                       # Project example introduction document
├── experimental                                        # User custom operator storage directory
│   └── reliability                                     # User-developed reliability operator directory
│       └── CMakeLists.txt
├── scripts                                             # Script directory, containing custom operator and Kernel build related configuration files
│   ├── ci                                              # CI continuous integration script
│   │   ├── gen_ops_soc.py                              # Operator SoC information generation script
│   │   └── ops_run_repackage.sh                        # Operator run repackaging script
│   ├── custom                                          # Custom operator installation script
│   │   ├── install.sh                                  # Installation script
│   │   └── upgrade.sh                                  # Upgrade script
│   ├── kernel                                          # Kernel build related script
│   │   ├── binary_config                               # Binary configuration file directory (ascendc_config.json, etc.)
│   │   └── binary_script                               # Binary build script directory (build, packaging, information generation, etc.)
│   ├── opgen                                           # Operator code generation tool
│   │   ├── template                                    # Operator project template (add_example, add_example_aicpu)
│   │   └── opgen_standalone.py                         # Standalone operator generation script
│   ├── package                                         # Packaging related script
│   │   ├── common                                      # Packaging common module (configuration, Python/Shell tools)
│   │   ├── latest_manager                              # Latest version management script
│   │   ├── module                                      # Packaging module definition
│   │   ├── ops_ras                                     # ops-ras dedicated packaging configuration
│   │   └── package.py                                  # Packaging entry script
│   └── util                                            # Build tool script directory
│       ├── ascendc_bin_param_build.py                  # Ascend C binary parameter build
│       ├── ascendc_gen_options.py                      # Ascend C compilation option generation
│       ├── ascendc_impl_build.py                       # Ascend C implementation build
│       ├── ascendc_ops_config.py                       # Ascend C operator configuration
│       ├── ascendc_replay_build.py                     # Ascend C replay build
│       ├── build_opp_kernel_static.py                  # OPP Kernel static library build
│       ├── code_channel_infer.py                       # Code channel inference
│       ├── const_var.py                                # Constant variable definition
│       ├── dependency_parser.py                        # Dependency parsing
│       ├── gen_version_info.sh                         # Version information generation
│       ├── generate_cpp_cov.sh                         # C++ coverage generation
│       ├── get_opfile_from_opsinfo.py                  # Obtain files from operator information
│       ├── insert_op_info.py                           # Insert operator information
│       ├── insert_simplified_keys.py                   # Insert simplified keys
│       ├── kernel_entry.py                             # Kernel entry processing
│       ├── merge_aicpu_info_json.sh                    # Merge AI CPU information JSON
│       ├── merge_proto.py                              # Merge Proto files
│       ├── modify_gen_aclnn_static.py                  # Modify aclnn static library generation
│       ├── opdesc_parser.py                            # Operator description parsing
│       ├── parse_changed_files.py                      # Parse change files
│       ├── parse_compile_changed_files.py              # Parse compilation change files
│       ├── parse_ini_to_json.py                        # INI to JSON
│       ├── replay_codegen.py                           # Replay code generation
│       └── tiling_data_def_build.py                    # TilingData definition build
├── tests                                               # Project-level test directory
│   ├── requirements.txt                                # Third-party components that test cases depend on
│   └── ut                                              # UT use case project
│       ├── CMakeLists.txt                              # UT project CMakeList script
│       ├── empty.cpp                                   # Empty file, used as a CMake compilation placeholder
│       ├── common                                      # Common code used in the UT project
│       │   ├── CMakeLists.txt
│       │   ├── any_value.h                             # Generic value type tool
│       │   ├── infer_shape_context_faker.cpp/h         # InferShape context Mock
│       │   ├── infer_datatype_context_faker.cpp/h      # InferDataType context Mock
│       │   ├── infershape_test_util.cpp/h              # InferShape test tool
│       │   ├── tiling_context_faker.cpp/h              # Tiling context Mock
│       │   ├── tiling_parse_context_faker.cpp/h        # Tiling parsing context Mock
│       │   ├── ut_op_common.cpp/h                      # UT common test case
│       │   ├── ut_op_util.cpp/h                        # UT common tool
│       │   └── ...
│       ├── op_api                                      # op_api test project
│       │   ├── CMakeLists.txt
│       │   ├── op_api_ut_common                        # op_api UT common module
│       │   │   ├── inc                                 # Common header file (tensor_desc, array_desc, etc.)
│       │   │   └── src                                 # Common implementation
│       │   ├── stub                                    # op_api test Stub implementation
│       │   └── ut_main.cpp                             # op_api test entry
│       ├── op_host                                     # op_host test project
│       │   ├── CMakeLists.txt
│       │   └── test_op_host_main.cpp                   # op_host test entry
│       ├── op_kernel                                   # op_kernel test project
│       │   ├── CMakeLists.txt
│       │   ├── data_utils.cpp/h                        # Data tool
│       │   ├── scripts                                 # Test script (tiling header file generation, etc.)
│       │   └── test_op_kernel_main.cpp                 # op_kernel test entry
│       └── op_kernel_aicpu                             # op_kernel_aicpu test project
│           ├── CMakeLists.txt
│           ├── stub                                    # AI CPU test Stub implementation
│           ├── utils                                   # AI CPU test tool (file reading, test helper, etc.)
│           └── test_op_kernel_aicpu_main.cpp           # op_kernel_aicpu test entry
├── third_party                                         # Third-party dependency source code directory
│   ├── abseil-cpp                                      # abseil-cpp library source code
│   ├── ascend_protobuf                                 # protobuf library source code
│   └── pkg                                             # Other third-party dependency packages
├── .clang-format                                       # Code formatting configuration file
├── CMakeLists.txt                                      # Project CMakeList entry
├── CONTRIBUTING.md                                     # Project contribution guide file
├── LICENSE                                             # Project open-source license information
├── OAT.xml                                             # Configuration script used by the code repository tool to check whether the License is compliant
├── README.md                                           # Project overview introduction document
├── SECURITY.md                                         # Project security declaration file
├── Third_Party_Open_Source_Software_Notice             # Third-party open-source software notice
├── build.sh                                            # Project compilation script
├── classify_rule.yaml                                  # Component division information
├── install_deps.sh                                     # Project dependency package installation script
├── requirements.txt                                    # Project third-party dependency packages
└── version.info                                        # Project version information
```
