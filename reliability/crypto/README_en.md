# Crypto

English | [简体中文](./README.md)

## Product Support

| Product | Supported |
| :--- | :---: |
| <term>Ascend 960PR&960DT products</term> | To be confirmed |
| <term>Ascend 950PR&950DT products</term> | × |
| <term>Atlas A3 products</term> | √ |
| <term>Atlas A2 products</term> | √ |
| <term>Atlas 200I/500 A2 inference products</term> | × |
| <term>Atlas inference products</term> | × |
| <term>Atlas training products</term> | × |

> - The table above is consistent with the product support in [aclnnCrypto](docs/aclnnCrypto_en.md) in this repository; that document does not cover Ascend 960PR&960DT products, so this item is to be confirmed.

## Function Description

- Operator function: consists of key loading and encryption/decryption; the hardware unit is AI CPU.
  - Key loading (`opConfig.mode = 0`): requests a key from KMS-proxy over UDS according to `key_id`, `alg_type` and `device_id`, and writes the key into the input tensor `key`.
  - Encryption/decryption (`opConfig.mode = 1` for encryption, `2` for decryption): uses the 128-bit key in `key`, selects AES_CTR_128 or AES_GCM_128 according to `opConfig.alg_type` to encrypt or decrypt `inputText`, writes the result into the input/output tensor `outputText`, and writes the authentication tag of AES_GCM_128 into `tag`.
- Computation flow:
  1. Validates the status output `out`, `opConfig` (the length must be 24 bytes and all values must be within the supported ranges) and `key`; when `mode` is not 0, it further validates `inputText`, `outputText` (capacity not smaller than `inputText`), `iv` (not smaller than 16 bytes) and the `tag` required by AES_GCM_128 (not smaller than 16 bytes).
  2. Validates algorithm-specific parameters: the key length is 16, the byte count of `inputText` does not exceed the INT32 upper limit, and when AES_GCM_128 is used for other than key loading, `tag` must not be null.
  3. When `mode = 0`, a unix socket connection to /home/HwHiAiUser/kms_proxy/kmsproxy_uds_socket is established, the "request header + algorithm parameters" message is sent, and the response header and key body are parsed and written back to `key`; otherwise the request is dispatched to AES_CTR_128 / AES_GCM_128 encryption or decryption according to `version` (1 for A2/A3, 2 for A5) and `alg_type`.
  4. On any failure `out[0]` stays 10006 (`CRYPTO_FAILURE`); on success it is set to 0.
- Implementation ownership: the AI CPU implementation in the open-source `ops-ras` repository is located in [op_kernel_aicpu](op_kernel_aicpu/). Whether it enters the built-in package is controlled per operator by the `crypto=ON` switch in `cmake/config/aicpu_builtin_package_manifest.cmake`; when the operator is not listed, the canndev built-in implementation continues to be used at runtime. This migration adds no `op_graph` or `op_host` (infershape) implementation; neither the canndev source nor the CANN installation package provides a graph-mode operator prototype (proto) for this operator, so this PR **does not provide graph-mode invocation** and supports only the aclnn path.

## Parameter Description

| Parameter | Input/Output | Description | Data Type | Data Format |
| :--- | :--- | :--- | :--- | :--- |
| key | Input | Key used for encryption/decryption; the byte count must be 16. When `mode = 0`, it is the target that the key is written into. Empty tensors are not supported. | UINT8 | ND |
| inputText | Input | Plaintext or ciphertext to be encrypted or decrypted, with the same byte count as `outputText`; it may be empty when `mode = 0`. | UINT8, INT8, INT16, INT32, INT64, FLOAT, FLOAT16, BFLOAT16, DOUBLE | ND |
| outputText | Input/Output | Ciphertext or plaintext produced by encryption or decryption, written back into the buffer of this tensor, with a byte count not smaller than `inputText`; it may be empty when `mode = 0`. | Same as inputText | ND |
| iv | Input | Initialization vector used for encryption/decryption, with a byte count not smaller than 16 (AES_GCM_128 uses the first 12 bytes as the nonce); it may be empty when `mode = 0`. | UINT8 | ND |
| opConfig | Input | Operator configuration, structured as `{version, mode, alg_type, key_type, key_id, device_id}`, with 6 elements (24 bytes) in total. Empty tensors are not supported. | UINT32 | ND |
| tag | Input/Output | Authentication tag used for encryption/decryption. When `alg_type = 2` (AES_GCM_128) and `mode` is 1 or 2, it must not be null and its byte count must not be smaller than 16; when `mode = 0` or `alg_type = 1` (AES_CTR_128), it may be empty and is not used. | UINT8 | ND |
| aad | Input/Output | Additional authenticated data; only empty tensors are supported currently, and the operator does not read this parameter. | UINT8 | ND |
| out | Output | Status code: 0 means success, and 10006 means invalid parameters or encryption/decryption failure. The shape is (1); empty tensors are not supported. | UINT32 | ND |

Values and meanings of the `opConfig` fields:

- `version`: operator version, in {1, 2}; 1 is the version that supports A2/A3, and 2 is the version that supports A5.
- `mode`: working mode, in {0, 1, 2}; 0 means loading a key, 1 means encryption, and 2 means decryption.
- `alg_type`: algorithm type, in {1, 2}; 1 means AES_CTR_128 and 2 means AES_GCM_128.
- `key_type`: key type; only 1 is supported currently, meaning that the key is stored in the tensor pointed to by `key`.
- `key_id`: key ID, in the range [0, UINT32_MAX]; it is used to request a key from KMS-proxy only when `mode = 0`.
- `device_id`: device ID, in the range [0, 63]; it is used to request a key from KMS-proxy only when `mode = 0`.

## Precautions

- Key loading depends on the KMS-proxy peer service on the NPU-internal localhost: the operator connects to /home/HwHiAiUser/kms_proxy/kmsproxy_uds_socket through a unix socket, and returns a failure (`out[0] = 10006`) when the peer is not ready. Encryption/decryption (`mode` 1 or 2) with `key_type = 1` does not access this service.
- The length of `opConfig` must be equal to 24 bytes (`sizeof(OpConfig)`), otherwise the operator returns a failure directly; `key_type` supports only 1 currently, the byte count of `key` must be 16, the byte count of `iv` must not be smaller than 16, and the byte count of the AES_GCM_128 `tag` must not be smaller than 16.
- `outputText` is passed in as an input tensor and written in place by the operator; `inputText` and `outputText` must be provided together and the byte count of `outputText` must not be smaller than that of `inputText`; the byte count of `inputText` must not exceed the INT32 upper limit.
- All tensors of this operator are in `ND` format and no data format conversion is performed; the dtype of `inputText` / `outputText` only affects the element count of the tensors, and encryption/decryption is performed on byte counts.
- The open-source repository provides no infershape / op_graph implementation; neither the canndev source nor the CANN installation package provides a graph-mode operator prototype for this operator, so graph-mode invocation is not supported and only the aclnn API is supported; the AI CPU implementation depends on OpenSSL libcrypto and securec.
- The open-source repository provides only the AI CPU implementation. Whether it enters the built-in package is controlled by the `crypto=ON` switch in `cmake/config/aicpu_builtin_package_manifest.cmake`; when it is off, the canndev built-in implementation continues to be used.

## Build Dependencies

- The AI CPU implementation uses OpenSSL `EVP_*` and `RAND_bytes`. The dependency is resolved by `cmake/modules/Findcrypto.cmake` (`find_package(crypto MODULE)`, consistent with the other dependencies in this repository). Resolution has two steps: on the device side (aarch64 cross compilation) the `crypto_static` / `crypto` target exported by the opensdk CMake package is tried first (the canndev side links exactly this target into `libcpu_kernels.so`); when it is not available, `openssl/evp.h` and libcrypto are looked up by file. This repository finally links libcrypto into `libras_aicpu_kernels.so`.
- The OpenSSL location can be specified explicitly: `-DCRYPTO_ROOT=<openssl installation prefix>` (or the environment variable `RAS_CRYPTO_ROOT`), or `-DCRYPTO_INCLUDE_DIR` / `-DCRYPTO_STATIC_LIBRARY` / `-DCRYPTO_SHARED_LIBRARY` directly. The static library `libcrypto.a` is preferred; when `CRYPTO_ROOT` / `RAS_CRYPTO_ROOT` is given explicitly, the opensdk step is skipped.
- On the device side (aarch64 cross compilation), the lookup is restricted to the explicit paths above and the CANN/opensdk paths, and does not fall back to the system default paths, so that a host libcrypto is not linked into the device-side `.so`; when neither step resolves, only a WARNING is printed and the crypto device build is skipped (no op_def is registered, no kernel object is generated and no extra link library is recorded), and the AICPU build and packaging of the other operators are not affected. To get crypto into the package, the device side must provide either the opensdk crypto or an aarch64 libcrypto with headers.
- The results of `find_path` / `find_library` are cached; use different build directories for the device build and the host UT.
- When OpenSSL is not resolved for the host UT (`tests/ut/op_kernel_aicpu`), the crypto kernel sources and test cases are removed from the UT target and a message is printed; the UT of the other operators is not affected.
- Currently `cmake/config/aicpu_builtin_package_manifest.cmake` does not enable `crypto`; the custom package (`ENABLE_CUSTOM`) is not restricted by the manifest but still requires the crypto dependency to be resolvable, otherwise it is skipped as described above (the custom package then contains no crypto).

## Invocation Description

| Invocation Method | Sample Code | Description |
| :--- | :--- | :--- |
| aclnn API | - | Invoked through [aclnnCrypto](docs/aclnnCrypto_en.md); no aclnn sample code is provided in this repository yet. |
| GE graph mode | - | Not supported. Neither CANN nor canndev provides a graph-mode operator prototype (`REG_OP`) for this operator, and this PR provides no graph-mode sample; if graph mode is required, `op_graph/*_proto.h` and an infershape implementation must be added separately. |
| PyTorch API | - | Not involved. |

## Custom Package Installation

- This operator has no tiling target. Following the existing convention in `cmake/package.cmake` (consistent with ops-nn / ops-math / ops-transformer), the custom package does not pack `libcust_opmaster_rt2.0.so`.
- The CANN installation script validates this library as a mandatory shared library, so an AICPU-only custom package must be installed with `--force` to skip the shared library check:
  `./<package>.run --quiet --nox11 --install-path=<CANN installation path> --force`

## References

- [aclnnCrypto](docs/aclnnCrypto_en.md)
