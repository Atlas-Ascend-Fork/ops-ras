# ObfuscationCalculate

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

> - The table above is consistent with the product support in [aclnnObfuscationCalculate](docs/aclnnObfuscationCalculate_en.md) and [aclnnObfuscationCalculateV2](docs/aclnnObfuscationCalculateV2_en.md) in this repository; neither document covers Ascend 960PR&960DT products, so this item is to be confirmed.

## Function Description

- Operator function: sends the input tensor `x` to the PMCC (Privacy&Model Confidential Computing) obfuscation engine, where the engine CA invokes the TA to obfuscate the tensor and returns the obfuscated result tensor `y` with the same shape as `x`. The hardware unit is AI CPU.
- Computation flow:
  1. Validates the input/output tensors and attributes: `fd`, `x`, `param` and `y` are not null, the `cmd` and `obf_coefficient` attributes exist, `obf_coefficient` is in (0.0, 1.0], the dtype of `x` is one of FLOAT, FLOAT16, BFLOAT16 and INT8, and `param` is not less than 0.
  2. Computes `obfColumnLen`, the number of elements of each column that take part in obfuscation, as `ceil(param * obf_coefficient)`.
  3. When `obf_coefficient` is 1.0, the whole tensor is used as the data to be obfuscated; otherwise the first `obfColumnLen` elements of each column are extracted from `x` to build the data to be obfuscated.
  4. Through the unix socket connection specified by the input `fd`, serializes the data to be obfuscated with the message header "4-byte message type (fixed to 2) + 4-byte msgTotalSize" and the message header "4-byte cmd + 4-byte columnLen + 4-byte inputDataBytes", and sends it to the engine in chunks of at most 40 MB; after each chunk is sent, the length, the CA status code, the returned data length and the returned data are read back in turn, and a non-zero status code or an out-of-range length is treated as a failure.
  5. Writes the obfuscated data read back to `y`: in whole-tensor mode the data is copied directly; in per-column mode the first `obfColumnLen` elements of each column are written back and the remaining elements of each column keep the original values in `x`.
- Implementation ownership: the AI CPU implementation in the open-source `ops-ras` repository is located in [op_kernel_aicpu](op_kernel_aicpu/). Whether it enters the built-in package is controlled per operator by the `obfuscation_calculate=ON` switch in `cmake/config/aicpu_builtin_package_manifest.cmake`; when the operator is not listed, the canndev built-in implementation continues to be used at runtime. This migration adds no `op_graph` or `op_host` (infershape) implementation; neither the canndev source nor the CANN installation package provides a graph-mode operator prototype (proto) for this operator, so this PR **does not provide graph-mode invocation** and supports only the aclnn path.

## Parameter Description

| Parameter | Input/Output | Description | Data Type | Data Format |
| :--- | :--- | :--- | :--- | :--- |
| fd | Input | unix socket descriptor returned by the resource initialization of ObfuscationSetup, with shape [1]. | INT32 | ND |
| x | Input | Tensor to be obfuscated; empty tensors are not supported. | FLOAT, FLOAT16, BFLOAT16, INT8 | ND |
| param | Input | Column length parameter, indicating the number of elements in each column; the value is not less than 0, and column splitting requires the total number of elements to be divisible by this value. | INT32 | ND |
| y | Output | Obfuscated tensor, with the same shape and data type as `x`; empty tensors are not supported. | FLOAT, FLOAT16, BFLOAT16, INT8 | ND |

The operator also carries the following attributes. The AI CPU operator information library does not record attributes, so they are not declared in the opdef:

- `cmd`: obfuscation command ID; only 1 is supported in the current version.
- `obf_coefficient`: obfuscation coefficient, in the range (0.0, 1.0], indicating the proportion of elements in each column that take part in obfuscation; when it is 1.0, the whole tensor takes part in obfuscation.

## Precautions

- Running depends on the PMCC obfuscation engine peer service on the NPU-internal localhost: `ObfuscationSetup` connects to `/home/HwHiAiUser/kms_proxy/pmcc_obf_socket` and `/tmp/pmcc_obf_socket` in turn; when the peer is not ready, `ObfuscationSetup` fails to establish the connection, and the socket send/receive of `ObfuscationCalculate` also fails and returns an internal error.
- This operator must be used together with `ObfuscationSetup`: first call `ObfuscationSetup` to complete resource initialization and obtain the descriptor `fd`, then call `ObfuscationCalculate` several times to process tensors, and finally call `ObfuscationSetup` with `cmd = 16` to release the descriptor.
- `x` and `y` must be provided together, and the data size of `y` must not be smaller than that of `x`; `param` must satisfy that both the data size and the total number of elements are divisible by it, otherwise the operator returns an invalid-parameter error.
- All tensors of this operator are in `ND` format and no data type dispatch is performed; the dtype of `x` / `y` is only used to determine the element size, and the data is processed byte by byte.
- The open-source repository provides no infershape / op_graph implementation; neither CANN nor canndev provides a graph-mode operator prototype for this operator, so graph-mode invocation is not supported and only the aclnn API is supported.
- The open-source repository provides only the AI CPU implementation. Whether it enters the built-in package is controlled by the `obfuscation_calculate=ON` switch in `cmake/config/aicpu_builtin_package_manifest.cmake`; when it is off, the canndev built-in implementation continues to be used.

## Invocation Description

| Invocation Method | Sample Code | Description |
| :--- | :--- | :--- |
| aclnn API | - | Invoked through [aclnnObfuscationCalculate](docs/aclnnObfuscationCalculate_en.md) and [aclnnObfuscationCalculateV2](docs/aclnnObfuscationCalculateV2_en.md); no aclnn sample code is provided in this repository yet. |
| GE graph mode | - | Not supported. Neither CANN nor canndev provides a graph-mode operator prototype (`REG_OP`) for this operator, and this PR provides no graph-mode sample; if graph mode is required, `op_graph/*_proto.h` and an infershape implementation must be added separately. |
| PyTorch API | - | Not involved. |

## Custom Package Installation

- This operator has no tiling target. Following the existing convention in `cmake/package.cmake` (consistent with ops-nn / ops-math / ops-transformer), the custom package does not pack `libcust_opmaster_rt2.0.so`.
- The CANN installation script validates this library as a mandatory shared library, so an AICPU-only custom package must be installed with `--force` to skip the shared library check:
  `./<package>.run --quiet --nox11 --install-path=<CANN installation path> --force`

## References

- [aclnnObfuscationCalculate](docs/aclnnObfuscationCalculate_en.md)
- [aclnnObfuscationCalculateV2](docs/aclnnObfuscationCalculateV2_en.md)
