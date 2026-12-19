# Purview validation

## S12 local tools

Use the [pinned toolchain](../PIN) and a fresh export per full gate.
Keep each temporary directory and database private. Put the sanitizer
directory outside the checkout. The commands below use
`python3 -P probe/guard.py --rss-mb 4096 --timeout S --` followed by
the command. Check the guard verdict and child exit separately.

The unmodified S11 checkout first passed `make check` in 3265.772 s
with 281.5 / 273.9 MiB polled and child peaks. Its separate
`make check-s8-programs` took 1884.155 s with peaks 205.4 / 204.8 MiB.
The respective limits were 64800 and 43200 s. Both commands and
guards exited 0. The new tests first exposed missing JSON, formatting,
stdio and example support. Later checks exposed a shortened diagnostic
name, a wrong declaration location and acceptance of invalid
initialization metadata. The tests now require the full name, the
actual location and a pending session after a bad notification.

### Private trial

Three fresh copies of the same source archive ran the main gates on
2026-12-18 UTC. All commands and guards in the table reported exit 0.
The engine and byte checks used the regular build after its vectors
were available. The two prefix checks used separate local clients.
These measurements belong to the trial. Subsequent edits changed
only documentation, including one escaped newline example.

| Trial command or client | Limit (s) | Wall (s) | Polled / child peak (MiB) |
|---|---:|---:|---:|
| `make check` | 64800 | 3971.630 | 320.2 / 258.8 |
| `make check-s8-programs` | 43200 | 2773.511 | 196.8 / 196.2 |
| `make check-sanitize SAN_DIR=PATH` | 64800 | 2572.406 | 729.2 / 713.8 |
| `make check-execution-engine` | 14400 | 38.926 | 39.2 / 35.6 |
| `make check-execution-bytes` | 14400 | 747.052 | 71.9 / 54.5 |
| Native prefix sweep | 43200 | 1195.425 | 90.3 / 67.5 |
| JS prefix replay | 21600 | 444.388 | 125.1 / 125.1 |

Compared with the reviewed S11 checkout, the regular and sanitized
logs added the agent sources and clients below. The private sanitizer
path and four rename timings varied. Each rename still took 244 VM
steps. The separate S8 program output matched byte for byte.

* The twelve earlier CLI suites kept 304 accepts and 443 expected
  refusals. The 31-file corpus kept 248 definitions and 3699 replays.
  The isolated kit matched 813 cases. The 14 program rows kept 399
  rebindings, 22889 update and 214208 verification comparisons with
  two rejected edits per row and zero ordinary dependent rechecks.
  Eight unedited proof databases matched the original files. Three
  older private copies gave `DB_VERSION` and stayed byte-identical.
* Wasm and JS ES modules matched 193465 answers across 59 modules.
  The ordinary Cancun cases matched 144358 answers in 35 images.
  The five client results, finite models, 49 earlier guide outputs
  and 224 current image hashes agreed with S11. Both hashes at
  lengths 0 through 8192 gave 16386 matching prefix replies. The
  frame and digest controls failed at their respective checks.
* Both compilers produced the same execution vectors as S11.
  Nine proofs passed and 1532 mutations failed. C and Cancun agreed
  on the honest rebuild and 33 altered cases. The pinned engine
  repeated the six call results. Both originals passed the extended
  replay and 312144 selected bit changes failed. The cleanup test
  saw all 14 allocations cleared before release on both compilers.
  With an extra random draw injected for each invalid length, the
  zero-block assertion failed in all four controls.

Historical S8 replay still requires its original inputs. Current
images serve only the current comparisons. Deleted S10 evidence
remains unavailable. The [execution study](EXECUTION-ARGUMENT.md)
uses ideal assumptions. Concrete non-lattice post-quantum soundness,
zero knowledge and privacy remain open. Production admission stays off.

### Source, lessons and pages

Run `make check-agent` from a fresh build. It is also in `make check`
and runs with the sanitizer compiler in `make check-sanitize`. Use
[the local tool guide](AGENT-TOOLS.md) for limits and failure codes.

| Client | Processes | What was counted |
|---|---:|---|
| JSON and refusal handling | 47 | 3 successful and 17 refused JSON checks, plus checks of diagnostics, formatting and unchanged files |
| Canonical source | 158 | 4 successful JSON checks, printing, reparsing, a second print, `--check`, evaluation and database comparisons |
| Source lessons | 5 | Three [Skill](../SKILL.md) examples, including a path, an absent sum and the moving action |
| Local MCP | 94 | 18 accepted and 76 refused test cases including a CLI usage case. This client also runs the fourth lesson. |

These are separate client counts. A process can check more than one
condition. An MCP process can read several frames. Do not add frame
counts or these client totals to the twelve earlier CLI suites.

The two stores gave identical `query details` rows after the header
for all five names. This compared definition and type hashes and
checked status. Both stores verified at generation 1. The roots
differed because the snapshot includes source metadata.
The printer discarded input comments and rendered inferred types as
comments. An expanding type printed at level 15 and was refused at 16
without a partial print. A 1 MiB source passed and one extra byte failed.
The error cases included escaped paths, malformed UTF-8, early failures,
long definition names, declaration positions, partial progress, a type
repair, arithmetic evidence and outer paths over pairs.

A separate C client checked 31 accepted kernel files, 91 exact source
refusals and one argument refusal in 492 processes. The pre-S12 compiler
failed the JSON check. The same client used 70 processes to compare
14 assembled programs with their formatted versions. Per program it
checked the counts, formatted, checked canonical form, reprinted and
checked the counts again. Both sets totalled 6310 user declarations
and 2224 discharged laws, counting shared definitions per program.

The MCP client used SQLite to parse responses. It checked the handshake,
tool schemas, type, callers, direct references, diagnostics, framing and
refusals. The [prefix example](PAGE-TARGETS.md#a-prefix-you-can-run)
checked both copies of the exact result. It kept the local values at
`b` and `c` and resumed at `ab` followed by byte zero. A separate
client checked recovery after invalid initialization metadata. Empty
and 1024-byte deletion keys produced 1- and 1025-byte bounds. A
1025-byte write key failed without a receiver.

The finite tests distinguish range omission, change omission and
deletion. They compare physical and logical accounts with an independent
Keccak calculation and check a changed derived root. They accept 16
rows and 8192 packet bytes at their respective limits, then refuse
17 rows or 8193 bytes. They also reject a changed trusted root, a
bad boundary, an invalid receiver and unsupported raw proofs. The
[verification assumptions](VERIFICATION.md#assumptions-and-scope)
still apply. These checks provide no production wire decoder.

Run the [vocabulary comparison](TOKEN-COMPARISON.md) separately. On the
fixed task all six executions returned 385. Correcting the common
expectation from 384 to 385 took 16 tokens for the failed check and
10 for the repair in each language. Source plus those two costs gave
214 tokens for Purview, 144 for Python and 184 for Rust. The programs
did not change. This used local tokenization only, with no inference
or server.

## S11 trial gates

Use separate fresh copies with the tools in [PIN](../PIN) and a private
temporary directory outside them. Set `TMPDIR` to that directory. Run
each command through `python3 -P probe/guard.py --rss-mb 4096 --timeout S --`
with the indicated limit in seconds. Check the guard verdict, exit and
both peaks as well as the command status. Give the sanitizer a fresh
absolute output path. The focused engine and byte checks run separately
from `make check`.

| Command | Limit (s) | Wall (s) | Polled / child peak (MiB) |
|---|---:|---:|---:|
| `make check` | 64800 | 2433.098 | 324.8 / 272.5 |
| `make check-s8-programs` | 43200 | 2369.998 | 207.3 / 207.0 |
| `make check-sanitize SAN_DIR=PATH` | 64800 | 2147.222 | 736.9 / 721.6 |
| `make check-dashes check-execution-bytes` | 14400 | 487.154 | 70.8 / 54.6 |

All four commands and guards reported exit 0. The three main gates
ran on copies of the same source archive. Later changes were confined
to documentation. The sanitizer rebuilt the execution checks with
Clang, ASan and UBSan. Its vector file matched the TinyCC output.

The regular gate had 304 CLI accepts and 443 expected refusals in
twelve suites. All 31 corpus files passed with 248 definitions and
3699 replays. The isolated kit matched on 813 cases. The six ordinary
and eight additional program runs counted shared definitions per row.
Across those 14 rows there were 6310 definitions, 2224 proofs on add,
399 rebindings, 22889 update comparisons and 214208 verification
comparisons. Each row rejected two edits, reopened the store and
matched a fresh check. The successful edits needed zero ordinary
dependent rechecks.

In separate unedited stores the [eight named proofs](#program-database-checks-for-s8)
had `flags=4 checked=1` with stable generation and root. All eight
files matched the baseline. Their 3719 definitions, 1263 proofs and
122017 verification comparisons are included in the corresponding
program counts above. The three retained old database samples gave
`DB_VERSION` on private copies. Their file bytes stayed unchanged.
Historical S8 replay is blocked for missing original inputs, including
the old `rootRows` and `checkRange` IR and Wasm files. Current images
do not establish those checks. The earlier S10 export manifests were
also unavailable for a fresh audit.

Wasm and JS agreed on 193465 answers across 59 modules, including
1300 absent results. JS also checked 42756 integer comparisons.
The five file clients retained the counts in the target sections
below. The Cancun suite matched 144358 answers, including 511 absent,
with 113 input refusals and 24 excluded selectors. The separate
fixtures and word cases matched 1571 and 42756 answers. The local
limits test counted 750979 assertions and 4306 exact refusals.

The separate digest sweep checked both hashes for every prefix length
from 0 through 8192. All 16386 complete 42-byte replies matched the
reference, evaluator, IR, Wasm, JS and pinned Cancun execution. The
source and Wasm run recorded 1215 refusals and ten bad exports.
JS had ten input and 202 host refusals. Cancun had ten input
refusals. The regenerated corpus matched the baseline byte for byte.
The independent finite models, normal and mixed SQLite visibility
tests, hash vectors, 49 guide checks and 224 generated artifacts also
passed. These are finite comparisons under the stated assumptions.

### Execution experiment

On 2026-12-17 Pacific time the offline trial ran
`make check-execution check-execution-engine check-dashes` under
`python3 -P probe/guard.py` with 4096 MiB and 14400 seconds.
The guard reported exit 0 in 128.025 seconds, polled peak 66.8 MiB
and child peak 68.1 MiB. The outer command exited 0.

The run compared seven complete frames, 8192 field vectors and 4064
direct evaluations. It checked 131 traces, 61440 single-cell changes,
nine valid proofs and 1532 refusals. The standalone reader accepted
both public vectors. Nine simulated views reached 48 distinct rows
at most and exercised a repeated draw and two shared rows. C and
Cancun agreed on one honest rebuild and 33 rebuilt counterexamples.
The extended reader accepted both originals and refused one selected
bit change at each of 156072 proof bytes per vector. This checks
312144 changes. It does not enumerate every possible replacement.
The 313490-byte vector pair has SHA-256
`e07885f3009d37854d52cc7638f9df6c57b35fe3f637310135141bc5c1a7d34c`.

The pinned reader experiment checked creation at the exact allowance
and one short, then six direct or nested calls. A separate instrumented
trial counted 1975 and 1974 Keccak calls, including 1944 leaf and path
hashes each. It checked exact and one-short parent budgets through
11608972 child gas with both access costs and rejected insufficient
depth. TinyCC and Clang with ASan and UBSan agreed. See
[the argument](EXECUTION-ARGUMENT.md) for the assumptions, scope and
open quantum soundness and privacy obligations. No production proof
profile is enabled.

## Earlier gates

The S2 and S3 measurements date from 2026-12-13 Pacific time on
AArch64 Darwin (`Darwin 25.4.0 arm64`)
using [PIN](../PIN) with TinyCC `0.9.28rc 2026-09-04 mob@0fb54300`,
Apple clang `21.0.0`, Node `v23.10.0`, WABT `1.0.39` and Python `3.15.2`.
All guarded runs use `probe/guard.py` and verify guard verdict `exit`
separately from the child exit status. A caught trap, timeout, memory
kill or finite sample never counts as a proof.

## S10 checked EVM bytecode

Use the four guarded commands below with the [S10 pin](../PIN).
The first two targets and all S9 checks still run. For just the
third target use the same guard with `make check-evm`. It includes
`check-evm-pins` and `check-evm-files`. Pin the local geth binary
by hash before using it. No remote node or account is needed.

### Comparisons

The [C driver](../test/evm/oracle.c) takes the same canonical frames
as the evaluator, common IR and Wasm runs. It checks the launcher
and compares complete successful replies with the [independent
engine](../test/evm/engine.c). Read the final error field even on
a zero exit. Check first trace gas for each call and the bytes and
length of every result. The JS reader consumes these same cases.
Malformed input to the host must fail before delivery. In-band
`none` stays a successful answer.

| EVM profile | Images | Answers | Of which none | Shared input refusals |
|---|---:|---:|---:|---:|
| Scalar | 31 | 136,057 | 486 | 93 |
| SHA-256 and Keccak-256 | 2 | 125 | 0 | 10 |
| Collector and envelope | 2 | 8,176 | 25 | 10 |
| Total | 35 | 144,358 | 511 | 113 |

The 15 other row and nine other page selectors must fail with
`REFUSE_TARGET`. Keep their Wasm and JS tests. In particular, the
9,216-byte output boundary and the 64 partial reads refusal still
run there. See [the size experiment](EVM-TARGETS.md#comparisons-and-limits)
for one rejected table layout. It gives no bound on other layouts.

- Separately compare `price`, `measured` and `observed` on 1,571
  answers, including 235 absent options, and 13 refusals. The
  [source laws](../test/evm/laws.lang) keep the word, option,
  finite byte and list types. Check the seven full-width scalar
  cases on 42,756 answers against the independent BigInt calculation,
  with 6,097 absent options and 14 refusals. The digest supplement
  below uses the same messages at every admitted prefix length.
- Of the six S9 EVM refusals, three scalar entries now succeed.
  Check `plus` in the kernel suite (74 accepted, 136 refused),
  `presenceEntry` in S5 (56 and 128) and `price` in S6 (17 and 26).
  Keep the `rootRows` and both `completedCalls` refusals. The other
  S9 counts stand. The [new CLI suite](../test/evm/commands.cases)
  has 14 successes and 33 refusals. The [file client](../test/evm/files.h)
  checks 16 comparisons on eight images, 73 successful calls and
  43 exact refusals. Include file, entry, type, rule, canonical body,
  cost, fork, gas and host limits.
- Keep the same rules, frames, evidence and database encoding.
  Compare the six updated programs, the eight additional runs and
  all eight unedited proof queries as below. Test old versions as
  before. The EVM image has its own version and is never a store.

### Resources

These are offline Cancun bounds for the examples in the tests.
Gas at PC 0 excludes the parent. Frame creation includes code
deposit. Total creation adds intrinsic charges at the actual byte
values. See [the cost rules](EVM-TARGETS.md#gas-and-sizes) for the
caller, expansion, forwarding, calldata and host assumptions.

| Entry | Runtime bytes | Init bytes | Peak words | Gas at PC 0 | Creation frame | Total creation |
|---|---:|---:|---:|---:|---:|---:|
| `price` | 261 | 271 | 2 | 75 | 52270 | 108628 |
| `measured` | 518 | 528 | 3 | 382 | 103718 | 163064 |
| `sha256` | 331 | 341 | 6 | 5169 | 66282 | 123704 |
| `keccak256` | 314 | 324 | 3 | 3408 | 62876 | 120062 |
| `collectItems` | 663 | 673 | 3 | 245748 | 132742 | 195414 |
| `checkEnvelope` | 376 | 386 | 4 | 315 | 75288 | 133422 |

Use [limits.c](../test/evm/limits.c) for arithmetic, mutations,
exact limits, one short, missing guarantees and the first rejected
sizes. Check creation separately from direct execution of raw
initcode. A runtime of 24,576 bytes needs 4,920,976 frame gas.
A unit less must fail at code deposit. Also reject 24,577 runtime
bytes and 49,153 init bytes. The counted loop test takes 22,034 gas
at 511 iterations. A cheap path may leave gas unused. The checked
host still requires the full certified allowance at entry.

Keep the assumptions and [hand arguments](EVM-TARGETS.md#lowering-arguments)
separate from finite comparisons. The local checks give no proof of
remote execution, concrete proof wire, persistent store implementation
or Rust correspondence. Execution proofs remain open.

## S9 checked JS ES modules

Use the same pinned tools. Keep Wasm first. Set `D` to a new private
directory outside this checkout. Use a fresh, empty `SAN_DIR` there.
Run the following commands individually. Repeat the build and checks
on a clean export of the index. Compare the two sets of database
reports in full, keeping unedited verification separate from the
runs that exercise replacement.

```text
env TMPDIR=$D python3 -P probe/guard.py --rss-mb 4096 --timeout 64800 -- make build
env TMPDIR=$D python3 -P probe/guard.py --rss-mb 4096 --timeout 64800 -- make check
env TMPDIR=$D python3 -P probe/guard.py --rss-mb 4096 --timeout 43200 -- make check-s8-programs
env TMPDIR=$D python3 -P probe/guard.py --rss-mb 4096 --timeout 64800 -- make check-sanitize SAN_DIR=$SAN_DIR
```

For a focused run use `make check-js-files` and `make check-js`
under the same guard. The second includes the first. The full gate
also runs the three independent Wasm checks without a JS log.
Check each [fragment hash](../test/js/template.sha256). Compare
the generated file with its checked source and the common IR.
For the second pass each C driver writes the actual input and result
frames, or a shared input refusal, to an exclusive temporary file.
The [JS reader](../test/js/compare.mjs) checks each module before
its cases, the same IR, exact charges, complete answers and case
counts at end of file.
An engine trap, missing case, mismatch, diagnostic or timeout fails
the check. Distinguish the negative host tests, which deliberately
provoke and check refusals.

### Finite comparisons

| Profile | Modules | Answers | Of which none | Shared refusals | JS host refusals |
|---|---:|---:|---:|---:|---:|
| Scalar | 31 | 136,057 | 486 | 93 | 3,007 |
| Rows | 17 | 42,344 | 219 | 85 | 1,717 |
| Pages | 11 | 15,064 | 595 | 56 | 1,111 |
| Total | 59 | 193,465 | 1,300 | 234 | 5,835 |

This uses the reviewed S8 tree. It adds nine page cases to the
original S8 handoff, including three more `none` results. Keep both
the 2,144 decision traces and the separate collector and envelope
checks. Include the largest admitted input, the output boundary
around 9,216 bytes and the dynamic refusal at 64 partial reads.
Keep the complete hash, MerkleDB and Ethereum comparisons below.
Wasm-specific negatives still run, including 20,665 refused inputs
in total and 171 further bad export calls. Do not add those counts
to the shared input refusals.

- The [boundary tests](../test/js/boundary.mjs) include 42,756
  extra scalar comparisons with exact integers. Check every word
  and tag, offset views, guard bytes and unchanged destinations on
  refusal. Check missing and unsafe allowances, each bound one
  short, extra arguments, overlapping or invalid storage, malformed
  frames and lengths. There are 97 host refusals per scalar module
  and 101 per byte module.
- The [file client](../test/js/files.h) checks 19 comparisons,
  six independent syntax checks, 44 calls and 96 exact refusals.
  Reject incompatible types, rules, entries, budgets, tables and
  runtime bytes before execution. A missing or failing engine and
  a reply on the diagnostic channel also fail before entry.
- Separately, one message at all lengths from 0 through 8,192 for
  each hash gives 16,386 answers. Replay the same frames in JS.
  This supplement has ten shared input refusals and 202 host
  refusals. It is outside the table and the normal gate.

### CLI and database compatibility

| CLI suite | Accepted | Refused |
|---|---:|---:|
| Kernel | 73 | 137 |
| Database | 13 | 5 |
| S4 | 23 | 35 |
| S5 | 55 | 129 |
| S5 database | 10 | 2 |
| S6 target | 16 | 27 |
| S7 | 36 | 22 |
| S7 database | 8 | 4 |
| S8 | 40 | 18 |
| S8 database | 8 | 4 |
| S9 | 5 | 30 |

At S9 five earlier `js` rows for supported entries moved from
`REFUSE_TARGET` to success. All `evm` rows then failed. Use the
earlier counts below when reproducing the previous stages. Keep
the 813 isolated S1 cases, the 31-file corpus, the bounded trace,
the five record profiles and all replay tests.

There is no change to the rules, record, evidence or common IR
encoding. Check the `s8-v6` digest and `price` below. Reopen copies
of compatible stores and compare reports and file hashes. Reject
the three historical stores with `DB_VERSION`, the two older
images with `REFUSE_IR`, six wrong modules with `REFUSE_MODULE`
and an allowance short by one with `REFUSE_STEPS`. Check for
unchanged files. Use the established six programs and the eight
S8 programs below in separate databases. Together the edited runs
load 6,310 user definitions, check 2,224 proofs, rebind 399 entries
and replay 22,889 comparisons on update and 214,208 on verification.
Check both refused changes, absent receipts, zero ordinary dependent
checks on update and fresh agreement for each bundle. These R7 and
R8 transactions are separate from authenticated-view transitions.

### What admission means

See the [JS contract and hand argument](JS-TARGETS.md). S9
checks the full emitted bytes, input, limits and concrete reply
on the launch path. The engine finishes before entry. No VM call
or allocation remains in the delivery loop. On the pinned AArch64
TinyCC build, the `js_run` prologue reserves 288 bytes and the
delivery loop uses `ldrb` and `strb` without a call. Inspect again
after a compiler or ABI change. This observation does not bound
arbitrary JS engine internals. Correct host services, exclusive live
storage and uninterrupted delivery remain assumptions. A raw import
alone cannot discharge them. Finite comparisons do not prove the
lowering, the cryptography or correspondence with a concrete wire
protocol, storage engine or Rust implementation.

## S8 verified pages and completed commands

Use the [S7 tools and guard procedure](#s7-publication-roots-and-changes)
with both pinned byte modules. S8 adds
[`test/s8/template.sha256`](../test/s8/template.sha256).
Use a clean private temporary directory outside the checkout. Run
these focused checks separately, then the full gate, sanitizer in
a fresh `SAN_DIR` and a fresh build and gate on the staged export.

```text
env TMPDIR=$D python3 -P probe/guard.py --rss-mb 3072 --timeout 3600 -- make check-s8
env TMPDIR=$D python3 -P probe/guard.py --rss-mb 3072 --timeout 3600 -- make check-s8-db-cli
```

### What the paths check

- [D6](VERIFICATION.md) checks validation, reconstruction and
  interpretation separately. A trusted commitment and binding
  for the relevant pair are hypotheses. A frozen witness can use a
  finite map. Prefix and edit conditions are derived before the
  installation result. Both reply laws relate the lower-level
  decision to the actual returned bounds, data and local map.
  A change can use a local base with an
  unrelated exterior and no access to the starting revision.
- [D7](COMMANDS.md) distinguishes identities, lookup classes, held
  views, registration and rights. Both failure and success have
  successor worlds. Check stability both ways and an explicit lost
  agreement. Reuse after the parent check concerns internal roots.
  The successful close law assumes a healthy completion and reopening
  in the same mode.
- [D8](COMMANDS.md#what-the-finite-implementation-proves) proves
  construction and observation for a delayed log representation.
  One outer path compares the paired published rows and public root.
  Completed calls match the specification with a related successor,
  including return, bind and update. The correspondence relates this
  finite representation to the model. There is no claim here of a
  general proof about the compiler, Rust, persistent storage or a
  concrete wire codec.

The eight bundles in `build/s8` use the unchanged limit of 512
definitions including the 11-definition prelude. The general paths have no packet,
item, machine fuel or map cardinality restriction. Keep the
[negative cases](../test/s8/laws.cases) including changes of mode,
public for internal root, structure alone, missing binding, a different
base, witness or decoder, a cursor presented as coverage and an
incomplete observation.

### Program database checks for S8

To check replay before editing a program, add it in a fresh store.
The following commands assume the build products of `make check-s8`
and a private `D`. Use the guard for each command. Repeat for each row
with the path, bundle name and proof from that row.

```text
build/langc --db $D/verified.db --tx check-verified add build/s8/verified.lang --proof rangeAnswerLaw
build/langc --db $D/verified.db query details rangeAnswerLaw
build/langc --db $D/verified.db verify
```

| Bundle | Proof to inspect | Definitions | Proofs | Comparisons on verify |
|---|---|---:|---:|---:|
| `verified` | `rangeAnswerLaw` | 495 | 171 | 17,469 |
| `changes` | `changeAnswerLaw` | 500 | 169 | 17,331 |
| `stability` | `stableSuffices` | 378 | 140 | 11,950 |
| `commands` | `restartLaw` | 492 | 151 | 15,942 |
| `children` | `twoChildren` | 498 | 158 | 16,381 |
| `correspondence` | `observeLaw` | 495 | 170 | 15,650 |
| `collection` | `collectionLaw` | 388 | 145 | 12,055 |
| `boundaries` | `boundaryDecisions` | 473 | 159 | 15,239 |

The counts include shared definitions in each bundle. Check the
unchanged generation and root, the checked proof flag and zero
ordinary checks on verification.

The separate `make check-s8-programs` run exercises edits too. The
[database driver](../test/db/views.c) names four paths from the
bundle and eight from the shared views library. It uses a fresh pair
of stores per program. Reject incorrect edit precedence and a change
of mode, require missing receipts and check the original snapshot.
Accept an equivalent implementation of `later`, check the receipt,
verify after reopening, and compare every active binding with a
fresh load of the edited source. The six established database runs
remain in `make check` in their original order.

Expect one ordinary check for the changed definition and zero ordinary
dependent checks. Verification replays the same number of comparisons
after the edit as before it. The receipt and edited binding hashes
belong to the new generation.

| Bundle | Rebindings | Comparisons on update | Comparisons on verify |
|---|---:|---:|---:|
| `verified` | 31 | 1,811 | 17,469 |
| `changes` | 53 | 3,594 | 17,331 |
| `stability` | 30 | 1,727 | 11,950 |
| `commands` | 30 | 1,727 | 15,942 |
| `children` | 45 | 2,732 | 16,381 |
| `correspondence` | 39 | 2,363 | 15,650 |
| `collection` | 30 | 1,727 | 12,055 |
| `boundaries` | 36 | 2,033 | 15,239 |

### Finite comparisons for pages and commands

| S8 check | Expected observations |
|---|---|
| Kernel CLI | 39 accepted and 19 refused with the stated diagnostics |
| Program database CLI | 8 accepted and 4 refused |
| Native packets | 14,469 some and 595 none, plus 13 outside the entry profile |
| Internal node and public root cases | 16 comparisons |
| Body decoder | 752 refusals, 11 selector pairs, 12,700 instructions and 956 static bytes |
| File and CLI | 11 comparisons, 6 WABT validations, 45 successful calls and 21 exact refusals |
| All 11 page modules | 15,064 comparisons, 10,093 refusals and 55 bad export inputs |

Here `some` includes explicit error statuses. `none` is a checked
data result too. The [native cases](../test/s8/native.c) use
[separate hash functions](../test/s7/reference.c) and the [uncompressed
trie](../test/s7/radix.c). The [target driver](../test/s7/compare.c)
runs with `TEST_PAGES`. Compare the entry evaluator, IR, checked
Wasm and independent engine. Require exact output bytes. Validate
the pinned module separately and check each generated artifact.

| Selector | Some | None |
|---|---:|---:|
| `provePoint` | 24 | 1 |
| `checkPoint` | 52 | 252 |
| `ethGetProof` | 8 | 4 |
| `proveRange` | 270 | 1 |
| `checkRange` | 337 | 277 |
| `proveChanges` | 328 | 1 |
| `changeStructure` | 326 | 1 |
| `checkChanges` | 2,817 | 5 |
| `collectItems` | 7,918 | 15 |
| `checkEnvelope` | 233 | 10 |
| `completedCalls` | 2,156 | 28 |

The [point cases](../test/s8/points.c) cover absence, trailing and
truncated frames, account and slot paths, inline and hashed children,
duplicate requested slots and wrong mode. The [page cases](../test/s8/pages.c)
include a missing left boundary key, an empty bounded result, a last
deletion and both omission rules. See [a complete CLI example](PAGE-TARGETS.md#a-prefix-you-can-run).
The [map product](../test/s8/product.c) and [storage variations](../test/s8/storage.c)
change target, local state and interval. Test a different exterior,
including a storage child needed only for the authenticated fork.
An untrusted cursor can never establish coverage.

The [limit cases](../test/s8/limits.c) use run lengths so a packet
can exercise 65,536 items, a smaller limit and both sides of 5 MiB.
Keep an oversized first item. Test serialization failure separately
from the header, single frame and 6 MiB decoded allowance. The
[world cases](../test/s8/world.c) include complete traces, refusal
and resource boundaries. Across two reopens, check that old handles,
rights, cleanup tickets and proposal entries are no longer available
and that a fresh lookup can still read archived data. Check reuse of
an earlier instance name after a different instance has closed.
Keep the original 4,776 comparisons, then
run [2,144 more traces](COMMANDS.md#two-key-comparisons) covering both
commit policies and 12 comparisons around the [reply limit](PAGE-TARGETS.md#reading-a-packet).

Keep those 6,932 comparisons. Add 7,908 collector and 224 frame
comparisons. The independent collector consumes items one at a time.
Compare all combinations of nine count policies, six run lengths
and twelve sizes for each of two runs. Also test every power of two
in a 64-bit quantity and the longest lists of runs that fit. Reject a
malformed final run even when the collector has stopped. Check the
frame decisions for both serialization outcomes, four header sizes,
four frame counts and seven body lengths.

An extra 64-read trace fits both buffers
and yields the same bytes on the evaluator, IR and independent Wasm
engine. It exceeds the checked interpreter's dynamic budget. Count
its preflight refusal once, leave both caller outputs untouched and
exclude it from the table of admitted answers. See the [charge
derivation](PAGE-TARGETS.md#r1-charges).

### Continuity and incompatible files

The [wire table](TRANSACTIONS.md#record-identity) pins five profiles.
S8 adds tag 96 and `s8-v6`. The [record tests](../test/db/records.c)
retain the S5 and S7 digests, all earlier vectors and both S7 and S8
row frames. They add the S8 page frame, malformed versions and 66,552
differential checks of the faster field fifth power. This is a change
in program hashing cost. The canonical permutation and all historical
vectors are unchanged.

Replay now checks 34 original comparisons, 20 tree comparisons, eight
row edits and eight page edits. Preserve the bounded trace, isolation,
integrity, interrupted publication, rename, store and corpus checks.
Use separate fresh stores for the six programs [in Makefile order](#s7-program-database-checks).
Require the same definitions, proofs, refusals, missing receipts,
rebindings, update and verify counts, zero ordinary dependent rechecks
and fresh agreement in each. An older store and its export must get
`DB_VERSION` and keep their exact bytes. Check incompatible IR and
Wasm against the newly checked source and retain the old files.

At S8 the reviewed S7 base added coverage beyond the earlier handoff. Keep
the [S7 counts below](#finite-evidence-for-both-modes), including
35/23 on the CLI, 836 data cases and both model sets. Together this
is 42,344 answers, 219 none, 10,479 refusals and 85 bad export inputs.
The 836 cases include 62 SHA-256 and 63 Keccak-256 comparisons,
retaining the original 111 and adding 14 at review. Keep the 21
separately linked external vectors as well. The reviewed scalar
decoder has 61 checks. Keep the scalar resource, independent engine
and answer counts below. At S8 all three profiles refused `js` and
`evm` with `REFUSE_TARGET`. Keep the 813 cases of the isolated S1 kit.

The earlier file counts below belong to their respective stages.
The [current CLI driver](../test/target/client.c) adds one refusal
per older IR image. The scalar case keeps the S6 `price` image and
adds S7 `price`. The byte case keeps S7 `rootRows`.

| Profile | Comparisons | WABT validations | Successful calls | Exact refusals in S8 |
|---|---:|---:|---:|---:|
| Scalar | 29 | 10 | 98 | 62 |
| Byte | 8 | 3 | 24 | 23 |
| Page | 11 | 6 | 45 | 21 |

## S7 publication, roots and changes

Use [PIN](../PIN), a private temporary directory `$D` outside the
checkout and a new sanitizer directory. TinyCC builds the checker,
compiler and launchers. Clang and LLD 22.1.8 build just the freestanding
Wasm library. Its [digest](../test/s7/template.sha256) is a prerequisite
for embedding. WABT 1.0.39 and the Wasmtime C API 48.0.1 validate and
run the modules independently of the in-tree reader and interpreter.

Run the commands separately. The full gate includes the first three
focused checks. The wall limits allow for six separate program
database runs on a shared host. They never change an entry certificate,
checker limit or CLI alarm. For a clean check, export the staged index
to a new empty tree with `git checkout-index --all --prefix=ABSOLUTE_DIRECTORY/`.
Compare its file checksums and run the build and full gate there too.

```text
env TMPDIR=$D python3 -P probe/guard.py --rss-mb 2048 --timeout 600 -- make build
env TMPDIR=$D python3 -P probe/guard.py --rss-mb 3072 --timeout 3600 -- make check-target
env TMPDIR=$D python3 -P probe/guard.py --rss-mb 3072 --timeout 3600 -- make check-s7 check-s7-db-cli
env TMPDIR=$D python3 -P probe/guard.py --rss-mb 4096 --timeout 64800 -- make check
env TMPDIR=$D python3 -P probe/guard.py --rss-mb 4096 --timeout 43200 -- make check-sanitize SAN_DIR=$D/san
```

### What counts as evidence

- [The guest laws](ROOTS.md#what-the-checker-proves) include erasure
  after publication, idempotence and congruence, read after radix
  insertion, difference reconstruction, minimality, both rebase
  cases, cut inside and outside, union, mask and finite cover.
  `installChanges` interprets published changes at every typed key.
  Its state path assumes validity and source agreement inside the
  region. `keyInDomain` supplies the write bound for both modes.
- Keep the byte premises, alphabet coverage, codec law, correctness
  of the chosen folds, well-formed account fields, state completeness
  and agreement with a common target where used. No proof obtains
  binding from root equality. No merge authenticates a page.
- [The tree argument](ROOTS.md#reference-trees-and-byte-rules) relates
  radix contraction to sorted partitions. The [execution argument](BYTE-TARGETS.md)
  counts operations, bytes and stack and explains the checked preflight.
  These are hand arguments. General agreement of the C byte operation
  with the guest definitions, machine simulation, physical storage
  correspondence, authentication and execution proofs remain open.
- The source paths include reduction of closed calls against reference
  preimages, the empty commitments, both byte thresholds, all 256
  lookup cases and the 8,192-byte hash boundary. An additional cons
  must reduce to none even with a variable head and tail at that point.
  A wrong observation, a missing premise and a different neutral call
  have dedicated refusal tests. See [the cases](../test/s7).

### Finite evidence for both modes

| Check | Expected observations |
|---|---|
| S7 kernel CLI | 35 accepted, 23 refused with exact diagnostics |
| S7 database CLI | 8 accepted and 4 refused |
| `make check-hash-reference` | 21 independent external digest cases in a separate link without production objects |
| Native data cases | 619 some, 217 none, 19 outside the profile |
| Independent MerkleDB model | 38,637 comparisons |
| Independent Ethereum model | 2,869 some, 2 none |
| Wasm body reader | 344 refusals and 17 matching and mismatching selector pairs |
| CLI file round trips | 8 comparisons, 3 WABT validations, 24 successful calls and 22 exact refusals |
| All 17 byte modules | 836 data cases plus both models, 10,479 artifact and admission refusals, 85 bad export inputs |

The [independent hashes](../test/s7/reference.c) derive SHA constants
from prime roots and use coordinates and a round bit generator for
Keccak. [The trie oracle](../test/s7/radix.c) builds an uncompressed
tree. The [fixed cases](../test/s7/cases.c) include the empty string,
`abc`, padding boundaries, 31 and 32 bytes of value and encoded
child, odd and even paths, a value on an internal vertex, the
1,024-byte key, a lone storage child, supplied exterior digests,
partial storage, stale account fields and nonminimal RLP. One case
combines 16 material and 16 opaque paths. Another expands a full
8,192-byte request to 8,600 bytes by restoring twelve storage roots.

The [MerkleDB product](../test/s7/model.c) takes all 27 states on
three keys with absent, present empty and one-byte values, every
ordered endpoint pair, all current maps for rebase and all six
nonempty intervals. Ethereum takes three account cells and three
slot cells, all 729 triples for rebase and all three nonempty
intervals. For change installation it visits each receiver agreeing
with the base inside the interval. A slot without its account still
has logical meaning. The two such states give none for a complete
Ethereum root.

[The driver](../test/s7/compare.c) checks each of the 42,344 data
and model answers by kernel reduction, evaluator, serialized and
decoded IR, checked Wasm and Wasmtime. It compares the complete
encoded answer including the option tag. There are 219 data-level
none results. Admission refusals are counted separately. It tests
exact and one-short allowances, absent budgets, truncated or changed
files, overlapping buffers, bad framing and lengths. Direct calls to
the builder and validator with zero scratch space or one byte too
little must refuse without changing the reported budget. The raw export
is called with five invalid inputs per operation. It must return zero
without writing a result. A valid packet that yields none writes
`00 00`. The [file client](../test/target/client.c) also changes a
selector while retaining a WABT-valid module. The launcher rejects it.

### Compatibility checks

The [wire table](TRANSACTIONS.md#record-identity) keeps the three
earlier profiles and appends the fourth, `s7-v5`. Preserve the
S5 and S6 rules digest and the S6 price IR as historical vectors.
The checker records the new type and comparison premises. The
byte-call frame test verifies 194 type bytes, 578 definition bytes,
child order and truncations. The [replay comparisons](../test/db/replay.c)
retain 34 examples and 20 tree comparisons and add eight comparisons
for byte operations. Integrity now rejects 19 damaged snapshots,
including old rule digests. Both count and byte crossings must still
roll back. A separate S6 database and its export returned `DB_VERSION`
with unchanged file checksums. The S6 price artifacts returned
`REFUSE_IR` and `REFUSE_MODULE`.

`rootRows` in the small entry file and in the full roots bundle has
the same definition hash
`02ee864aff075fa7ba73e77bbedbf24d755257e61799a9bbf93806debbde8e56`.
The 162-byte IR and 11,289-byte module have SHA-256 checksums
`c6b82ae356fce00e5a32b9c19e3b3fb34e9e98793e3c09a97b48a7c20298fe7c`
and `0e7475e38315c3974bb721862080d1510a9fa3c116ca7f7bb829f423ea73bb19`.
These file checksums are independent of the program hash.

The S7 CLI counts (accepts/refusals) included kernel 72/138,
database 13/5, S4 23/35, S5 54/130, S5 database 10/2 and S6 target 15/28.
Retain the 31-file, 248-definition corpus with 3,699 replays and
the bounded trace test. The scalar suite still requires 61 decoder
checks, 1,767 binding and resource checks, 29 file comparisons and
31 modules with 136,057 answers including 486 none, 93 refused
inputs and 31 negative export lengths. Its client adds a refusal
for the historical IR. The isolated S1 kit compares 813 cases.
At S7 both profiles required `REFUSE_TARGET` for `js` and `evm`.

### S7 program database checks

Give each bundle its own fresh store with the same 11 prelude entries.
These are the expected counts in [the driver](../test/db/views.c).
Definitions exclude the prelude. Proofs are results on add. Rebound
counts dependents whose evidence was rebound on the valid edit. The
last two columns count replayed comparisons.

| Program | Definitions | Proofs | Rebound | Update | Verify |
|---|---:|---:|---:|---:|---:|
| views | 358 | 129 | 31 | 1,811 | 11,914 |
| cells | 314 | 126 | 11 | 386 | 12,421 |
| history | 438 | 177 | 8 | 240 | 16,771 |
| indexed | 480 | 191 | 21 | 1,031 | 17,143 |
| roots | 501 | 182 | 15 | 1,105 | 17,933 |
| trie | 500 | 156 | 19 | 602 | 16,009 |

For each program, require two refused updates, no corresponding
receipts, unchanged generation and tracked definition after each,
then one sound edit with a receipt and zero ordinary dependent
rechecks. Verify the result and compare every definition to a
fresh submission. The two S7 trials change the empty digest and
the difference decision in roots, and digit expansion and the
branch test in trie. Their controls preserve the original answers.
The roots program fills all 512 slots. Keep the same checker limits
and use separate bundles for later proofs.

### S7 measurements on the candidate

On December 15, 2026 the guarded `make check-clang check-s7 check-target`
took 238.783 s with 3,072 MiB and 3,600 s allowed. The guard reported
214.1 MiB sampled and 212.2 MiB for the child, verdict `exit` and
status zero. This included the 68 direct scratch-capacity refusals.
After adding those checks the generated `rootRows` files still matched
the two checksums above. The arm64 disassembly confirmed the native
frame sizes in [the byte profile](BYTE-TARGETS.md#native-stack-and-host-contract).
The validation frame includes a further 16 KiB during loading.
Use the S7 handoff for the full gate, sanitizer and clean export logs
and their separate limits, peaks and elapsed times.

## S6 checked IR and Wasm

This section describes the S6 compiler. The S1 to S5 sections
preserve the results at those milestones, including target commands
that were disabled before S6.

Use the tools in [PIN](../PIN), including WABT and the Wasmtime C API
for independent tests. The TinyCC compiler and launcher have no run-time
dependency on either. Use a fresh absolute directory `$D` outside the
checkout. Run each command separately with the [guard](../probe/guard.py).
Record the verdict, child exit, elapsed seconds and both memory peaks.

```text
env TMPDIR=$D python3 -P probe/guard.py --rss-mb 4096 --timeout 36000 -- make check
env TMPDIR=$D python3 -P probe/guard.py --rss-mb 4096 --timeout 36000 -- make check-sanitize SAN_DIR=$D/san
env TMPDIR=$D python3 -P probe/guard.py --rss-mb 2048 --timeout 1800 -- make check-target
```

The wall limits allow for shared hosts and four fresh database runs.
They do not change any entry certificate, compiler limit or CLI alarm.
For a clean build, export the index to an empty directory with
`git checkout-index --all --prefix=ABSOLUTE_DIRECTORY/`. Check the
tracked path hashes and repeat `make check` there.

### Proofs, assumptions and hand argument

- The kernel checks the existing S5 paths for `invert` and
  `presenceEntry`. The [target fixture](../test/target/bounds.lang)
  adds three compound paths. They cover reduction at and beyond the
  instruction limit, path application and transport, checked branches
  and the bits of eight constants near signed encoding boundaries.
  They state facts about Purview terms. In particular, calculating
  `firstOver` in a proof does not admit a 257-instruction executable.
- The [correspondence argument](TARGETS.md#correspondence-and-safety-argument)
  is by hand. It assumes checked source judgements and the stated
  machine and host semantics. It treats layout erasure, fit evidence,
  indices, all arithmetic cases, the two arms of a branch, payload
  observability, byte order, stack effects, guarded exits and bounds.
  The compiler refuses unsupported residual paths, transports and
  readers. This preserves the general library laws.
- The [caller](TARGETS.md#certificate-and-caller-obligations) must
  provide backing storage, disjoint buffers, a sufficient native stack
  and uninterrupted execution. Source checking, building, loading and
  formatting take place outside the admitted call. Wasmtime provides
  an independent comparison, with no claim about arbitrary JIT resource
  use. No S11 execution proof or general compiler correctness theorem
  follows from these checks.

### Finite comparisons

[The comparison driver](../test/target/compare.c) applies checked
source terms and reconstructs input and answer bytes from their types.
It compares those bytes with the original scalar evaluator, the
decoded IR, the launcher and Wasmtime. The first two machine executions
share the scalar loop. The source reduction and the external Wasm engine
are independent of that loop. The external engine validates every
module, checks imports, exports and the fixed memory, then calls `run`.

| Coverage | Result |
|---|---|
| Executables | 31 modules, all 18 scalar opcodes |
| Complete encoded answers | 136057 equal, including 486 successful `none` outcomes |
| Small domains | Both `invert` inputs, all eight `presenceEntry` inputs and all 65536 pairs each for `byteEq` and `byteLe` |
| Malformed arguments | 93 matched refusals, plus a negative raw export length for every module |
| Target CLI table | 15 accepted and 28 refused |
| File and CLI checks | 29 three-way comparisons, 10 WABT validations, 98 successful calls and 60 expected failures |
| Separate body analysis | 61 checks of types, control, lengths, addressing and divisor safety |
| Resources and binding | 1767 checks, including every single-byte position and truncation of a 205-byte IR and 612-byte module |

The arithmetic sample includes zero, one, 32-bit and 64-bit boundaries,
fit and overflow, truncating subtraction, a zero divisor and nonzero
quotient and remainder cases. The eight-word fixtures use repeated and
rotated edge values. The largest fixture `limit` consumes eight words,
expands to 256 instructions and allows ten bytes of answer. It gives
3297 IR bytes and 7157 Wasm bytes, with 1798 Wasm instructions, 521
locals and peak operand height four. In steps, frames, stack slots and
bytes its IR certificate is `339 1 520 16458`. Wasm uses
`68002 1 527 213066`.

### Refusals and identity

[The resource tests](../test/target/limits.c) exercise exact allowances,
each shortfall, missing bounds, arithmetic overflow in the certificate,
frame capacity, tags, lengths, indices and stale storage. The
[body tests](../test/target/decoder.c) check the decoder apart from the
full translation check. Balanced bodies accept eight live operands and
8192 instructions, separately. The next sizes, nine and 8193, fail.
The [CLI tests](../test/target/client.c) include
63 and 64 name bytes, 512 and 513 source slots including the prelude,
oversize files, stale code and a changed type. WABT accepts a module
whose add was changed to subtract. Purview rejects it because the body
no longer implements the bound entry. On malformed input the raw
export returns zero without storing. The checked launcher refuses
before calling it. The normal result of checked overflow or division
by zero has length two and bytes `0000`.

Only the previous `ir`, `abi` and `build` refusal rows for supported
entries changed. This moves the kernel CLI from 69/141 to 72/138 and
the S5 CLI from 51/133 to 54/130 (accepts/refusals). At S6 `js` and
`evm` gave `REFUSE_TARGET`. The S1 kit is a separate comparison. Its
813 cases do not enter any S6 count.

### Native reservation check

On the pinned AArch64 TinyCC build, `sizeof(IR)` was 6512 bytes,
`sizeof(Frame)` was 4176 and `sizeof(WasmFrame)` was 200840. Compare
the first two separately with 8192 and the last with 212992. The
two frames leave more than the required 1024 bytes for the execution
loop. Inspect the native code with

```text
xcrun llvm-objdump --disassemble-symbols=_run_export,_execute --no-show-raw-insn build/langc
```

Each prologue saves 224 bytes and adjusts the stack by another 64
or 80 bytes respectively. Neither loop calls out. These measurements
apply to this compiler, build and architecture. The surrounding loader,
the driver's native stack and the instrumentation in a sanitizer build
have separate costs.

### Continuity with the reviewed S5 tree

The S5 handoff recorded tree `6bd495a`. S6 started from the reviewed
commit `3e797f5`. The latter already has 159 transaction
commands and 17 damaged-snapshot refusals in place of 153 and 16.
The record test keeps the S3, S4 and S5 wire vectors and the S5
`s5-v4` rules digest. A separate 165-byte IR vector for `price`
checks the existing hashes and the new layout and costs. The compiler
does not open or convert old stores.

The reviewed `allContexts` in `lib/finite/summary.lang` changes the
fresh replay count for exactly one definition in each of two bundles.
Replaying the checked proofs by name on both trees after the sound
edit gives 43 requirements and seven references for that definition
at handoff, then 29 and five after review. Thus cells and history each
lose 16 comparisons on verification. The update counts and the counts
for every other definition agree. The S5 table below already reflects
the review. These are the two sets of observations, with S6 using
the reviewed sources.

| Program | User definitions | Proofs on add | Rebound | Update | Verify at S5 handoff | Verify after review and at S6 |
|---|---:|---:|---:|---:|---:|---:|
| views | 358 | 129 | 31 | 1811 | 11914 | 11914 |
| cells | 314 | 126 | 11 | 386 | 12437 | 12421 |
| history | 438 | 177 | 8 | 240 | 16787 | 16771 |
| indexed | 480 | 191 | 21 | 1031 | 17143 | 17143 |

Each program has a separate database with 11 prelude definitions and
512 total slots. Two bad edits preserve the generation and root and
leave no receipt. The sound edit checks the single edited declaration
and rechecks zero ordinary dependents. A separate fresh check agrees
on every active definition, type, flag and origin.

### S6 measurements

These runs used the host above on December 14 and 15, 2026, Pacific
time. The candidate checkout came from the reviewed index, with only
S6 changes.
The two memory columns give peak MiB sampled by the guard and
reported for the child. The sanitizer build used a fresh absolute
`SAN_DIR` outside the checkout. AddressSanitizer and
UndefinedBehaviorSanitizer reported no findings.

| Command or check | MiB / s allowed | Wall s | Polled | Child | Exit / verdict |
|---|---:|---:|---:|---:|---|
| Reviewed S5 `make check` before repository edits | 4096 / 36000 | 14937.666 | 204.8 | 204.5 | 0 / exit |
| S6 `make check` | 4096 / 36000 | 11504.815 | 232.7 | 230.8 | 0 / exit |
| S6 `make check-target` | 2048 / 1800 | 63.249 | 175.0 | 174.5 | 0 / exit |
| S6 `make check-sanitize` | 4096 / 36000 | 3358.160 | 712.8 | 697.6 | 0 / exit |
| Candidate `make check-target check-clang` | 2048 / 1800 | 70.347 | 226.3 | 225.7 | 0 / exit |
| Candidate `make check-sanitize` | 4096 / 36000 | 7371.389 | 689.4 | 693.0 | 0 / exit |
| Independent S1 models | 1024 / 600 | 7.478 | 1.5 | 1.5 | 0 / exit |
| SQLite 3.54.1 visibility | 1024 / 600 | 0.320 | 3.7 | 5.3 | 0 / exit |
| SQLite with `MIXED_READER` | 1024 / 600 | 0.321 | 0.0 | 5.2 | 0 / exit |
| S1 external hash vectors | 1024 / 180 | 0.465 | 1.4 | 1.4 | 0 / exit |

The S6 compiler reported the same definition and type hashes as
seven `query details` calls on four fresh databases built with the
reviewed S5 compiler. I checked `invert` in cells and `presenceEntry`
in history. In test/target I checked `price` and `withEvidence` in
both fixtures and `limit` in bounds.lang. The two
versions of `price` have equal types. Adding the annotation changes
both its own definition hash and the hash of `withEvidence`. Both
versions of `withEvidence` still return 42.

The S6 rerun of the independent models and both visibility tests
matched the earlier output line for line. I used separate paths for
the log directory and binary after a path collision in the first
rerun prevented compiling and launching the model.

TinyCC and sanitized Clang emitted identical IR and Wasm files for
`invert`, `presenceEntry` and `limit`. WABT confirmed function body
sizes of 87, 135 and 3748 bytes. The evaluator, IR and Wasm commands
gave these answers in both builds with the exact allowances.

| Entry and arguments | IR allowance | Wasm allowance | Answer |
|---|---|---|---|
| `invert 0` | `9 1 9 16387` | `65599 1 15 212995` | `0x0001` |
| `presenceEntry 1 0 1` | `13 1 11 16389` | `65635 1 17 212997` | `0x0000` |
| `limit 0 1 2 3 4 5 6 7` | `339 1 520 16458` | `68002 1 527 213066` | `0x00010000000000000000` |

For a second external execution check, give WABT a fresh module
with its initial zero page. For example, after saving `invert.wasm`,
use `wasm-interp invert.wasm --trace --run-export=run --argument=i32:1`.
Inspect the `store8` addresses and bytes and the returned length.

| File | Length | Stored bytes from 64 | Returned | Other lengths tested |
|---|---:|---|---:|---|
| `invert.wasm` | 1 | `0001` | 2 | 0, 2 |
| `presenceEntry.wasm` | 3 | `0000` | 2 | 2, 4 |
| `limit.wasm` | 64 | `00010000000000000000` | 10 | 63, 65 |

All six other lengths returned zero without a store. These nine
traces used WABT 1.0.39, with 1024 MiB and 180 s allowed per call.
They took 0.023 to 0.030 s each. The largest sampled and child peaks
were 0.7 and 2.3 MiB. Each guard reported `exit` with status zero.
No trap occurred. Interpreter trace lines are specific to the tool
and do not measure the steps in a Purview certificate.

Two earlier attempts to run the reviewed baseline exited 2. The CLI
harness returned `-1` without diagnostics for some children, first
in the S5 database suite, then in the S3 suite. The harness uses that
code for several errors, including a child signal. The cause was not
identified. Both suites passed unchanged on the next full attempt.
An extra run on the archived S5 tree reached the outer 14400 s timeout
during history. I repeated history and ran indexed in fresh databases.
Both matched the original handoff counts above. The separate kit and
dash check passed. None of the incomplete runs counts as a pass.

## S5 cells, histories and finite observations

The S5 runs on 2026-12-14 Pacific used macOS 26.4 on the host
above, GNU Make 3.81, Git 2.50.1 and SQLite 3.54.1. Use a new
absolute directory `$D` outside the checkout, with a fresh directory
`$SAN_DIR` inside it. For each row substitute the two limits in
the guard invocation. The peaks are the child's high water mark
and a polled process group sample. A short run can escape sampling.
The times include contention.

```text
env TMPDIR=$D python3 probe/guard.py --rss-mb MB --timeout SECONDS -- COMMAND
```

| Command | MiB / s limit | Wall s | Child / polled MiB | Exit / verdict |
|---|---|---|---|---|
| Before edits, `make check` at `da4521d` | 4096 / 5400 | 1691.202 | 232.2 / 235.2 | 0 / exit |
| Fresh archive of S4 tree `40a955d`, `make check` | 4096 / 5400 | 1564.168 | 237.8 / 239.8 | 0 / exit |
| S5 `make check` | 4096 / 14400 | 5329.032 | 230.7 / 233.9 | 0 / exit |
| `make check-cells` | 4096 / 1200 | 15.243 | 178.2 / 180.0 | 0 / exit |
| `make check-sanitize SAN_DIR=$SAN_DIR` | 4096 / 10800 | 1579.947 | 802.8 / 816.5 | 0 / exit |
| `tcc -std=c99 -Wall -Werror -o $D/final-models probe/models.c probe/directed.c probe/lattice.c probe/histories.c probe/updates.c` | 1024 / 30 | 0.078 | 6.7 / 8.1 | 0 / exit |
| `$D/final-models` | 1024 / 30 | 4.461 | 1.4 / 1.4 | 0 / exit |
| Pinned normal visibility build and run | 1024 / 30 each | 0.089 and 0.288 | 8.3 / 13.5 and 4.0 / 4.1 | Both 0 / exit |
| Pinned mixed visibility build and run | 1024 / 30 each | 0.104 and 0.261 | 8.2 / 14.9 and 4.3 / 0.0 | Both 0 / exit |

For the visibility commands see [publication and rename](#publication-and-rename).
Use separate binaries and database paths for each run. The three S5
make measurements above use a separate checkout of the staged sources.
Only this guide changed after that checkout, to record the results.
Run the full gate again from an empty directory populated by
`git checkout-index`. The private handoff records the final export's
measurements and index hashes.

### Proofs and their premises

The [guide](CELLS.md) links to the definitions and their proofs.
The following are checked in Purview.

- For a checked dependent container, the free constructor, induction,
  substitution and monad laws. Shape equations in `present` require
  paths of arities. The moving request, response and induction laws
  include an example with a nonidentity change of replies.
- For the productive dual, observation, unique unfolding, coextension,
  comonad laws and interaction with free programs. Any finite word
  admits a budget. Composed readers look only as far as their combined
  budgets. This bounds observation depth. Execution needs a separate
  resource certificate.
- For a projection, a local set quotient and equivalence to its exact
  finite image given checked equality, coverage, representatives,
  inverses, setness and respect. The free and dual specializations
  check the corresponding operation laws. For monoid summaries the
  right factor of the context product multiplies in reverse order.
  Sufficiency assumes every allowed test factors through the summary.
  This includes a family of full dual replies at fitting words.
- For D3, fusion gives preservation on every starting map. Testing
  absence and presence with a chosen value proves reflection.
  The proof includes putting that very value. Value setness gives
  patch setness for descent through pack, glue and truncation.
  Realization needs key equality and a cover, which may repeat keys.
  Both inverse laws precede univalence. The moving argument and
  action compute at a free equality coordinate and on both faces.
- The indexed version supplies a value for each key in both modes.
  The byte assumptions and the premise for the concrete enumerations
  are [explicit](VIEWS.md#proof-boundary). Neither proof materializes
  the full key space. Projection preserves both options, composition,
  action and stability under subsequent successful edits. One-key
  presence has two state and three edit classes. Full byte patches
  and histories escape every finite table, using byte-list setness
  for the history read.

### Bounded checks and refusals

The [S5 CLI matrix](../test/s5/) checks 51 accepts and 133 exact
refusals. It covers arity, level, constructor and induction errors,
wrong paths and equations, spurious and missing classes, unsupported
elimination, failure to respect substitution or a dual reply, reversed
time order, lost writes and a larger context that sees a hidden key.
`invert` runs on both inputs and `presenceEntry` on all eight input
triples. Each scalar plan has four instructions. The general
`oneAdvance` fails certification with `REFUSE_DEMAND`. All five
unenabled target commands give `REFUSE_TARGET`.

The independent C models enumerate 16847478 candidate functions, 126
arrows, 4822 composites, 185635 triples and 61582 face pairs. They check
20 path forms, 160000 simultaneous substitutions and 9720 mixed cases.
The separate comparison has 168 forms and 28224 ordered pairs.
For histories they check 2380 batches, 27 maps, 64 full classes,
4096 pairs and 243 twisted actions. Repeated watches and unused classes
give 2 of 9 state vectors and 3 of 16 edit vectors. Page stability has
157464 cases with 46872 losses. The [product bounds](CELLS.md#bounds-and-exact-sizes)
use checked injections from the two class tables into tuples and a
hand count of tuple sizes. The enumeration checks one instance.
An exact reachable image needs its own inverse laws.

### Kernel and storage

The S5 [wire profile](TRANSACTIONS.md#record-identity) is `s5-v4`.
The test retains all three S3 vectors and all three S4 vectors.
It checks three more for S5, the four new term tags and malformed
records. In separate trials on real stores, verification, query and
update each refused one S3, one S4 and two provisional S5 databases
with `DB_VERSION`. The four file hashes were unchanged.

The [replay test](../test/db/replay.c) retains 34 comparisons with
fresh checks and the 32 trace saves after 16384 unrelated nodes
within 1 MiB. It adds ten pairs of changes covering typed conversion,
cell rules, a neutral eliminator, arithmetic in a discarded method
and a mixed face. Each pair tries an equivalent edit and a broken
edit. The [database CLI](../test/db/s5/cli.cases) has 10 accepts
and two refusals. A failed proof leaves no receipt. The sound edit
rebinds two definitions and replays 29 comparisons. Verification
replays 45, and the exported database reopens at generation two.

For the [library checks](../test/db/views.c), each row uses a
separate database. Slots include 11 prelude definitions out of a
maximum of 512. Proof results include helpers with path conclusions.
The middle three columns count work on the equivalent edit.
Verification runs after release and reopen.

| Program | Definitions | Slots | Proofs on add | Rebound | Comparisons | Proofs on edit | Verify comparisons |
|---|---:|---:|---:|---:|---:|---:|---:|
| Archived S4 | 352 | 363 | 127 | 31 | 1811 | 23 | 11739 |
| Reviewed S4, also `build/views.lang` at S5 | 358 | 369 | 129 | 31 | 1811 | 23 | 11914 |
| `build/cells.lang` | 314 | 325 | 126 | 11 | 386 | 3 | 12421 |
| `build/history.lang` | 438 | 449 | 177 | 8 | 240 | 5 | 16771 |
| `build/indexed.lang` | 480 | 491 | 191 | 21 | 1031 | 17 | 17143 |

Each run checks two bad edits. The first S5 pair breaks substitution
and reveals the hidden bit. The second makes normalization constant
and ignores an edit tag. The third ignores the present probe and
loses a put. Each refusal preserves the generation and root, and its
receipt query returns `DB_UNKNOWN`. The sound edit checks one changed
definition with zero ordinary dependent rechecks. A separate store
checks the entire edited source. Comparison covers every active name,
definition hash, type hash, flag and origin. Reordering the 11 shared
S4 definitions into [base.lang](../lib/base.lang) also passed an
independent comparison with the original reviewed source under S5.

An additional client exported the updated indexed program to a
new database, then submitted files directly from
[test/s5/indexed](../test/s5/indexed/). The empty slot claim failed.
The [account and slot example](../test/s5/indexed/eth-updates.lang)
added eight definitions including one proof. Equating point and
prefix deletion failed, as did claiming that a matching one-byte
prefix misses the slot. Each failure returned `TYPE_REFL`, left the
root and generation unchanged and had no receipt. Both TinyCC and
Clang with ASan and UBSan reopened the same third generation with
488 user definitions, 192 proof results, 17310 replayed comparisons
and zero ordinary checks. With the prelude this uses 499 of 512
slots. The separate client ran each command under 4096 MiB and
1800 seconds. Verification took 171.069 s and 45.862 s respectively.

### Regression gates

Clang checks C99 with `-Wall -Wextra -Wswitch-enum -Werror`.
The ASan and UBSan run reported no diagnostics. The full gate
includes maps, 26 machine cases, evidence for 16 definitions and
69 kernel CLI accepts with 141 refusals. Database CLI counts remain
13 and 5. The S2 corpus checks 31 files, 248 definitions and 3699
replayed comparisons. Transactions run 159 commands (15 incomplete
diamonds refused) and integrity refuses 17 damaged snapshots (including
a tampered `LEAF` child tag) and rolls back count and byte crossings;
the [S4 counts](#kernel-and-database-checks) for isolation, rename and
store still apply.
The S4 library CLI checks 23 accepts and 35 refusals.

The isolated [S1 kit](#isolated-s1-kit) runs its own 813 differential
cases and the review and domain regressions. Its backend does not
implement any S5 target. General normalization, kernel soundness and
end-to-end machine correspondence remain open.

## S4 views and patches

The following S4 figures describe that earlier checkout and profile (`s4-v2`).
Use the [S5 section](#s5-cells-histories-and-finite-observations) for the current gates.

The 2026-12-14 Pacific run used macOS 26.4 ARM64 with the versions
above, GNU Make 3.81, Git 2.50.1 and pinned SQLite 3.54.1. Use a fresh
absolute temporary directory `$D` outside the checkout and a separate
fresh `$SAN_DIR` there. Each test command runs under the following guard
with the limits in its row. Wall time includes local contention.

```text
env TMPDIR=$D python3 probe/guard.py --rss-mb MB --timeout SECONDS -- COMMAND
```

| Command | MiB / s limit | Wall s | Child / polled MiB | Exit / verdict |
|---|---|---|---|---|
| Before edits, `make check` at `ce1757b` | 4096 / 900 | 303.741 | 81.1 / 81.6 | 0 / exit |
| S4 `make check` | 4096 / 5400 | 1432.721 | 239.7 / 242.8 | 0 / exit |
| `make check-sanitize SAN_DIR=$SAN_DIR` | 4096 / 7200 | 532.595 | 647.5 / 662.8 | 0 / exit |
| `tcc -std=c99 -Wall -Werror -o $D/models probe/models.c probe/directed.c probe/lattice.c probe/histories.c probe/updates.c` | 1024 / 30 | 0.076 | 6.7 / 8.9 | 0 / exit |
| `$D/models` | 1024 / 30 | 5.358 | 1.4 / 1.4 | 0 / exit |
| Pinned normal visibility build and run | 1024 / 30 each | 0.095 and 0.354 | 8.0 / 12.7 and 4.0 / 3.3 | Both 0 / exit |
| Pinned mixed visibility build and run | 1024 / 30 each | 0.076 and 0.295 | 7.8 / 12.6 and 4.4 / 0.0 | Both 0 / exit |

The visibility commands are the two pinned builds in
[publication and rename](#publication-and-rename). Both readers kept
one generation across rollback and saw the next generation on reopen.

### Proofs, assumptions and examples

- The concatenated [guest library](VIEWS.md) contains 358 checked
  definitions. S3 counted 129 results as proof obligations. This is a
  count of checked result types, including helpers. The source has
  SHA-256 `bb6ec83d89a749941f3f2f3cc4728407212c3a653e9f18308845bef17ea633d0`
  in Makefile order.
- General terms check both directions and endpoints of view
  extensionality, selection, lookup and strict order, both units,
  associativity, idempotence, last write, both commutation directions,
  append, action, fusion, serial and partitioned execution. The indexed
  checks include both key shapes, round trips, logical and raw reads,
  root erasure and pointwise patch laws.
- [The byte assumptions](VIEWS.md#proof-boundary) are arguments to the
  relevant theorems. The finite word interpretation, uniqueness of a
  sorted stream and finite support argument are by hand. Account
  decoding is a parameter. The tests supply a fixture, with no RLP
  or storage proof.
- `make check-views` has 23 accepted and 35 expected refusals, zero
  failures. Closed checks include empty bytes, missing cells, ordered
  sparse rows, both batch orders, interrupted reads, the 256-letter
  alphabet, lengths 1024 and 1025, longer queries, lengths around 32
  and 64, and conflicting writes. Negative cases include false laws,
  forged decode evidence, dead branches and mode or value mixups.
  `byteEq`, `byteLe` and `sameMode` run on the scalar evaluator.
  `build/langc evidence build/views.lang fusion` reports the same
  `s4-v2` label used to construct the manifest.
- The independent finite models still enumerate 2380 batches over 27
  maps, 64 full classes and 4096 ordered patch pairs. They also check
  directed maps, mixed substitution, observers, pages and updates.
  These sample results give no new D3 or D6 to D8 proof.

### Kernel and database checks

The post-review starting point has 69 kernel CLI accepts, 141 expected
refusals, 13 database CLI accepts and 5 expected refusals. Both suites
report zero failures. `maps` includes 30 high-dimensional word checks
and 324 mixed functoriality checks. `machine` checks 26 cases and
`evidence` inspects 16 definitions. The five disabled target commands
still return `REFUSE_TARGET`. Clang checks C99 with `-Wall -Wextra
-Wswitch-enum -Werror`. ASan and UBSan reported no diagnostics.

- [Record checks](TRANSACTIONS.md#record-identity) cover both profiles,
  three wire vectors each, three permutation lanes, 66 lengths and
  malformed frames. The old S3 checker created a real v1 store. S4
  refused verification and update with `DB_VERSION`. Its file hash
  stayed unchanged.
- [Replay](../test/db/replay.c) compares 34 edits with fresh checking.
  It includes dependent cases with an unselected proof, a neutral sum
  and a changed domain alias. The initial expanded library hit
  `CHECK_MEMORY` at `then_h` during database add. The failed
  transaction left no receipt. A cleared per-session index fixed
  repeated allocation without changing the limit or wire format.
  The regression compares 32 trace saves after 16384 unrelated nodes
  with 1 MiB of additional arena space.
- The S2 corpus covers 31 files, 248 definitions and 3699 replayed
  comparisons with zero ordinary rechecks. Transactions run 153
  commands and refuse 15 incomplete diamonds. Integrity refuses 16
  damaged snapshots and rolls back count and byte crossings. Store
  checks include three collision rollbacks. Isolation exercises 36
  boundaries, 27 blocked writes, six injected rollbacks and seven
  process exits with zero hybrid reads. Rename takes 244 VM steps at
  each of 0, 1, 16 and 64 callers.
- [The library driver](../test/db/views.c) rejects the first-write
  mutation with `TYPE_REFL` at `editUnits` and the mode mutation
  with `DB_TYPE_CHANGE` at `slots`. Neither ID resolves. Reading
  `fusion` still sees the starting generation and root. An equivalent
  edit checks one definition, rebinds 31, replays 1811 comparisons
  and checks 23 proof obligations with zero ordinary dependent checks.
  Reopening for verification replays 11914 comparisons and checks
  129 proof obligations with zero ordinary checks. All 358 program
  definitions match an independent submission, including their type
  hashes, flags and origins. No comparison assumes equal histories.

### Isolated S1 kit

The separate kit checked 10 examples, 9 parse refusals, 19 check
refusals, 32 evaluations, 10 IR lowerings and 13 valid Wasm modules.
It ran 813 differential cases with zero mismatches. The review and
domain regressions passed. These results describe the kit only.

## S3 program database

The following S3 figures describe that earlier checkout and profile.
Use the [S5 section](#s5-cells-histories-and-finite-observations) for the current gates.

S3 ran on macOS 26.4, Darwin 25.4.0 ARM64, with the tools above,
GNU Make 3.81 and [pinned SQLite 3.54.1](../vendor/sqlite/README.md).
Use a fresh absolute directory `$D` outside the checkout. Each row
uses the following command with its own arguments and limits.

```text
env TMPDIR=$D python3 probe/guard.py --rss-mb 4096 --timeout 600 -- COMMAND
```

The last guard line gives wall seconds and peak child and polled MiB.
All rows had guard verdict `exit`. Expected success requires child
exit 0 and the stated assertions. Each negative CLI case also checks
the refusal or diagnostic. A timeout or killed child fails the gate.

| Command | Expected and observed | Wall s | Child MiB | Polled MiB |
|---|---|---:|---:|---:|
| `make check` before S3 edits, 300 s limit | S2 kernel and isolated kit baseline, exit 0 | 45.526 | 91.2 | 94.0 |
| `make check` with S3 | Clang, kernel, database, kit, exit 0 | 221.179 | 116.3 | 116.9 |
| `make check-sanitize SAN_DIR=$D/san-final` | Fresh Clang build, ASan and UBSan, exit 0 | 126.823 | 773.7 | 789.0 |
| `tcc -std=c99 -Wall -Werror -o $D/models probe/models.c probe/directed.c probe/lattice.c probe/histories.c probe/updates.c` | Independent models build, exit 0 | 0.085 | 6.7 | 4.9 |
| `$D/models` | Independent models pass, exit 0 | 4.691 | 1.4 | 1.4 |

The last two rows use 1024 MiB and 30 seconds. Times are individual
observations with other work on the host. The sanitizer run includes
the pinned amalgamation, `-O1 -fsanitize=address,undefined`,
`-fno-sanitize-recover=all` and frame pointers. It matched the kernel
and database results with zero sanitizer reports.

### What each gate checked

- **Kernel.** [The S2 suites](#s2-purview-kernel-buildlangc) still
  reported 67 accepts, 132 expected refusals and zero failures across
  199 CLI cases. The dimension, machine (26 checks) and raw evidence
  (16 definitions) drivers passed. Unsupported target commands still
  fail with `REFUSE_TARGET`.
- **Database.** `make check-db` runs [C tests](../test/db) against
  TinyCC. The three wire fixtures, fixed hashes and permutation lanes,
  length boundaries, malformed input, alpha and position invariance,
  all binder sorts and preserved type inputs passed before any database
  tests. The store confirmed its SQLite source ID and options. A forced
  collision on bytes, kind or type link rolled back in all three cases.
- **Replay.** The 26 paired comparisons in `replay.c` drop the original
  arena and compare against checking fresh text. Outcomes matched.
  Each success also matched all fresh definition hashes. Reopening
  all 29 accepted S2 files yielded 221 definitions, 3215 replayed
  comparisons and zero ordinary rechecks. Counts of comparisons here
  include reference type checks.
- **Updates.** The 147 transaction commands included independent stores,
  alias isolation, direct and transitive queries, changed branch support,
  equal and unequal edits, explicit and implicit failures, tests,
  contracts, proofs and a 42-binding diagnostic path. All 15 incomplete
  diamond subsets failed. The full diamond checked five declarations.
  Changing a selector also changed an inferred projection at the second
  hop. Omitting that declaration or any subset of its two required
  callers failed. The full submission matched a fresh store.
- **Integrity and CLI.** Thirteen damaged snapshots were rejected before
  checking submissions. Crossing the record count or byte budget rolled
  back in two further cases. The [CLI manifest](../test/db/cli.cases)
  passed 13 positive and 5 negative cases, including a missing receipt,
  a duplicate transaction ID, rename, export, reopen and refusal to overwrite.
- **S1 kit.** The separate binary checked 10 examples, 9 parse and 19
  check refusals, 32 evaluations, 10 IR outputs, 13 valid modules and
  813 differential cases with zero mismatches. Review and domain
  regressions passed. Matching traps are only kit evidence.
- **Independent models.** The unmodified S1 enumerations passed,
  including 160000 substitutions, 9720 mixed comparisons, 4096 ordered
  patch pairs, 157464 stability cases and 15 incomplete update closures.
  These are finite models, distinct from actual store and kernel tests.

### Publication and rename

The [reader test](../test/db/isolation.c) held generation 1 across
a failed replay, writes, rollbacks and a successful commit. New readers
moved from 1 to 2 only after commit. In 36 boundary observations there
were 27 blocked writes, 6 injected rollbacks and zero mixed or dangling
results. A stale writer lost the root race. Reopening resolved the
transaction after a lost commit reply. Seven process exits tested
recovery on both sides of publication. These were process interruptions.
Power loss and storage hardware failures remain untested.

[Rename](../test/db/rename.c) fixed 66 program names plus the prelude.
Each row covers five renames. The counter sums `SQLITE_STMTSTATUS_VM_STEP`
on explicit prepared statements. The driver compares records, evidence,
hashes and edges in both directions with `EXCEPT`. All stayed identical.

| Callers | VM steps per rename | Five renames in microseconds |
|---:|---:|---:|
| 0 | 244 | 12521 |
| 1 | 244 | 12903 |
| 16 | 244 | 15652 |
| 64 | 244 | 15076 |

The unchanged [rollback-journal probe](../probe/visibility.c) exercises
a busy commit and retry. Use 1024 MiB and 30 seconds per command.
Each build exited 0. The system mixed-mode failure was expected and
reproduced. Both version and compile options differ. These observations
isolate a working build without attributing the system fault to one
particular change.

```text
tcc -std=c99 -Wall -Werror -DMIXED_READER -o $D/mac-mixed probe/visibility.c -lsqlite3
$D/mac-mixed $D/mac-mixed.db
tcc -std=c99 -Wall -Werror -Ibuild/sqlite -o $D/normal build/sqlite3.o probe/visibility.c
$D/normal $D/normal.db
tcc -std=c99 -Wall -Werror -DMIXED_READER -Ibuild/sqlite -o $D/mixed build/sqlite3.o probe/visibility.c
$D/mixed $D/mixed.db
```

| Library and live reader | Build s / child / polled | Run s / child / polled | Expected and observed |
|---|---|---|---|
| System 3.51.0 read-only | 0.049 / 6.7 / 4.7 | 0.245 / 3.0 / 0.0 | Exit 1 at `BEGIN IMMEDIATE`, 3850, errno 9 |
| Pinned read-write with query-only | 0.059 / 7.8 / 11.0 | 0.263 / 4.2 / 0.0 | Exit 0, old reader, rollback, busy commit, retry, reopen |
| Pinned read-only | 0.078 / 8.3 / 13.2 | 0.279 / 4.5 / 0.0 | Exit 0, same checks |

### Single-file transfer across builds and systems

The working ARM64 compiler used TinyCC. A second macOS binary used
Clang for x86-64 under Rosetta. Linux ran on a separate local ARM64
virtual machine on the same physical Mac, kernel `6.10.11-linuxkit`,
Alpine 3.22, GCC 14.2.0 and musl. The temporary container had no host
mounts and no network during the test. It was capped at 1 GiB and
two CPUs. The peak cgroup reading including setup was 517320704 bytes.
Nothing here tests a second physical host or a big-endian system.

Use the five [SQLite defines](../vendor/sqlite/README.md) as `FLAGS`
below, with each define prefixed by `-D`. `SOURCES` stands for
`src/front/base.c src/front/lexer.c src/front/parser.c src/kernel/*.c
src/db/*.c build/prelude.c` with the files expanded by name.
These are build recipes, with each command run separately. For the
host and Docker client, the guard limits were 4096 MiB and 300 s.

```text
cc -arch x86_64 -std=c99 -O1 -w FLAGS -Isrc -DPURVIEW_KERNEL -Ibuild/sqlite SOURCES build/sqlite/sqlite3.c -o $D/langc-x86
build/langc --db $D/native.db --tx arm01 add test/kernel/support.lang
build/langc --db $D/native.db export $D/peer.db
$D/langc-x86 --db $D/peer.db verify
$D/langc-x86 --db $D/peer.db --tx reject update test/db/changed.lang
$D/langc-x86 --db $D/peer.db --tx intel02 update test/db/equivalent.lang
$D/langc-x86 --db $D/peer.db export $D/returned.db
build/langc --db $D/returned.db verify
```

The rejection at `test/kernel/support.lang:5:27-5:32` identified
`tagged`, both hashes, `TYPE_MISMATCH`, expected `Fin 20`, observed
`Fin 19` and `price -> tagged`. The equivalent edit checked one
submission, rechecked zero dependents, rebound ten, replayed 54
comparisons and 55 head demands and checked one fit and three proofs.
The five-definition [CLI case](../test/db/start.lang) separately
exercises a test, a contract and a proof with four rebindings.

Only `returned.db` moved into Linux as database input. The fixture
sources and compiler inputs were copied separately. The following
commands ran as an unprivileged user in a fresh VM directory.

```text
gcc -O1 -std=c99 -D_GNU_SOURCE FLAGS -c build/sqlite/sqlite3.c -o sqlite3.o
gcc -O1 -std=c99 -D_GNU_SOURCE -Wall -Wextra -Werror -Wswitch-enum -Isrc -DPURVIEW_KERNEL -Ibuild/sqlite SOURCES sqlite3.o -o langc
./langc --db returned.db verify
./langc --db returned.db --tx vm-no update test/db/changed.lang
./langc --db returned.db --tx linux03 update test/kernel/support.lang
busybox time -v ./langc --db returned.db export linux.db
```

Linux also rejected the same bad edit. A fresh check of all 16
original definitions produced generation 3 and restored generation
1's root. The [wire](../test/db/records.c), transaction and isolation
drivers, built by replacing `src/kernel/main.c` with the corresponding
test source, passed independently on Linux. Copying only `linux.db`
back and running `build/langc --db $D/linux.db verify` gave 79
comparisons, 100 heads, one index, one fit, four proofs and zero
ordinary checks. The SHA-256 values matched across each transfer.

| File at export | Generation | File SHA-256 |
|---|---:|---|
| `peer.db` | 1 | `c69a4e6a12fc97c053c88c4cc31aafe6c7385882d0b7eaaae5a1f0c0bb430c74` |
| `returned.db` | 2 | `db00cf3baf54567e4f9033a1c7b0e13af0e49d456845c9c12d3779c85d69c754` |
| `linux.db` | 3 | `d7c831d5f87e21b5148d85b75744c19b84c494aed29224fddf01c151fdefc370` |

Both negative edits exited 1 as expected. All other commands exited
0. All guard verdicts were `exit`. Measurements below use wall seconds
and peak child / polled MiB. VM rows measure the Docker client from
the host. Guest `time -v` reported 9888 KiB for export, 6476 KiB for
wire tests, 9760 KiB for transactions and 10284 KiB for isolation.

| Step | Wall s / child / polled |
|---|---|
| Clang x86-64 build | 9.850 / 221.1 / 235.5 |
| ARM64 add, export | 3.011 / 21.8 / 21.7 and 2.983 / 15.9 / 15.5 |
| x86-64 verify, reject | 1.533 / 18.3 / 16.9 and 0.723 / 18.8 / 16.9 |
| x86-64 accept, export | 0.648 / 21.0 / 20.0 and 0.667 / 19.0 / 17.8 |
| ARM64 verify after x86-64 | 3.307 / 14.7 / 14.2 |
| Linux SQLite and compiler builds | 14.429 / 27.4 / 27.4 and 2.485 / 27.5 / 27.1 |
| Linux verify, reject | 0.937 / 27.6 / 26.6 and 0.947 / 27.8 / 27.6 |
| Linux accept, export | 1.023 / 28.0 / 28.0 and 0.828 / 28.8 / 27.4 |
| ARM64 verify after Linux | 2.940 / 15.6 / 15.5 |

### Proof status

[The induction over S2 derivations](TRANSACTIONS.md#derivation-reuse-argument)
assumes an intact checked starting store, faithful recording and the
stated kernel metatheory. The comparisons support this argument on the
tested fragment. The C correspondence, normalization, confluence,
subject reduction and presheaf soundness remain unmechanized. The
checksums provide local consistency, with no adversarial authentication
or proof of execution. D1 to D8 and target work retain their own gates.

## S2 historical gate

| Suite | Command | Exit / verdict | Limits | Wall s / peak child / polled MiB | Observed counts |
|---|---|---|---|---|---|
| Clean full gate | `make check` (`check-clang`, `check-kernel`, `kit`) | 0 / `exit` | 4096 MiB, 300 s | 13.715 / 91.3 / 94.6 | Clang clean on kernel, kit and fronttool; S2 kernel and S1 kit all 0 failures |
| S2 kernel + Clang | `make check-clang check-kernel` | 0 / `exit` | 4096 MiB, 300 s | 4.300 / 91.2 / 94.2 | `maps`, `machine`, `evidence` and 199 CLI cases (67 accepted, 132 refused, 0 failures) |
| S2 ASan + UBSan | `make check-sanitize SAN_DIR=$D/san1` | 0 / `exit` | 4096 MiB, 300 s | 45.302 / 103.8 / 108.4 | Clang `-O1 -fsanitize=address,undefined -fno-sanitize-recover=all`; all 4 S2 binaries and 199 CLI cases passed with 0 sanitizer reports |
| Independent S1 models | `tcc -std=c99 -Wall -Werror -o $D/models probe/{models,directed,lattice,histories,updates}.c` then `$D/models` | 0 / `exit` | 1024 MiB, 30 s | build 0.095 / 6.6 / 8.6; run 5.419 / 1.4 / 1.4 | All S1 finite checks passed (`S1 finite checks passed`) |

## S2 Purview kernel (`build/langc`)

The following S2 figures describe that earlier checkout and profile (`s2-v1`).
Use the [S5 section](#s5-cells-histories-and-finite-observations) for the current gates.

TinyCC builds `build/langc` with `-std=c99 -Wall -Werror -DPURVIEW_KERNEL`
and embeds `kernel/prelude.lang` via `gen/embed.c`. Clang checks the
same kernel sources and `test/kernel/*.c` with
`-std=c99 -Wall -Wextra -Wswitch-enum -Werror -fsyntax-only`.

| Component | Exact check | Observed result |
|---|---|---|
| `build/maps` | Cross-check `src/kernel/dim.c` against S1 graph and Dedekind oracles, local word composition and dim 4-6 / mixed functoriality | 126 graph maps, 4,822 composites (vertex and word rule agree), 185,635 associative triples, 160,000 path substitutions, 9,720 mixed cases, 114,048 forcing checks, 15 dim 4-6 word checks, 324 mixed functoriality checks; printed equation (48) `00 -> 01` counterexample rejected |
| `build/machine` | Independent scalar plan inspection and pre-entry loader checks (`src/kernel/machine.c`) | 26 checks passed (valid execution, step/stack/memory/encoding/tag/index/type/plan/trap/arity refusals, output untouched on refusal) |
| `build/evidence` | Direct in-memory audit of `Event` trace on `test/kernel/support.lang` | 16 definitions audited: raw unreduced comparisons, local binder scopes, face restrictions, old reference values, implicit index conversion, unforced branch support, speculative fallback, erased fit proof, simultaneous swap (`open_many`) |
| `build/kernel-cli` | 22 `.cases` suites (`test/kernel/*.cases`) invoking `build/langc` with 30 s per-call alarm and output cap | 67 accepted (exit 0), 132 expected refusals (exit 1), 0 failures |

Selected S2 CLI behavior (positive and negative controls):

- **R1 arithmetic and encoding:** `eval test/kernel/entries.lang plus 19 23`
  returns `ok some 42` (exit 0); `plus 18446744073709551615 1` returns
  `ok none` (exit 0, no trap); `eval-hex` validates canonical lowercase
  hex bytes and rejects truncated, surplus, uppercase, bad-tag and
  out-of-range `Fin` inputs (`codec.cases`, 22 cases); `bad-add.lang`,
  `bad-overflow.lang`, `bad-mul.lang`, `bad-open.lang` refuse with
  `REFUSE_TRAP`, `bad-div.lang` with `REFUSE_PARTIAL`, `bad-fin.lang`
  with `REFUSE_INDEX` (`words.cases`, `refuse.cases`).
- **Unsupported targets and constructs:** `build`, `js`, `evm`, `ir` and
  `abi` all refuse with `REFUSE_TARGET` (exit 1). Higher-order entries,
  compound entry layouts, dependent entry layouts, unlowered Kan terms,
  dead uncertified branches and entries exceeding 256 steps or 8 inputs
  refuse before execution (`refuse.cases`, 25 cases).
- **Directed cubes, Dedekind paths, Kan, Glue, HITs, D1 and D3:**
  `kan.cases` (13), `glue.cases` (12), `univalence.cases` (3, including
  `Type 0` and `Type 1` contractions), `coeq.cases` (6), `prop.cases` (4),
  `set.cases` (6), `view.cases` (6, D1 `ext`/`at` and `List (Fin 256)`
  length `<= 1024`), `d3.cases` + `action.lang` (D3 `actionComputes` and
  `d3Computes` by `refl` at generic `i : I`), `congruence.cases` (11,
  including typed eta congruence under constructors, eliminators and
  reductions plus `schema-transp` and `bad-schema-mismatch`),
  `inference.cases` (9), `substitute.cases` (8), `thinning.cases` (2),
  `maps.cases` (5), `core.cases` (8), `elab.cases` (4), `eta-type.cases`
  (2), `mismatch.cases` (3), `evidence.cases` (12).

## S1 comparison kit (`make kit`)

Preserved unchanged from S1 in `build/kit/build/langc` (no Purview
kernel flags). `make kit` passed with zero mismatches:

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

In this baseline, `addPrice 19 23` returns `42` and
`addPrice 18446744073709551615 1` reports `trap` in both the kit
evaluator and Wasm (recorded in [S1 capability](../probe/CAPABILITY.md)).
Matching traps check the kit baseline only; they do not satisfy R1.

## Independent models, proofs and remaining gaps

- **Independent S1 C models (`probe/models`):** Re-run unmodified against
  the S2 tree and passed (`S1 finite checks passed`). Keep these
  bounded enumerations distinct from the kernel and from general proofs.
- **Loader vs caller preconditions:** `machine_run` validates the plan,
  step budget, frame count, buffer capacity, exact input byte length,
  canonical tags and `Fin` bounds before executing. Callers of the C
  entry point remain responsible for supplying distinct, aligned buffers
  of the stated capacity; the CLI owns its own `Frame` and validates
  decimal/hex arguments before calling `machine_run`.
- **Proof status and open gaps:** [INTERVALS.md](INTERVALS.md) supplies
  an all-dimensions mathematical proof for directed graph maps, ternary
  word bijection, exact principal face pullbacks and mixed substitution
  commutation. Global subject reduction, strong normalization, confluence
  of the mixed cubical kernel and a presheaf soundness proof remain
  informal/unmechanized obligations. S3 adds the [program database](#s3-program-database).
  S4 checks [views, patches and mode families](VIEWS.md). S5 checks
  [cell monads, duals, finite quotients and histories](CELLS.md).
  S6 adds a [hand argument and tests for scalar Wasm](TARGETS.md).
  S7 adds [publication, roots and complete replacements](ROOTS.md)
  and [byte execution](BYTE-TARGETS.md). S8 adds [authenticated
  transitions](COMMANDS.md) and S9 adds [JS ES modules](JS-TARGETS.md).
  S10 adds [stateless EVM entries](EVM-TARGETS.md).
  Non-lattice post-quantum zero-knowledge execution proofs (S11)
  remain open.

## Design and request integrity

The dash and trailing-space checks skip only the verbatim
[design](../design/DESIGN.md). Both comparisons still match:

- `design/DESIGN.md` compares byte-equal to seed commit
  `a3988180d451502c5bbe33b0b31c6570b6569b86` with SHA-256
  `7fd186cfcc45b99a560f45482c8b5300c38c7f7badb5a75491da096638b4247b`.
- `design/DESIGN.md` from line 18 compares byte-equal to
  `W/s0/design-body.md` with SHA-256
  `ce00b4531ab9102426c8c5bbb9d4bb138d2a6471b09bbe2b855a8636969688fc`.
- `W/USER-ASK.md` matches SHA-256
  `51f5db341e745202023123e2ae63d85cc755f45e848a0b2aafd9015e25f67e3e`.
