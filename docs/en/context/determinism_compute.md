# Deterministic Computation

<!-- md-trans-meta sourceCommit=unknown translatedAt=2026-12-16T12:48:48.228Z pushedAt=2026-12-17T06:47:53.004Z nl=2 -->

## Introduction

During application development, due to differences such as CANN versions or NPU models, results of multiple runs of the same operator may not be exactly the same; even under the same conditions with the same random seed, results of multiple NPU executions may differ. This difference usually stems from asynchronous multi-threaded execution in operator implementations, which changes the order of floating-point accumulation.

In some special use cases (such as experiments, debugging, and regression tests), operators need to produce the same output across multiple runs to locate problems or perform algorithm analysis. This approach is generally called "deterministic computation".

## Note

- Enabling deterministic computation is generally not recommended, because the same operator generally executes more slowly with deterministic computation than with non-deterministic computation, which may degrade the performance of a single model run. However, in use cases such as experiments, debugging, and regression tests, where consistent results across multiple runs are required to locate problems or analyze algorithms, deterministic computation can improve efficiency.

- Thread note: A thread can set the determinism state only once. If set multiple times, the last valid setting prevails. A valid setting means that after the determinism state is set, an operator task is actually dispatched. If the state is set but no operator task is dispatched, the determinism variable is enabled but not delivered to the operator, so the operator does not execute. Setting determinism multiple times in a single thread is not recommended. This issue exists in both binary-enabled and binary-disabled cases and will be resolved in a later version.

## Instructions

Currently, the mainstream ways to call CANN operators are the aclnn API or the PyTorch API (torch_extension). Some operator APIs default to a deterministic implementation, while others default to a non-deterministic implementation. For operators with a non-deterministic implementation, some can be configured to enable deterministic computation.

- **Calling the aclnn API**

  In this use case, configure and enable deterministic computation through the "Runtime Configuration > aclrtSetSysParamOpt" API (process-level) in [*Runtime APIs*](https://hiascend.com/en/document/redirect/CannCommunityRuntimeApi). Specifically, set `ACL_OPT_DETERMINISTIC=1` to enable deterministic computation.

- **Calling the PyTorch API**

  In this use case, enable deterministic computation through the native PyTorch switch (`torch.use_deterministic_algorithms`).

For operator APIs of different frameworks, refer to the specific aclnn API documentation or PyTorch API documentation for the default implementation strategy of deterministic computation.
