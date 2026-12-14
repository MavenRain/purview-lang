# purview-lang status

S3 adds the [program database](TRANSACTIONS.md) to `build/langc`.
It uses the S2 mixed cubical kernel, safety checker and embedded
checked prelude (`kernel/prelude.lang`).
The S1 sample kit remains available unchanged under `build/kit/build/langc`
(`make kit`) as a separate comparison baseline. Start with the
[current commands](../README.md#try-purview-lang).

## What works

- **Checked programs (`src/db/`).** `add` and `update` publish immutable
  Poseidon2 records, resolved types, names, evidence and dependency
  indexes atomically. A same-type edit rebinds unchanged dependents
  and replays conversion, tests, contracts and proofs. A result type
  change requires updated and checked callers throughout the closure.
  `rename` leaves records, evidence and caller links unchanged.
- **Inspection and transfer.** `query` reads one generation. Inspect
  callers, dependents, references, unfolded names, signatures, types,
  evidence or a transaction receipt. `export` produces one settled
  database file. `verify` checks it and replays active obligations.
  [Validation](VALIDATION.md) covers ARM64 and x86-64 macOS builds
  and a Linux ARM64 VM, including transfer in both directions.
- **S2 Purview kernel (`src/kernel/`, `build/langc`).** Parses and checks
  annotated and uniquely inferred `def` declarations over two noncumulative
  guest universes (`Type 0`, `Type 1`) plus internal top and external
  dimension classifiers. Implements dimension-preserving directed twisted
  cube maps (`D 0` through `D 6`, `dmap`, `vertex`, `dtable`), separate
  Dedekind equality paths (`I`, `/\`, `\/`, `@`, `Path`, `PathP`, `refl`),
  mixed faces and overlap-checked systems, `hcomp`/`hcompBack`,
  `transp`/`transpBack`, `Equiv`/`Glue`/`via`/`glue`/`unglue`, checked
  `ua`/`along`/`uaBeta` at levels 0 and 1, fixed higher inductive types
  (`Coeq`, `Trunc`, `SetTrunc`), lists with `listInd`, and bounded total
  word arithmetic (`Fin`, `AddFits`, `MulFits`, `fits`, `natAdd`, `natMul`,
  `natSub`, `natEq`, `natLe`, `checkedAdd`, `checkedMul`, `checkedDiv`,
  `checkedMod`).
- **R1 scalar certification and evaluation (`src/kernel/profile.c`,
  `src/kernel/machine.c`).** `build/langc certify`, `eval` and `eval-hex`
  translate checked straight-line scalar entries (up to 8 inputs, 256
  instructions, 1 frame, scalar `Nat`/`Flag`/`Unit`/`Fin N` inputs and
  optional `Option Nat` output), run an independent range and plan check,
  validate canonical encodings before entry, and refuse uncertified
  constructs, traps and unsupported targets (`build`, `js`, `evm`, `ir`,
  `abi`).
- **S3 conversion evidence (`src/kernel/evidence.c`).** Captures in-memory
  elaborated trees, raw unreduced conversion premises, local scopes, face
  restrictions, unfolded references with old values, speculative fallbacks
  and erased fit proofs. `build/langc evidence FILE NAME` prints a summary
  projection. `test/kernel/evidence.c` audits the raw trace directly.
- **Preserved S1 kit (`make kit`) and independent models (`probe/models`).**
  The S1 kit still passes its unchanged 813 differential comparisons and
  domain/review gates in isolation under `build/kit/`. The standalone C
  models and S1 probes remain unchanged for cross-checking.

## Limits and next steps

- **Program storage.** Start from a trusted checked store. Local integrity
  checks do not authenticate arbitrary imports. Use one thread per
  process with the pinned SQLite build. A live file can have journals.
  Use `export` before copying it. [Limits and the replay argument](TRANSACTIONS.md)
  describe bounded refusal, the hand proof and its assumptions.
- **No enabled compilation targets in S3.** `build/langc` refuses Wasm,
  JS and EVM emission (`REFUSE_TARGET`). Wasm emission in `src/wasm.c`
  belongs only to the S1 comparison kit (`make kit`), which still allows
  arithmetic traps. Checked Wasm lowering with its launcher belongs to S6,
  JS ES module to S9, and EVM bytecode to S10.
- **Scalar evaluator scope.** The S2 evaluator covers straight-line scalar
  entries only. Compound entry layouts, runtime loops/folds, closures and
  residual Kan or HIT expressions are refused before execution.
- **Loader vs caller preconditions.** In C (`machine_run`), the caller
  must supply valid, disjoint, aligned buffers matching the reported byte
  capacity, step budget and frame count. In the CLI (`eval`, `eval-hex`),
  the binary allocates `Frame` internally and rejects malformed decimal or
  hex input, bad tags and out-of-range `Fin` indices before execution.
- **Open slices and proof gaps.** Authenticated views and
  mode-indexed Ethereum types start in S4. General cell signatures,
  productive duals and the finite observational quotient former belong to
  S5. Execution proofs (STARK/FRI) belong to S11, and formatter, JSON
  diagnostics, Skill and MCP tools belong to S12 and S13. Mechanized
  metatheory for global subject reduction, confluence and presheaf model
  soundness remains open. See [SPEC section 9](../SPEC.md#9-decisions-and-remaining-limits)
  and [validation](VALIDATION.md).
