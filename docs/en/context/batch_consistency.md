# Batch Consistency

<!-- md-trans-meta sourceCommit=unknown translatedAt=2026-12-16T12:47:33.502Z pushedAt=2026-12-17T06:47:52.979Z nl=2 -->

## Introduction

During application development, to achieve higher performance, partial operators may produce inconsistent computing results for the same Token across different batch sizes or at different positions within the same batch.
Currently, for partial operators, provided that the running environment conditions are the same, you can configure the computing process to use the Batch consistency algorithm so that the computing results remain exactly the same no matter how the inputs are combined.
**Batch consistency algorithm**: For a given Token, the output must be bit-for-bit identical regardless of the Token's position in the batch, the batch size, or the other Tokens batched together with it.

## Note

- Generally, it is recommended not to enable Batch consistency, because enabling Batch consistency computation for an operator causes some performance degradation, and therefore the single-run performance of the model may decrease. However, in use cases such as experiments, debugging, and regression testing, where multiple runs must produce the same results for problem locating and algorithm testing, Batch consistency computation improves efficiency.

- The current configuration is a process-level switch configuration.

- **Version constraints**: TorchNPU 26.2.0 or later and CANN 9.2.0 or later.

## Instructions

Currently, CANN operators are mainly called through the aclnn API or the PyTorch API (torch_extension). Partial operator APIs implement Batch consistency by default, and partial operator APIs implement non-Batch consistency by default. For operators with non-Batch consistency implementation, some can be manually configured to enable Batch consistency.

- **Calling the aclnn API**

  In this use case, enable Batch consistency through the "Runtime Configuration>aclrtSetSysParamOpt" API (process-level) in *Runtime API*. Specifically, set `ACL_OPT_DETERMINISTIC=3` to enable Batch consistency computation.

- **Calling the PyTorch API**

  In this use case, enable Batch consistency computation through the `torch_npu.npu.set_deterministic_level` API in [*TorchNPU Custom APIs*](https://www.hiascend.com/document/detail/en/Pytorch/latest/apiref/customapi/docs/en/custom_APIs/overview.md).

For operator APIs of different frameworks, refer to the specific aclnn API or PyTorch API documentation for the default Batch consistency computation implementation strategy.
