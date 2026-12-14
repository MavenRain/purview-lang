# purview-lang status

S0 provides the TinyCC Wasm kit and the [language plan](PLAN.md).
Only the arithmetic sample in [domain](../domain/) runs. Start with
the [sample commands](../README.md#try-the-sample).

## What works

- The front end in `src/front/` parses, checks and evaluates sample
  programs. It lowers eligible entries to the kit's intermediate form.
- `src/wasm.c` emits modules. The Node runner in `test/` calls their
  exported functions. See [validation](VALIDATION.md) for the results.

## Limits and next steps

An accepted sample can still trap on arithmetic overflow. The kit
does not yet enforce the safety rule in the plan. The first executable
target still needs an entry convention and resource checks.

The cubical kernel, authenticated views, checked codebase database,
execution proofs, JS target and EVM target are planned. The Node
runner exercises Wasm. It does not compile programs to JavaScript.

S1 will settle the open questions in section 12 of the plan, fill
[SPEC.md](../SPEC.md) and record the [host probes](../probe/CAPABILITY.md).
