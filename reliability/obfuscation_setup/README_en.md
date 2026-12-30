# ObfuscationSetup

English | [简体中文](./README.md)

## Product Support

| Product | Supported |
| :--- | :---: |
| <term>Ascend 960PR&960DT products</term> | To be confirmed |
| <term>Ascend 950PR&950DT products</term> | × |
| <term>Atlas A3 products</term> | × |
| <term>Atlas A2 products</term> | √ |
| <term>Atlas 200I/500 A2 inference products</term> | × |
| <term>Atlas inference products</term> | √ |
| <term>Atlas training products</term> | × |

> - The table above is consistent with the product support in [aclnnObfuscationSetup](docs/aclnnObfuscationSetup_en.md) and [aclnnObfuscationSetupV2](docs/aclnnObfuscationSetupV2_en.md) in this repository; neither document covers Ascend 960PR&960DT products, so this item is to be confirmed.

## Function Description

- Operator function: initializes and releases the resources of the PMCC (Privacy&Model Confidential Computing) model obfuscation engine. The hardware unit is AI CPU.
  - Resource initialization (`cmd` set to 1 or 2): establishes a unix socket connection with the obfuscation engine CA, delivers the setup configuration (data type, hidden size, tp rank, model/data obfuscation seed id, thread number, precision mode, obfuscation coefficient) to the CA/TA, and writes the socket descriptor to the output `fd`.
  - Resource release (`cmd` set to 16): closes the socket descriptor specified by the input `fd_to_close`.
- Computation flow:
  1. Validates the input tensors, the `cmd` attribute, and the tensor data pointers; when `cmd == 16`, closes `fd_to_close` and returns directly.
  2. Reads `tp_rank`, then calls `socket/connect` to try `/home/HwHiAiUser/kms_proxy/pmcc_obf_socket` and `/tmp/pmcc_obf_socket` in turn.
  3. Serializes the setup configuration as "4-byte message type + 4-byte configuration length + configuration body" and sends it to the peer, then reads back the length and status code returned by the peer; a non-zero status code is treated as a failure.
- Implementation ownership: the AI CPU implementation in the open-source `ops-ras` repository is located in [op_kernel_aicpu](op_kernel_aicpu/). Whether it enters the built-in package is controlled per operator by the `obfuscation_setup=ON` switch in `cmake/config/aicpu_builtin_package_manifest.cmake`; when the operator is not listed, the canndev built-in implementation continues to be used at runtime. This migration adds no `op_graph` or `op_host` (infershape) implementation; neither the canndev source nor the CANN installation package provides a graph-mode operator prototype (proto) for this operator, so this PR **does not provide graph-mode invocation** and supports only the aclnn path.

## Parameter Description

| Parameter | Input/Output | Description | Data Type | Data Format |
| :--- | :--- | :--- | :--- | :--- |
| fd_to_close | Input | Socket descriptor to be closed; when `cmd` is 16, fill in the fd returned by initialization, otherwise fill in 0. | INT32 | ND |
| data_type | Input | Tensor data type ID, in the range {0, 1, 2, 27}, indicating FLOAT, FLOAT16, INT8, and BF16 respectively; valid only when `cmd` is 1 or 2, otherwise fill in 0. | INT32 | ND |
| hidden_size | Input | Hidden size, in the range [1, 10000]; valid only when `cmd` is 1 or 2, otherwise fill in 0. | INT32 | ND |
| tp_rank | Input | TP rank, in the range [0, 1024]; valid only when `cmd` is 1 or 2, otherwise fill in 0. | INT32 | ND |
| model_obf_seed_id | Input | Model obfuscation seed id, used by the TA to query the model obfuscation seed from TEE KMC; valid only when `cmd` is 1 or 2, otherwise fill in 0. | INT32 | ND |
| data_obf_seed_id | Input | Data obfuscation seed id, used by the TA to query the data obfuscation seed from TEE KMC; valid only when `cmd` is 1 or 2, otherwise fill in 0. | INT32 | ND |
| fd | Output | Socket descriptor returned by resource initialization, with shape [1]; empty tensors are not supported. | INT32 | ND |

The operator also carries the following attributes. The AI CPU operator information library does not record attributes, so they are not declared in the opdef:

- `cmd`: setup command ID, in {1, 2, 16}. 1 indicates resource initialization in normal mode, 2 indicates resource initialization in high-precision mode, and 16 indicates resource release.
- `thread_num`: number of threads used by the CA/TA for obfuscation, in {1, 2, 3, 4, 5, 6}; valid only when `cmd` is 1 or 2, otherwise fill in 0.
- `obf_coefficient`: obfuscation coefficient, in the range (0.0, 1.0]; valid only when `cmd` is 1 or 2, otherwise fill in 0.0. It participates in the computation `dim = ceil(hidden_size * obf_coefficient)`, which is then delivered to the engine.

## Precautions

- Running depends on the PMCC obfuscation engine peer service on the NPU-internal localhost: the operator connects to `/home/HwHiAiUser/kms_proxy/pmcc_obf_socket` and `/tmp/pmcc_obf_socket` in turn, and returns an internal error when the peer is not ready.
- All input and output tensors of this operator are `INT32` in `ND` format, and no data type dispatch is performed; the shape of the output `fd` is fixed to [1]. The open-source repository provides no infershape / op_graph implementation; neither CANN nor canndev provides a graph-mode operator prototype for this operator, so graph-mode invocation is not supported.
- The socket descriptor returned on success when `cmd` is 1 or 2 must be released by calling this operator once more with `cmd = 16`; otherwise the descriptor leaks.
- The open-source repository provides only the AI CPU implementation. Whether it enters the built-in package is controlled by the `obfuscation_setup=ON` switch in `cmake/config/aicpu_builtin_package_manifest.cmake`; when it is off, the canndev built-in implementation continues to be used.

## Invocation Description

| Invocation Method | Sample Code | Description |
| :--- | :--- | :--- |
| aclnn API | - | Invoked through [aclnnObfuscationSetup](docs/aclnnObfuscationSetup_en.md) and [aclnnObfuscationSetupV2](docs/aclnnObfuscationSetupV2_en.md); no aclnn sample code is provided in this repository yet. |
| GE graph mode | - | Not supported. Neither CANN nor canndev provides a graph-mode operator prototype (`REG_OP`) for this operator, and this PR provides no graph-mode sample; if graph mode is required, `op_graph/*_proto.h` and an infershape implementation must be added separately. |
| PyTorch API | - | Not involved. |

## Custom Package Installation

- This operator has no tiling target. Following the existing convention in `cmake/package.cmake` (consistent with ops-nn / ops-math / ops-transformer), the custom package does not pack `libcust_opmaster_rt2.0.so`.
- The CANN installation script validates this library as a mandatory shared library, so an AICPU-only custom package must be installed with `--force` to skip the shared library check:
  `./<package>.run --quiet --nox11 --install-path=<CANN installation path> --force`

## References

None
