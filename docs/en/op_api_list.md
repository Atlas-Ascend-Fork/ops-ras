# Operator APIs (aclnn)

<!-- md-trans-meta sourceCommit=unknown translatedAt=2026-12-16T12:53:37.946Z pushedAt=2026-12-17T06:47:53.056Z nl=2 -->

## Instruction

To make it easier to call operators, a set of C-based APIs (with the **aclnn** prefix) are provided. You do not need to provide the Intermediate Representation (IR) definition to facilitate efficient model and application development. This method is called single-operator API calling, or aclnn calling for short.

When calling operator APIs, you need to reference the dependency header file and library file. Generally, the header file is stored in `${INSTALL_DIR}/include/aclnnop` and the library file is stored in `${INSTALL_DIR}/lib64`.

- Dependent header files: ① Method 1 (recommended): Include the general operator header file aclnn\_ops\_\$\{ops\_project\}.h. ② Method 2: Include single-operator API header files on demand aclnn\_\*.h.
- Dependent library files: Include the general operator library file libopapi\_\$\{ops\_project\}.so as required. Note that libopapi.so, the general library file of the original all-operator repository, will be deprecated later. It is not recommended and cannot be used together with a single-operator repository library file.

Here, ${INSTALL_DIR} indicates the file path after CANN installation; \$\{ops\_project\} indicates the operator repository name (such as ras, nn, and math). Configure it as the actual operator repository name.

- **Version Evolution**

  Note that some APIs have multiple versions. Select the latest version. (APIs of a later version are compatible with all capabilities of APIs of an earlier version.)

## API List

> [!NOTE]
>
> - Operator features: Before calling an API, learn the basic knowledge of operators, including **deterministic algorithms**, **Batch consistency**, and **common quantization modes**. For details, see [Basic Concepts of Operators](context/basic_concept.md).
> - Symbol description: The hyphen (-) in the table indicates that the API does not support the product in the current column.

The following table lists the operator APIs.

|    API Name   |      Description     |    Determinism (A2/A3)    |    Determinism (Ascend 950)    |
|-----------|------------|------------|------------|
| [aclnnObfuscationCalculate](../../reliability/obfuscation_calculate/docs/aclnnObfuscationCalculate_en.md) | Sends tensor x and configuration parameters (such as param and cmd) to the PMCC obfuscation engine. The CA module of the engine calls the TA module to obfuscate the tensor, and returns the obfuscated tensor y whose shape is the same as that of x. |Defaults to a deterministic implementation.| - |
| [aclnnObfuscationCalculateV2](../../reliability/obfuscation_calculate/docs/aclnnObfuscationCalculateV2_en.md) | Sends tensor x and configuration parameters (such as param and cmd) to the PMCC obfuscation engine. The CA module of the engine calls the TA module to obfuscate the tensor, and returns the obfuscated tensor y whose shape is the same as that of x. |Defaults to a deterministic implementation.| - |
| [aclnnObfuscationSetup](../../reliability/obfuscation_setup/docs/aclnnObfuscationSetup_en.md) | Initializes and releases resources of the PMCC model obfuscation engine. |Defaults to a deterministic implementation.| - |
| [aclnnObfuscationSetupV2](../../reliability/obfuscation_setup/docs/aclnnObfuscationSetupV2_en.md) | Initializes and releases resources of the PMCC model obfuscation engine. |Defaults to a deterministic implementation.| - |
| [aclnnCrypto](../../reliability/crypto/docs/aclnnCrypto_en.md) | Calls the AI CPU encryption/decryption operator and executes it according to the input parameters. |Defaults to a deterministic implementation.| - |
| [aclnnMatmulAbftVerify](../../reliability/matmul_abft_verify/docs/aclnnMatmulAbftVerify_en.md) | Performs fault tolerance detection on the precomputed matmul result based on V-ABFT and outputs row-wise detection results. |Defaults to a deterministic implementation.| - |