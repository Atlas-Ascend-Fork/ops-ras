# Two-Phase API

<!-- md-trans-meta sourceCommit=unknown translatedAt=2026-12-16T12:49:31.135Z pushedAt=2026-12-17T06:47:53.018Z nl=2 -->

When calling an operator API based on the single-operator API execution mode, the process typically follows a "two-phase" pattern, as shown below:

```Cpp
aclnnStatus aclxxXxxGetWorkspaceSize(const aclTensor *src, ..., aclTensor *out, ..., uint64_t *workspaceSize, aclOpExecutor **executor);
aclnnStatus aclxxXxx(void *workspace, uint64_t workspaceSize, aclOpExecutor *executor, aclrtStream stream);
```

You must first call the first-stage interface aclxxXxxGetWorkspaceSize to calculate the amount of workspace memory required for this API call. After obtaining the required workspaceSize, allocate NPU memory based on workspaceSize, and then call the second-stage interface aclxxXxx to perform the computation.

Here, "aclxx" represents the operator interface prefix, such as aclnn, and "Xxx" represents the corresponding operator type, such as the Add operator.

> Note:
>
> - workspace refers to the temporary memory, excluding inputs/outputs, required by an operator to complete computation on the NPU. workspaceSize indicates the size of the temporary memory.
> - The second-phase API aclxxXxx(...) must not be called repeatedly. An exception occurs in the following call pattern:
>
>   ```Cpp
>   aclxxXxxGetWorkspaceSize(...)
>   aclxxXxx(...)
>   aclxxXxx(...)
>   ```
