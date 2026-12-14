# purview-lang

purview-lang is a planned language for reasoning about authenticated
key-value data. Suppose a client requests keys from `a` through `c`.
The first page proves the answers only through `ab`. Which old values
can the client delete? The [design](design/DESIGN.md) lets the client
replace that certified prefix and keep the remaining keys until the
next page arrives.

**S0 seed.** Only the sample from the TinyCC Wasm kit runs today.
It does arithmetic and can trap on overflow. It has no authenticated
views, codebase database or proof system yet.

The goal is to reject every program that could cause a run-time error.
The [plan](docs/PLAN.md) calls for checked definitions in one portable
file, a Wasm executable first, then a JS ES module and EVM bytecode.
Executions must support post-quantum zero-knowledge proofs without
lattice assumptions.

## When to use purview-lang

| Task | Use | Example |
|---|---|---|
| Try the compiler kit today | This checkout | Compare the evaluator with a Wasm export. |
| Reason about authenticated views | The design today, purview-lang once the relevant slice ships | Check whether a verified page still holds after rebase. |
| Automate files, processes or HTTP | errand-lang | Run a check and summarize its diagnostics. |

## Try the sample

Run these commands from the repository root. See [PIN](PIN) for the
tested versions and the [host guide](docs/host/README.md) for the kit.

```text
make build
build/langc check examples/entries.lang
build/langc eval examples/entries.lang addPrice 19 23
build/langc build examples/entries.lang -o build/entries.wasm
node test/run-wasm.mjs build/entries.wasm addPrice 19 23
make check
```

The evaluator and Wasm should both print `42`. The full gate also
compares cases where both trap. That agreement checks the kit.
The planned safety guarantee is stronger.

## Files

- [AGENTS.md](AGENTS.md) separates current commands from planned ones.
- [The plan](docs/PLAN.md) lists requirements, slices and S1 questions.
- [The design](design/DESIGN.md) defines the core types and operations.
- [SPEC.md](SPEC.md) and [the probe](probe/CAPABILITY.md) are S1 templates.
- [Type formers](formers/FORMERS.md) and [Wasm support](formers/tcc-wasm.md)
  describe the starting point.
- [Status](docs/STATUS.md) and [validation](docs/VALIDATION.md) describe
  what this seed implements and tests.

## License

[MIT](LICENSE-MIT) OR [Apache-2.0](LICENSE-APACHE).
