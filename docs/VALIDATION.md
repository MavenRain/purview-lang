# S0 validation

On 2026-12-13, `make check` passed on AArch64 Darwin using the
[versions in PIN](../PIN). TinyCC built the compiler and front end
test tool. Clang checked both with warnings treated as errors.

| Check | Result |
|---|---|
| Sample programs | 10 checked, 0 failures |
| Expected parser refusals | 9 checked |
| Expected checker refusals | 19 checked |
| Evaluations | 32 checked |
| Lowering | 10 cases |
| Wasm modules | 13 validated and inspected |
| Evaluator compared with Wasm | 813 cases, 0 mismatches |
| Review and domain regressions | Both passed |

The [README example](../README.md#try-the-sample) returned `42`
in the evaluator and in Wasm. With inputs `18446744073709551615`
and `1`, both reported `trap`. Matching traps count as agreement in
this gate. The future checker must rule out run-time errors.

The dash check skips only the verbatim [design](../design/DESIGN.md).
The design body was compared byte for byte with the supplied text.
Its SHA-256 is
`ce00b4531ab9102426c8c5bbb9d4bb138d2a6471b09bbe2b855a8636969688fc`.
