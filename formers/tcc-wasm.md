# TinyCC realization

Paths are relative to the Purview root. [FORMERS.md](FORMERS.md)
gives the host-neutral F1 to F15 laws.

`build/langc` includes the Purview kernel, R1 scalar evaluator,
[S6 checked scalar Wasm target](../docs/TARGETS.md) and
[S7 bounded byte target](../docs/BYTE-TARGETS.md). `ir` and `abi`
describe the target certificates. `build` emits the module. `check-wasm`,
`run-ir` and `run-wasm` validate and bind the artifacts to checked
source. `js` and `evm` return `REFUSE_TARGET`. The S1 Wasm sample kit
remains isolated under `build/kit/build/langc` (`make kit`, `src/front/`,
`src/wasm.c`) for baseline comparison only. That kit still permits
arithmetic traps.

## Purview through S7

[Cells and histories](../docs/CELLS.md) and
[publication, roots and changes](../docs/ROOTS.md) describe the checked
Purview instances. The S2 matrix below records the earlier baseline.
The S1 kit remains isolated.

| Form | Current evidence beyond S2 |
|---|---|
| F5 | `pureCell`, `mapCell`, `substitute`, the free laws and their finite versions in [lib/cells](../lib/cells/). The dual has counit, map, coextension and laws. |
| F6 | [Free induction](../docs/INTERVALS.md#free-trees) checks a method for each leaf and a dependent step for a fork and its children. |
| F7 | `unfoldDual` checks observations on any finite word. `driveLaw` checks both fuel outcomes. General execution bounds remain open. |
| F8 and F15 | [S4](../docs/VIEWS.md) checks slices and mode-indexed operations. [S5 reflection](../lib/d3/reflection-h.lang) requires a witness at each key. |
| Quotients | [Finite images](../lib/finite/) require coverage, representatives, inverse laws and respect. [D3](../lib/d3/) uses a separate local history quotient. |
| Scalar execution | [S6](../src/target/) preserves bounds and indices, erases only checked fit evidence and layout information with no remaining computation, and refuses residual paths, transports and general readers. [Tests](../test/target/) compare `invert` and `presenceEntry` on all input bits. |
| Byte operations, D4 and D5 | [S7](../docs/ROOTS.md) checks publication, erasure, roots, radix tries, differences, rebase and complete range replacement in [lib/d4](../lib/d4/) and [lib/d5](../lib/d5/), and executes 17 bounded `byteRun` selectors via [src/bytes](../src/bytes/) and [byte IR v2 / Wasm v1](../docs/BYTE-TARGETS.md). |

## S2 Purview kernel (build/langc)

For CHECKED entries, `build/langc check` type-checks and converts the
former in `src/kernel/`. SCALAR entries also certify and run through
`build/langc certify`, `eval` and `eval-hex` (`src/kernel/profile.c`,
`src/kernel/machine.c`) with pre-entry validation and no traps.

| ID | Former or S2 extension | S2 kernel status | Where | Evidence |
|---|---|---|---|---|
| F1 | Product (`Prod`, `pair`, `first`, `second`) | CHECKED with eta and projection fallback; refused at scalar entry | `src/kernel/check.c` (`projected`, `operation`), `src/kernel/eval.c` (`step`, `compare`) | `test/kernel/{foundations,elab,eta-cong}.lang`, `test/kernel/refuse.cases` |
| F2 | Coproduct (`Sum`, `inl`, `inr`, `either`) | CHECKED with branch-domain fallback and typed congruence; refused at scalar entry | `src/kernel/check.c` (`split`, `operation`), `src/kernel/eval.c` (`step`, `compare`) | `test/kernel/{foundations,elab,eta-cong}.lang`, `test/kernel/elab.cases` |
| F3 | Option (`Option`, `none`, `some`, `option`) | CHECKED; `Option Nat` output is SCALAR | `src/kernel/check.c` (`split`, `operation`), `src/kernel/profile.c` (`scalar`), `src/kernel/machine.c` (`width`) | `test/kernel/{foundations,words,entries,eta-cong}.lang`, `test/kernel/{run,codec}.cases` |
| F4 | List (`List`, `nil`, `cons`, `listInd`) | CHECKED with dependent elimination (`listInd`); refused at scalar entry | `src/kernel/check.c` (`list_ind`, `operation`), `src/kernel/eval.c` (`step`, `compare`) | `test/kernel/{view,eta-cong}.lang`, `test/kernel/view.cases` |
| F5 | Monad `pure/map/bind` | OPEN for S4/S5 (S2 provides core types and eliminators; cell monads and duals belong to S5) | `SPEC.md#4-structures` | S1 comparison kit only (`make kit`) |
| F6 | Algebra `fold` | PARTIAL: structural `listInd` and fixed HIT eliminators CHECKED; general cell folds belong to S5 | `src/kernel/check.c` (`list_ind`), `src/kernel/hit.c` (`hit`) | `test/kernel/{view,coeq,prop,set}.lang` |
| F7 | Algebra `unfold` | OPEN for S5 (requires checked productivity and demand bounds) | `SPEC.md#4-structures` | `test/kernel/bad-demand.lang` refused |
| F8 | Filter | OPEN for S4 (definable over `listInd`; D1 slices belong to S4) | `SPEC.md#6-core-operations` | S1 comparison kit only (`make kit`) |
| F9 | Non-dependent Pi | CHECKED with eta; first-order scalar entries are SCALAR; higher-order entries refused | `src/kernel/check.c` (`lambda`, `product_type`), `src/kernel/profile.c` (`translate`) | `test/kernel/{foundations,entries,eta-cong}.lang`, `test/kernel/refuse.cases` |
| F10 | Dependent Pi | CHECKED over guest types, `I` and `D n` (one directed block); dependent scalar entry layout refused | `src/kernel/check.c` (`lambda`, `product_type`), `src/kernel/core.c` (`enter_independent`, `independent_block`), `src/kernel/profile.c` (`translate`) | `test/kernel/{mixed,substitute,view,action,entries}.lang` |
| F11 | Sigma | CHECKED with `pack`, `witness`, `payload` and eta | `src/kernel/check.c` (`product_type`, `operation`), `src/kernel/eval.c` (`step`, `compare`) | `test/kernel/{foundations,eta-type,view,univalence}.lang` |
| F12, F13 | Computational `Path` and `PathP` (replaces kit `Eq`) | CHECKED over Dedekind `I`, `/\`, `\/`, `@`, `refl`, `hcomp`/`hcompBack`, `transp`/`transpBack`; no interval reversal | `src/kernel/dim.c` (`path_face`), `src/kernel/check.c` (`path_op`, `kan`), `src/kernel/kan.c` (`kan_step`) | `test/kernel/{paths,kan,twisted,view,action}.lang`, `test/kernel/kan.cases` |
| F14 | Universes | CHECKED: noncumulative `Type 0` and `Type 1`, plus internal top (`2`) and external (`3`) classifiers; no `Type 2` term | `src/kernel/check.c` (`fibrant`, `elaborate`, `typed_mode`), `src/kernel/core.c` (`universe`) | `test/kernel/{universe-infer,univalence,univalence1}.lang`, `test/kernel/inference.cases` |
| F15 | Indexed families | PARTIAL: guest `family` refused (`REFUSE_DATA`); checked builtins `Fin`, `Map`, `NonZero`, `AddFits`, `MulFits`; mode families start in S4 | `src/kernel/check.c` (`word`, `check_declaration`), `src/kernel/eval.c` (`step`) | `test/kernel/{words,view,kan}.cases`, `probe/kit/families.lang` |
| S2-Dir | Directed twisted cubes (`D 0..6`, `dmap`, `vertex`, `dtable`, `d0`, `d1`) | CHECKED by dimension-preserving graph maps; separate from `I`; no reversal, swap, diagonal or bad projection | `src/kernel/dim.c` (`dir_valid`, `pull_dir`, `cover_pull`), `src/kernel/check.c` (`direction`, `face_term`) | `test/kernel/maps.c`, `test/kernel/{mixed,twisted,substitute,glue}.lang`, `test/kernel/{maps,thinning}.cases` |
| S2-Glue | `Equiv`, `Glue`, `via`, `glue`, `unglue`, `ua`, `along`, `uaBeta` | CHECKED at levels 0 and 1; `ua`, `along`, `uaBeta` are checked prelude definitions, not axioms | `src/kernel/check.c` (`operation`), `src/kernel/kan.c` (`equiv_type`, `glue_equal`, `kan_step`), `kernel/prelude.lang` | `test/kernel/{glue,ua,univalence,univalence1,action}.lang`, `test/kernel/{glue,univalence,d3}.cases` |
| S2-HIT | Fixed HITs (`Coeq`, `Trunc`, `SetTrunc`) | CHECKED with dependent motives, boundary coherence and local truncation only; finite quotient former belongs to S5 | `src/kernel/hit.c` (`hit`, `hit_step`, `hit_equal`) | `test/kernel/{coeq,prop,set}.lang`, `test/kernel/{coeq,prop,set}.cases` |
| S2-R1 | Bounded total arithmetic and scalar machine | CHECKED and SCALAR: `natAdd`/`natMul` require `AddFits`/`MulFits`; `checkedAdd`/`Mul`/`Div`/`Mod` total; `natDiv`/`natMod` refused | `src/kernel/check.c` (`word`), `src/kernel/profile.c` (`scalar`), `src/kernel/machine.c` (`inspect_plan`, `machine_run`) | `test/kernel/machine.c`, `test/kernel/{words,entries}.lang`, `test/kernel/{words,run,codec,refuse}.cases` |

Guest refusal rules in `src/kernel/check.c` (`fresh_name`, `spine`,
`check_declaration`, `program`): `REFUSE_DATA` (`family`),
`REFUSE_AXIOM` (`axiom`), `REFUSE_REC` (`def rec`, self and forward
references) and `REFUSE_NAME` (duplicate or builtin names).

## S1 comparison kit (build/kit/build/langc)

The S1 kit table is preserved unchanged below as the comparison
baseline executed by `make kit`. Eligible first-order kit entries lower
to Wasm in `src/wasm.c`, and the kit still permits traps on overflow
(`probe/CAPABILITY.md`).

| ID | Former | Kit status | Where | Evidence |
|---|---|---|---|---|
| F1 | Product | DONE | `src/front/check.c:94`, `src/front/lower.c:644`, `src/front/lower.c:1198` | `examples/formers.lang:3`, `examples/laws.lang:12` |
| F2 | Coproduct | DONE | `src/front/check.c:95`, `src/front/check.c:107`, `src/front/lower.c:1206` | `examples/formers.lang:8`, `examples/laws.lang:13` |
| F3 | Option | DONE | `src/front/check.c:99`, `src/front/check.c:108`, `src/front/lower.c:1208` | `examples/formers.lang:11`, `examples/formers.lang:12` |
| F4 | List | DONE | `src/front/check.c:100`, `src/front/lower.c:869` | `examples/formers.lang:13`, `examples/inventory.lang:4`, `test/ir/spine.lang:8` |
| F5 | Monad pure/map/bind | DONE over Option, Sum E and List | `src/front/check.c:109`, `src/front/lower.c:1087`, `src/front/lower.c:1102`, `src/front/lower.c:884`, `src/front/lower.c:899` | `examples/monad.lang:2`, `examples/monad.lang:6`, `examples/monad.lang:8`, `examples/laws.lang:8`, `test/ir/spine.lang:10` |
| F6 | Algebra fold | DONE over Nat, List and domain families. HOST-LIMIT: a run-time tree | `src/front/check.c:113`, `src/front/lower.c:1137`, `src/front/lower.c:869`, `src/front/lower.c:1027`, `src/front/lower.c:1043` | `examples/algebra.lang:4`, `examples/algebra.lang:3`, `examples/algebra.lang:6`, `test/ir/spine.lang:18`, `test/ir/tree.lang:3` |
| F7 | Algebra unfold | DONE into List with a Nat step limit | `src/front/check.c:114`, `src/front/lower.c:971` | `examples/algebra.lang:7`, `examples/algebra.lang:8`, `test/ir/spine.lang:5` |
| F8 | Filter | DONE over Option and List | `src/front/check.c:112`, `src/front/lower.c:1113`, `src/front/lower.c:921` | `examples/monad.lang:9`, `test/ir/spine.lang:11` |
| F9 | Non-dependent Pi | DONE. HOST-LIMIT: a function value at run time | `src/front/check.c:410`, `src/front/lower.c:1258`, `src/front/lower.c:576` | `examples/functions.lang:2`, `examples/functions.lang:4`, `examples/laws.lang:5`, `test/ir/closure.lang:3` |
| F10 | Dependent Pi | DONE over `Type 0` and over Nat | `src/front/check.c:410`, `src/front/lower.c:1255` | `examples/functions.lang:8`, `examples/equality.lang:7` |
| F11 | Sigma | DONE with projections and eta | `src/front/check.c:101`, `src/front/check.c:105`, `src/front/lower.c:1199`, `src/front/lower.c:1202` | `examples/sigma.lang:3`, `examples/sigma.lang:5`, `probe/kit/eta.lang`, `probe/kit/not-eta.lang` |
| F12 | Eq refl/symm/trans | DONE for kit Eq only | `src/front/check.c:102`, `src/front/check.c:115`, `src/front/check.c:116`, `src/front/lower.c:1224` | `examples/equality.lang:4`, `examples/equality.lang:5`, `examples/equality.lang:6`, `test/check/bad-refl.lang:1` |
| F13 | Eq transport/cong | DONE for kit Eq only | `src/front/check.c:117`, `src/front/check.c:118`, `src/front/lower.c:1228`, `src/front/lower.c:1230` | `examples/equality.lang:8`, `examples/equality.lang:9`, `probe/kit/equality.lang` |
| F14 | Universes | DONE for Type 0 and Type 1, without cumulativity | `src/front/lower.c:1254` | `examples/universes.lang:4`, `test/check/universe.lang:1`, `test/check/universe-range.lang:1` |
| F15 | Generic indexed family | PARTIAL, declarations restricted to the embedded domain | `domain/domain.lang:10` | `examples/inventory.lang:9`, `examples/laws.lang:16`, `probe/kit/bad-index.lang` |

Kit lowering limits (`docs/host/CAPABILITY.md#host-limit-reasons`):
`REFUSE_RUNTIME_TREE` (`test/ir/tree.lang`) and `REFUSE_RUNTIME_CLOSURE`
(`test/ir/closure.lang`). Kit refusal mutants live in `test/check/` with
`test/check/expect.txt`.
