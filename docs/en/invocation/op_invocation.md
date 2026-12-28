# Operator Call Modes

<!-- md-trans-meta sourceCommit=unknown translatedAt=2026-12-16T12:52:55.892Z pushedAt=2026-12-17T06:47:53.044Z nl=2 -->

## Overview

Operators can be called in multiple modes. This chapter uses the `AddExample` operator call as an example to describe the operator call and execution process in detail.

> Note: The aclnn API mode is recommended. If this mode is not supported, call the operator in graph construction mode.

- aclnn call **(recommended)**: Call the operator through the aclnnXxx API mode (a set of C language APIs that do not require IR definition).
- Graph mode call: Call the operator in IR (Intermediate Representation) graph construction mode.

## aclnn Call

### Call Process

![Schematic diagram](../figures/aclnn_call.png)

### Example Code

The example code for calling the `AddExample` operator through the aclnn API is as follows (for the detailed code, see [test_aclnn_add_example.cpp](../../../examples/add_example/examples/test_aclnn_add_example.cpp)). It is **for reference only**. The call process of other operator APIs is similar. Replace with the actual aclnn API. Before the call, set the environment variables according to the environment installation prompt.

Note: If you need to call other operators in this project, access the test\_aclnn\_\$\{op\_name\}.cpp under the `examples` directory of the corresponding operator. \$\{op\_name\} represents the operator name.

```Cpp
int main()
{
    // 1. Call acl to initialize the device/stream.
    int32_t deviceId = 0;
    aclrtStream stream;
    auto ret = Init(deviceId, &stream);
    CHECK_RET(ret == ACL_SUCCESS, LOG_PRINT("Init acl failed. ERROR: %d\n", ret); return ret);

    // 2. Construct the input and output. Custom construction is needed according to the API.
    aclTensor* selfX = nullptr;
    void* selfXDeviceAddr = nullptr;
    std::vector<int64_t> selfXShape = {32, 4, 4, 4};
    std::vector<float> selfXHostData(2048, 1);
    ret = CreateAclTensor(selfXHostData, selfXShape, &selfXDeviceAddr, aclDataType::ACL_FLOAT, &selfX);
    CHECK_RET(ret == ACL_SUCCESS, return ret);

    aclTensor* selfY = nullptr;
    void* selfYDeviceAddr = nullptr;
    std::vector<int64_t> selfYShape = {32, 4, 4, 4};
    std::vector<float> selfYHostData(2048, 1);
    ret = CreateAclTensor(selfYHostData, selfYShape, &selfYDeviceAddr, aclDataType::ACL_FLOAT, &selfY);
    CHECK_RET(ret == ACL_SUCCESS, return ret);

    aclTensor* out = nullptr;
    void* outDeviceAddr = nullptr;
    std::vector<int64_t> outShape = {32, 4, 4, 4};
    std::vector<float> outHostData(2048, 1);
    ret = CreateAclTensor(outHostData, outShape, &outDeviceAddr, aclDataType::ACL_FLOAT, &out);
    CHECK_RET(ret == ACL_SUCCESS, return ret);

    // 3. Call the CANN operator library API. Modify it to the specific API name.
    uint64_t workspaceSize = 0;
    aclOpExecutor* executor;

    // 4. Call the first-phase API of aclnnAddExample.
    ret = aclnnAddExampleGetWorkspaceSize(selfX, selfY, out, &workspaceSize, &executor);
    CHECK_RET(ret == ACL_SUCCESS, LOG_PRINT("aclnnAddExampleGetWorkspaceSize failed. ERROR: %d\n", ret); return ret);

    // Apply for device memory according to the workspaceSize calculated by the first-phase API.
    void* workspaceAddr = nullptr;
    if (workspaceSize > static_cast<uint64_t>(0)) {
        ret = aclrtMalloc(&workspaceAddr, workspaceSize, ACL_MEM_MALLOC_HUGE_FIRST);
        CHECK_RET(ret == ACL_SUCCESS, LOG_PRINT("allocate workspace failed. ERROR: %d\n", ret); return ret);
    }

    // 5. Call the second-phase API of aclnnAddExample.
    ret = aclnnAddExample(workspaceAddr, workspaceSize, executor, stream);
    CHECK_RET(ret == ACL_SUCCESS, LOG_PRINT("aclnnAddExample failed. ERROR: %d\n", ret); return ret);

    // 6. (Boilerplate) Synchronously wait for the task execution to finish.
    ret = aclrtSynchronizeStream(stream);
    CHECK_RET(ret == ACL_SUCCESS, LOG_PRINT("aclrtSynchronizeStream failed. ERROR: %d\n", ret); return ret);

    // 7. Obtain the output value. Copy the result from the device memory to the host. Modify it according to the specific API definition.
    PrintOutResult(outShape, &outDeviceAddr);

    // 8. Release aclTensor. Modify it according to the specific API definition.
    aclDestroyTensor(selfX);
    aclDestroyTensor(selfY);
    aclDestroyTensor(out);

    // 9. Release device resources.
    aclrtFree(selfXDeviceAddr);
    aclrtFree(selfYDeviceAddr);
    aclrtFree(outDeviceAddr);
    if (workspaceSize > static_cast<uint64_t>(0)) {
        aclrtFree(workspaceAddr);
    }
    aclrtDestroyStream(stream);
    aclrtResetDevice(deviceId);

    // 10. Deinitialize acl.
    aclFinalize();
    return 0;
}
```

### Compile and Run

> Note: For operators already implemented in the project (non-custom operators), directly run the operator through build.sh under the root directory. For details, see [Local Verification](./quick_op_invocation.md#local-verification).

1. Prerequisites.
   Refer to [Compile and Execute](./quick_op_invocation.md#compile-and-execute) in this project to complete the compilation and deployment of the target operator.

2. Create the CMakeLists file.

   Create the CMakeLists file in the same-level directory of test\_aclnn\_\$\{op\_name\}.cpp. Take the `AddExample` operator as an example. The example is as follows. Modify according to the actual situation.

    ```bash
   cmake_minimum_required(VERSION 3.14)
   # Set the project name.
   project(ACLNN_EXAMPLE)

   # Set the C++ compilation standard.
   add_compile_options(-std=c++11)

   # Set the compilation output directory to the bin folder under the current directory.
   set(CMAKE_RUNTIME_OUTPUT_DIRECTORY  "./bin")

   # Set the compilation options for debug and release modes.
   set(CMAKE_CXX_FLAGS_DEBUG "-fPIC -O0 -g -Wall")
   set(CMAKE_CXX_FLAGS_RELEASE "-fPIC -O2 -Wall")

   # Obtain the LD_LIBRARY_PATH environment variable.
   if(NOT DEFINED ENV{LD_LIBRARY_PATH})
       message(FATAL_ERROR "LD_LIBRARY_PATH environment variable is not set")
   endif()
   set(LD_LIB_PATH "$ENV{LD_LIBRARY_PATH}")

   # Split the path list and find the path containing /vendors/ (only custom operators need).
   string(REPLACE ":" ";" LD_LIB_LIST "${LD_LIB_PATH}")
   set(TARGET_PATH "")
   foreach(path ${LD_LIB_LIST})
       # Match the path containing /vendors/ (regardless of position).
       if(path MATCHES "/vendors/")
           set(TARGET_PATH "${path}")
           break()
       endif()
   endforeach()
   if(NOT TARGET_PATH)
       message(FATAL_ERROR "No path containing /vendors/ found in LD_LIBRARY_PATH")
   endif()
   if(TARGET_PATH MATCHES "/vendors/([^/]+)")
       set(TARGET_SUBDIR "${CMAKE_MATCH_1}")
   else()
       message(FATAL_ERROR "No direct subdirectory of /vendors/ found in path ${TARGET_PATH}")
   endif()

   # Add the executable file (replace with actual operator executable file). Specify the *.cpp file for the operator call.
   add_executable(test_aclnn_add_example
   test_aclnn_add_example.cpp)

   # ASCEND_PATH (CANN software package directory, modify according to the actual path).
   if(NOT "$ENV{ASCEND_HOME_PATH}" STREQUAL "")
       set(ASCEND_PATH $ENV{ASCEND_HOME_PATH})
   else()
       set(ASCEND_PATH "/usr/local/Ascend/cann")
   endif()

   # Set the header file path.
   set(INCLUDE_BASE_DIR "${ASCEND_PATH}/include")
   include_directories(
       ${INCLUDE_BASE_DIR}
       ${ASCEND_PATH}/opp/vendors/${TARGET_SUBDIR}/op_api/include        # Only custom operators need.
       # ${INCLUDE_BASE_DIR}/aclnn                                   # Only built-in operators need.
   )
   include_directories(
       ${INCLUDE_BASE_DIR}
   )

   # Link the dynamic library required for linking.
   target_link_libraries(test_aclnn_add_example PRIVATE             # Replace with actual operator executable file.
       ${ASCEND_PATH}/lib64/libascendcl.so
       ${ASCEND_PATH}/lib64/librasopbase.so
       ${ASCEND_PATH}/opp/vendors/${TARGET_SUBDIR}/op_api/lib/libcust_opapi.so   # Only custom operators need.
       # ${ASCEND_PATH}/lib64/libopapi_ras.so    # Only built-in operators need.
   )

   # Install the target file to the bin directory.
   install(TARGETS test_aclnn_add_example DESTINATION ${CMAKE_RUNTIME_OUTPUT_DIRECTORY})
    ```

3. Create a run.sh file.

    Create the run.sh file in the same-level directory of test\_aclnn\_\$\{op\_name\}.cpp. Take the `AddExample` operator as an example. The example is as follows. Modify according to the actual situation.

    ```bash
    if [ -n "$ASCEND_INSTALL_PATH" ]; then
        _ASCEND_INSTALL_PATH=$ASCEND_INSTALL_PATH
    elif [ -n "$ASCEND_HOME_PATH" ]; then
        _ASCEND_INSTALL_PATH=$ASCEND_HOME_PATH
    else
        _ASCEND_INSTALL_PATH="/usr/local/Ascend/cann"
    fi

    source ${_ASCEND_INSTALL_PATH}/bin/setenv.bash

    rm -rf build
    mkdir -p build
    cd build
    cmake ../ -DCMAKE_CXX_COMPILER=g++ -DCMAKE_SKIP_RPATH=TRUE
    make
    cd bin
    ./test_aclnn_add_example            # Replace with the actual operator executable file name.
    ```

4. Run the run.sh file.
    Run the following command in the directory where the run.sh file is located:

   ```bash
   bash run.sh
   ```

    By default, the executable file test\_aclnn\_add\_example is generated under the current execution path `/build/bin`. The execution result is as follows:

   ```bash
   mean result[2046] is 2.000000
   mean result[2047] is 2.000000
   ```

## Call in graph mode

### Call Process

![Schematic diagram](../figures/IR_call.png)

### Example Code

The example code for calling the `AddExample` operator in graph mode is as follows (for the detailed code, see [test_geir_add_example.cpp](../../../examples/add_example/examples/test_geir_add_example.cpp)). It is **for reference only**. The call process of other operators is similar. Replace with the actual operator prototype.

If you need to call other operators in this project, access the test\_geir\_\$\{op\_name\}.cpp under the `examples` directory of the corresponding operator. $\{op\_name\} represents the operator name.

```CPP
int main() {
    // 1. Create a graph object.
    Graph graph(graphName);

    // 2. Initialize the global graph compilation options.
    Status ret = ge::GEInitialize(globalOptions);

    // 3. Create an AddExample operator instance.
    auto add1 = op::AddExample("add1");

    // 4. Define the graph input and output vectors.
    std::vector<Operator> inputs{};
    std::vector<Operator> outputs{};

    // 5. Prepare the input data.
    std::vector<int64_t> xShape = {32,4,4,4};
    // Process variable assignment through macro expansion.
    ADD_INPUT(1, x1, inDtype, xShape);
    ADD_INPUT(2, x2, inDtype, xShape);
    ADD_OUTPUT(1, y, inDtype, xShape);

    outputs.push_back(add1);

    // 6. Set the input operator and output operator of the graph object.
    graph.SetInputs(inputs).SetOutputs(outputs);

    // 7. Create a session object.
    ge::Session* session = new Session(buildOptions);

    // 8. Add the graph to the session.
    ret = session->AddGraph(graphId, graph, graphOptions);

    // 9. Run the graph.
    ret = session->RunGraph(graphId, input, output);

    // 10. Release resources.
    GEFinalize();

    return 0;
}
```

### Compile and Run

> Note: For operators already implemented in the project (non-custom operators), directly run the operator through build.sh under the root directory. For details, see [Local Verification](./quick_op_invocation.md#local-verification).

1. Prerequisites.
   Refer to [Compile and Execute](./quick_op_invocation.md#compile-and-execute) in this project to complete the compilation and deployment of the target operator.

2. Create the CMakeLists file.

   Create the CMakeLists file in the same-level directory of test\_geir\_\$\{op\_name\}.cpp. Take the `AddExample` operator as an example. The example is as follows. Modify according to the actual situation.

    ```bash
   cmake_minimum_required(VERSION 3.14)

   # Set the project name.
   project(GE_IR_EXAMPLE)

   if(NOT "$ENV{ASCEND_OPP_PATH}" STREQUAL "")
       get_filename_component(ASCEND_PATH $ENV{ASCEND_OPP_PATH} DIRECTORY)
   elseif(NOT "$ENV{ASCEND_HOME_PATH}" STREQUAL "")
       set(ASCEND_PATH $ENV{ASCEND_HOME_PATH})
   else()
       set(ASCEND_PATH "/usr/local/Ascend/cann")
   endif()

   set(FWK_INCLUDE_DIR "${ASCEND_PATH}/compiler/include")

   message(STATUS "ASCEND_PATH: ${ASCEND_PATH}")

   file(GLOB files CONFIGURE_DEPENDS
        test_geir_add_example.cpp
   )

   # Add the executable file (replace with actual operator executable file).
   add_executable(test_geir_add_example ${files})

   find_library(GRAPH_LIBRARY_DIR libgraph.so "${ASCEND_PATH}/x86_64-linux/lib64")
   find_library(GE_RUNNER_LIBRARY_DIR libge_runner.so "${ASCEND_PATH}/x86_64-linux/lib64")
   find_library(GRAPH_BASE_LIBRARY_DIR libgraph_base.so "${ASCEND_PATH}/x86_64-linux/lib64")
   find_library(GRAPH_BASE_LIBRARY_DIR libge_compiler.so "${ASCEND_PATH}/x86_64-linux/lib64")

   # Link the dynamic library required for linking.
   target_link_libraries(test_geir_add_example PRIVATE
        ${GRAPH_LIBRARY_DIR}
        ${GE_RUNNER_LIBRARY_DIR}
        ${GRAPH_BASE_LIBRARY_DIR}
        ${GE_COMPILER_DIR}
   )

   # Set the header file path.
   target_include_directories(test_geir_add_example PRIVATE
        ${FWK_INCLUDE_DIR}/graph/
        ${FWK_INCLUDE_DIR}/ge/
        ${ASCEND_PATH}/opp/built-in/op_proto/inc/
        ${CMAKE_CURRENT_SOURCE_DIR}
        ${ASCEND_PATH}/compiler/include
        ${ASCEND_PATH}/x86_64-linux/include/graph/
        ${ASCEND_PATH}/x86_64-linux/include/ge/
        ${ASCEND_PATH}/x86_64-linux/include/
   )
    ```

3. Create a run.sh script.

   Create the run.sh file in the same-level directory of test\_geir\_\$\{op\_name\}.cpp. Take the `AddExample` operator as an example. The example is as follows. Modify according to the actual situation.

    ```bash
    if [ -n "$ASCEND_INSTALL_PATH" ]; then
        _ASCEND_INSTALL_PATH=$ASCEND_INSTALL_PATH
    elif [ -n "$ASCEND_HOME_PATH" ]; then
        _ASCEND_INSTALL_PATH=$ASCEND_HOME_PATH
    else
        _ASCEND_INSTALL_PATH="/usr/local/Ascend/cann"
    fi

    source ${_ASCEND_INSTALL_PATH}/bin/setenv.bash

    rm -rf build
    mkdir -p build
    cd build
    cmake ../ -DCMAKE_CXX_COMPILER=g++ -DCMAKE_SKIP_RPATH=TRUE
    make
    ./test_geir_add_example                  # Replace with the actual operator executable file name.
    ```

4. Run the run.sh script.
    Run the following command in the directory where the run.sh file is located:

    ```bash
    bash run.sh
    ```

    By default, the executable file test\_geir\_add\_example is generated under the current execution path `/build/bin`. The execution result is as follows:

    ```bash
    INFO - [XIR]: Finalize ir graph session success
    ```
