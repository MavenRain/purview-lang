# S1 capability report for tcc-wasm

Measured on 2026-12-13 Pacific time from the Purview root at
`a3988180d451502c5bbe33b0b31c6570b6569b86` with the S1 probes.
The host is the unchanged local `build/langc`, built December 13
(SHA-256 `a630381a81461d1c191a09b3599d438d4fa425b3d22e277b6139241c8ee84417`).
The [former table](../formers/tcc-wasm.md) describes this kit.
The [specification](../SPEC.md) sets a different acceptance contract.

macOS 26.4, Darwin 25.4.0 arm64, TinyCC 0.9.28rc mob@0fb54300,
Apple clang 21.0.0, Node v23.10.0, WABT 1.0.39, Python 3.15.2,
GNU Make 3.81. The [pins](../PIN) match. Load on this shared machine
was uncontrolled. Times include guard overhead and scheduling.

## Reproduction

Run the commands separately from the repository root. Use a fresh
absolute directory `D` for each run. In the commands below, set
`D` to the output of `mktemp -d`. Use a directory without spaces
for these command examples. Use the [pinned errand-lang](SOURCES.md)
binary at `~/.local/bin/langc` for the driver only.

```text
env TMPDIR=$D python3 probe/guard.py --rss-mb 4096 --timeout 300 -- make check > $D/gate.log 2> $D/gate.err
../errand-lang/build/langc check --json probe/host.lang
cat probe/kit/base.lang probe/kit/use.lang > $D/joined.lang
cat probe/kit/use.lang probe/kit/base.lang > $D/reverse.lang
~/.local/bin/langc run probe/host.lang small > $D/100.lang
~/.local/bin/langc run probe/host.lang large > $D/1000.lang
env TMPDIR=$D ~/.local/bin/langc run probe/host.lang main $D < probe/host.cases > $D/host.log 2> $D/host.err
```

For just question 1 after building, use a fresh D and run

```text
head -n 8 probe/host.cases | env TMPDIR=$D ~/.local/bin/langc run probe/host.lang main $D
```

[host.cases](host.cases) gives the exact inputs and expectations.
Each line contains the step name, expected exit, expected output
and command separated by vertical bars. `@` expands to D. Use the
trusted fixture only. A leading equals sign compares trimmed stdout
exactly. Otherwise the text must occur in stdout or stderr.
[host.lang](host.lang) checks these conditions and requires the
guard's `exit` verdict. Inspect the JSON too. A timeout or resource
kill never counts as a language refusal. The driver caps each stream
at 16 KiB and waits up to 40 seconds per guard.

The full run logged **71 PASS lines, 71 exit verdicts**, empty driver
stderr and driver exit 0. There were 44 exits with code 0, 20 with
code 1 and 7 with code 2. They include expected refusals and usage
errors. All 30 driver definitions type-checked, including five outer
`Path` checks. The pinned errand checker reports zero `law` declarations
because these are ordinary guest definitions. Logs include commands, status,
observations and guard data for every row. For each host command the
macOS [guard](guard.py) uses 30 seconds and 1024 MiB. It polls the
process tree at roughly 20 ms intervals. Short peaks may be missed.
Tables give wall seconds and `peak_child_mb` in MiB. The largest
reported child in the host run was 42.4 MiB.

The separate gate exited 0 with guard verdict `exit`. Counts matched
S0. There were 10 examples, 9 parse refusals, 19 check refusals,
32 evaluations, 10 IR lowerings, 13 valid modules and 813 differential
cases with zero mismatches. Domain and review checks passed. Matching
a trap counts as agreement in this gate.

## 1. Commands

| Purpose | Command | Exit and observation |
|---|---|---|
| Check | `build/langc check examples/entries.lang` | 0, `ok` |
| Evaluate a closed definition | `build/langc eval examples/inventory.lang lot` | 0, `makeLot 3 250` |
| Ask for a separate normalizer | `build/langc nf examples/inventory.lang lot` | 2, usage. No such command. |
| Build | `build/langc build examples/entries.lang -o $D/entries.wasm` | 0, silent, 1366 bytes. Validation also exits 0. |
| Evaluate | `build/langc eval examples/entries.lang addPrice 19 23` | 0, `42` |
| Run | `node test/run-wasm.mjs $D/entries.wasm addPrice 19 23` | 0, `42` |

## 2. Several files

`check` with two files exits 2 (`USAGE`). An import in
[import.lang](kit/import.lang) exits 1 (`PARSE_EXPECT`).
Joining base then use gives `incremented = 42` (0).
The reverse order exits 1 (`REFUSE_REC`). Supply one file with
definitions in dependency order. The domain is embedded separately.

## 3. Recursion and totality

`fold` iterates a Nat, a list or a domain family.
`examples/algebra.lang` gives `square 7 = 49`.
[The bounded unfold](kit/nat.lang) emits three fives even though
its step never stops. Folding gives 15. Both exit 0. These are
the exact diagnostics for `test/check/{rec,self,later}.lang`
in that order, all exit 1.

```text
langc: REFUSE_REC: loop: def rec is refused (rule R3); use fold or unfold
langc: REFUSE_REC: loop: loop is this definition or a later one; a definition can use only earlier ones (rule R3)
langc: REFUSE_REC: early: late is this definition or a later one; a definition can use only earlier ones (rule R3)
```

`test/ir/tree.lang` and `test/ir/closure.lang` both check (0).
Building them exits 1, respectively `REFUSE_RUNTIME_TREE` for
a runtime tree fold and `REFUSE_RUNTIME_CLOSURE` for a surviving
function. These are lowering limits. See the [kit limits](../docs/host/CAPABILITY.md).

## 4. Nat

The kit has unsigned 64-bit `Nat`. The largest printed value is
18446744073709551615. A larger literal gives `LEX_NAT_RANGE` (1).
The primitive list in `src/front/check.c` lines 119-123 agrees with
[the test](kit/nat.lang). `natSub 2 9` saturates at zero,
`natEq 2 2` gives 1 and `natLe 8 3` gives 0. `natAdd` and `natMul`
can overflow. `scale 7 6` gives 42. `natDiv` gives `NAME_UNKNOWN`
(1). The Nat eliminator here is a fold with one accumulator.

## 5. Results and entry boundary

`eval` prints text. `build` writes a Wasm file. `abi` lists ten
exports on the entries example. [The Node test runner](../test/run-wasm.mjs)
calls exports with BigInt arguments, prints results as unsigned
64-bit values and catches WebAssembly runtime errors as `trap`.
Both harnesses exit 0 when printing a trap. The evaluator also
reports `EVAL_OVERFLOW` for overflowing arithmetic. No production
launcher is present.

| Call on entries.lang | Evaluator | Wasm through runner |
|---|---|---|
| `addPrice 19 23` | 42 | 42 |
| `addPrice 18446744073709551615 1` | trap | trap |
| `scale 4294967296 4294967296` | trap | trap |
| `pick 2 4 9` | 2, EVAL_ARGS | trap |
| `addPrice 18446744073709551616 1` | 2, EVAL_ARGS | 1, argument narrowed to zero |

`addPrice 18446744073709551615 0` returns the maximum on Wasm.
The evaluator rejects `addPrice x 1` with `EVAL_ARGS` (2).
Validate before conversion to a machine word.

## 6. Cost

The generator prints `def sampleN : Nat := N` for every N from 1
through the chosen size, one line each. The files were 2484 and
26786 bytes. Validate the module and call its last export. Every
command below exited 0. Single-run times include startup. They
cannot predict asymptotic costs or the cost of dependent proofs.

| Step | 100 definitions, seconds / MiB | 1000 definitions, seconds / MiB |
|---|---|---|
| Check | 0.025 / 1.9 | 0.030 / 4.2 |
| Build | 0.030 / 2.0 | 0.032 / 4.9 |
| Validate | 0.022 / 2.1 | 0.031 / 3.8 |
| Run | 0.058 / 41.9, prints 100 | 0.062 / 42.4, prints 1000 |

## 7. Parametric families

The embedded `Lot` takes a Nat index. Evaluating `lotCost` gives
250 (0). Assigning `makeLot 3 250` to `Lot 4` gives `TYPE_MISMATCH`
(1). [families.lang](kit/families.lang) tries a type parameter
and constructor as guest code. The checker refuses the declaration
itself with `REFUSE_DATA` (1). It never tests the application.

**Separate domain experiment.** Embed only the first line of that
fixture in a temporary compiler and evaluate the second line as a
guest. The unchanged checker accepts the type parameter and prints
`box Nat 1` (0). No new family is installed in the stock binary.
Use a fresh D. Here and in the later blocks, replace the prefix
`G` on each command with
`env TMPDIR=$D python3 probe/guard.py --rss-mb 1024 --timeout 30 --`.
For each guarded step save stdout and stderr separately and check
the final JSON line on stderr.

```text
head -n 1 probe/kit/families.lang > $D/box.lang
tail -n 1 probe/kit/families.lang > $D/one.lang
G tcc -run gen/embed.c $D/box.lang $D/box.c
G tcc -std=c99 -Wall -Werror -Isrc -o $D/boxc src/main.c src/front/base.c src/front/lexer.c src/front/parser.c src/front/front.c src/front/eval.c src/front/check.c src/front/lower.c src/wasm.c $D/box.c
G $D/boxc eval $D/one.lang one
```

## 8. Sigma projection and eta

`examples/sigma.lang` checks. `witness` gives 1200 and `payload`
gives `refl` on the example (0). The attempted
[pack pattern](kit/pattern.lang) gives `PARSE_EXPECT` (1).
[Eta](kit/eta.lang) checks by reflexivity for both a concrete
family and arbitrary small A and B. See `src/front/eval.c` near
line 931. [Replacing the second component](kit/not-eta.lang)
fails with `TYPE_REFL` (1).

## 9. Equality

`examples/equality.lang` checks with `Eq A x y`, `transport P e v`
and `cong f e`. The [polymorphic move](kit/equality.lang) works
over a small index type A and a family P on A. The Lot example
returns 91 (0). Bad reflexivity gives `TYPE_REFL` and spelling
`Path` as a kit type gives `NAME_UNKNOWN` (both 1).

## 10. Axiom detection

`check probe/kit/base.lang` prints `ok` (0).
`check test/check/axiom.lang` exits 1 with
`langc: REFUSE_AXIOM: magic: an axiom has no proof (rule R2)`.
`axioms` on either file gives usage (2). The kit rejects a written
axiom. It offers no command to audit all trust assumptions.

## R1 refusal table

R1 here is the project requirement. The kit uses its own rule numbers.
"Missing" means no such operation or check was established. It gives
no safety credit. A future acceptance must meet the assumptions in
the last column, including those required by the target.

| Case | Kit observation or source limit | Required refusal or total operation | Basis for acceptance |
|---|---|---|---|
| Overflow | Add and multiply check and build, then trap. Subtraction saturates. | Require checked fit evidence or return a tagged result. Reject unsafe narrowing. | Prove ranges before word operations, including intermediate results. |
| Invalid tag | Flag 2 gives EVAL_ARGS or a Wasm trap. | Refuse before entry or return a tag error before dispatch. | Check tags and all selected payloads before use. |
| Bad index or offset | Wrong Lot index fails. General buffer safety missing. | Require a bounded index or total lookup returning absence or error. | Prove index, base, stride, length and address fit. |
| Bad divisor | natDiv is unknown. | Require nonzero evidence or return a zero-divisor error. | Prove the machine operation is defined over all admitted operands. |
| Recursion or demand | Self and forward calls fail. Finite folds check. General productivity missing. | Reject nonterminating calls and unbounded consumption. | Check a decreasing measure, or guarded productivity plus a finite bound on every executed observation. |
| Malformed input | Lexer and evaluator reject some inputs. The test runner narrows before the call. | Refuse or decode to explicit errors, including truncated and surplus data. | A bounded canonical decoder consumes one complete input. |
| Memory | The kit caps its arena at 1 GiB. Wasm allocation can trap on failed growth even under its page cap. | Refuse missing bounds or unsuccessful reservation before entry. | Account for live data, allocation, scratch, decoding and output on every path. No unsupported growth. |
| Stack and fuel | Parser nesting 1000, checker and evaluator depth 2000, evaluator fuel 20000000. Tree and closure lowerings can fail. | Reject an unbounded stack, loop or demand. | Certify worst-case target frames, calls and steps. Tool depth and fuel are external limits. |
| Unknown imports | The example instantiates with empty imports. Source import syntax fails. General loader check missing. | Reject any unknown import or missing host guarantee. | Validate the exact module and contracts, including failure, cost and effect bounds. |
| Gas | EVM absent. | Require the caller guarantee and refuse uncertified entry. No deliberate revert. | Named fork, certified maximum including memory, forwarding and every error path. |
| Failed obligations | Bad refl and explicit axiom fail. No resource certificates. | Block checking, publication or lowering on missing, stale or failed evidence. | Replay every relevant obligation and bind it to the exact code and environment. |

The [S6 to S10 entry contract](../SPEC.md#7-target-and-instance-encoding)
also excludes uncaught JS exceptions and unsupported host failures.
No resource exhaustion test was needed to infer the documented Wasm
allocator limit. A guard verdict measures this run only.
The table describes the seed. [S10](../docs/EVM-TARGETS.md)
checks a stateless Cancun subset with a caller-supplied gas grant
and independent offline engine comparisons.

## Independent models

These are standalone C99 checks. They neither type-check the proposed
rules in the kit nor prove the general theorems. Use a fresh D and G
as in section 7. The programs fail on the first violated assertion.

```text
G tcc -std=c99 -Wall -Werror -o $D/models probe/models.c probe/directed.c probe/lattice.c probe/histories.c probe/updates.c
G $D/models
G tcc -std=c99 -Wall -Werror -o $D/visibility probe/visibility.c -lsqlite3
G $D/visibility $D/visibility.db
```

For the optional source comparison, use unchanged sibling checkouts
at the [source pins](SOURCES.md) and a fresh D.

```text
G tcc -std=c99 -Wall -Werror -o $D/hash-vectors -I../errand-lang/src -I../lang-template/hosts/tcc-evm/src probe/hash-vectors.c ../errand-lang/src/front/crypto.c ../errand-lang/src/db/fr.c ../errand-lang/src/db/poseidon2.c ../lang-template/hosts/tcc-evm/src/keccak.c
G $D/hash-vectors
```

The builds were silent and returned 0. Each run below returned 0
with an exit verdict.

- [Directed graphs](directed.c) filtered 16,847,478 vertex functions
  on dimensions 0 through 3 to 126 maps. Checked 4,822 composites,
  185,635 composable triples and 61,582 face pairs. Reversal, swap,
  diagonal and a bad overlap failed as expected. The printed ternary
  rule sends 00 to 01 under identity. Graph composition preserves 00.
  See the [source analysis and remaining proofs](../docs/INTERVALS.md).
- [Dedekind paths](lattice.c) gave 20 normal forms on three names
  and 160,000 term and substitution combinations against truth tables.
  The **alternative pair** check uses four independent Boolean
  coordinates, 168 forms and 28,224 ordered pairs. It tests endpoint
  restrictions, overlap, simultaneous substitution, double reversal,
  De Morgan and absorption. The generic meet with its reverse can be
  nonzero. No reversal operation follows for either selected sort.
- A mixed union combines the directed left edge with `i = 0` and the
  bottom edge with `j = 1`. Compare directed restriction followed by
  path substitution, the opposite order and direct evaluation. The
  36 path substitutions on two names, 30 graph maps into the square
  and nine partial path assignments gave 9,720 agreements. The forcing
  check compares normalization with all Boolean completions. This is
  a test of faces only. It checks no dependent term or Kan operation.
- [Histories](histories.c) ran 2,380 batches of length 0 to 3 over
  13 edits on all 27 maps of `a`, `ab`, `b` to absence, red or blue.
  An independent cell interpreter agrees with the 64 full patches.
  Clearing the empty prefix clears all. Clearing prefix `a` before
  putting `ab` differs from doing it last. Two puts at `a` take the
  later value. On empty input keep and delete agree, but a preceding
  put distinguishes them.
- The smaller observer watches `a` twice and sends both colors to
  class 0 of two. Its state image is the two diagonal states
  (absent or class 0), bounded above by 9. Its patch image is the
  three diagonal actions (keep, delete, put class 0), bounded above
  by 16. Projecting after application equals applying after projection.
  Projecting a product equals multiplying the projections. All 4096
  patch pairs were compared in all nine two-sided contexts of the
  image. The bounded dual example observes up to three repetitions
  from empty. Action composition reverses the second factor and
  passed 243 cases. This sample has no general productivity proof.
- Restricting a delta was compared with cutting a page on 157,464
  combinations of range, base, target and receiver. Stability failed
  in 46,872 cases. In the four-key example only the first two keys
  are certified. Full replacement would lose the remaining two reds.
  This checks map semantics, with no authentication or wire codec.
- [External hash vectors](hash-vectors.c) checked empty input and
  `abc` for both hashes, three lanes of Poseidon2 on `(0,1,2)` and
  66 inequalities between messages of different lengths. No collision
  or implementation security claim follows.

## Publication experiment

[old.lang](kit/old.lang) evaluates `ordinary` to 42. In
[changed.lang](kit/changed.lang) only the Nat body changes from
19 to 20. The ordinary use stays well typed but the full checker
rejects the proof with `TYPE_REFL` (1). The [equal-value edit](kit/equivalent.lang)
to `natAdd 10 9` still gives 42 (0). Without any explicit proof,
[implicit.lang](kit/implicit.lang) returns 7. [Changing just price](kit/implicit-changed.lang)
then fails at `tagged` with `TYPE_MISMATCH` (1), expecting `Lot 20`
and finding `Lot 19`. Replaying only named laws would miss this case.
The two versions that omit the annotation,
[inferred](kit/inferred.lang) and [shift](kit/shift.lang),
both give `PARSE_EXPECT` (1). This kit cannot demonstrate an inferred
type change.

[The update model](updates.c) exercises a four-use dependency graph.
On a same-type change it rewrites four references and performs zero
ordinary dependent type checks. It replays conversions, tests,
contracts and proofs. The value 20 fails the proof. The expression
`10 + 9` passes. A Nat to Flag change requires four type checks.
Every incomplete submission (15 subsets), a bad type, invalid
replacement evidence, a missing trace and a stale publication
failed. This is a small model with explicit counters.
A production recorder must recover *all* the
evidence listed in the [database procedure](../docs/TRANSACTIONS.md).

[The SQLite experiment](visibility.c) uses three connections to a
fresh file in rollback journal mode. With SQLite 3.51.0 a live
read-only handle alongside writable handles gave `SQLITE_IOERR_LOCK`
(extended code 3850, system error 9) on this host. Cause unresolved.
The reproducible variant uses the same file mode for all live handles,
with `query_only` on the reader and a failed update check. A second
writer was busy. Readers retained generation 1 through rollback and
a blocked commit. After releasing the reader and committing, both
saw generation 2. A stale update affected no rows. Reopening read-only
after all live handles closed also gave generation 2.

The following comparison uses the same program, assertions, new
files and guard prefix G. The first variant links the system library
and enables a live read-only handle. The others compile against the
errand-lang SQLite amalgamation using its pinned flags.

```text
G tcc -std=c99 -Wall -Werror -DMIXED_READER -o $D/mixed-read probe/visibility.c -lsqlite3
G $D/mixed-read $D/mixed.db
G tcc -DSQLITE_THREADSAFE=0 -DSQLITE_OMIT_LOAD_EXTENSION -DSQLITE_DQS=0 -DSQLITE_DEFAULT_MEMSTATUS=0 -DSQLITE_DISABLE_INTRINSIC -c -o $D/sqlite3.o ../errand-lang/vendor/sqlite/sqlite3.c
G tcc -std=c99 -Wall -Werror -I../errand-lang/vendor/sqlite -o $D/vendor-normal probe/visibility.c $D/sqlite3.o
G $D/vendor-normal $D/vendor-normal.db
G tcc -std=c99 -Wall -Werror -DMIXED_READER -I../errand-lang/vendor/sqlite -o $D/vendor-mixed probe/visibility.c $D/sqlite3.o
G $D/vendor-mixed $D/vendor-mixed.db
```

| SQLite build | All live handles opened read-write | Live reader opened read-only |
|---|---|---|
| System 3.51.0 | Exit 0 | Exit 1 on `BEGIN IMMEDIATE` with 3850 after the generation 1 read |
| errand-lang pin 3.54.1 | Exit 0 | Exit 0 |

Every compile exited 0. The guard observed normal process exits even
for the I/O error. A different build can give a different result.
Both source and build configuration vary. The vendor comparison
uses one thread with `SQLITE_THREADSAFE=0`. Check supported file
modes, process isolation and crash recovery before S3 acceptance.
No durability or concurrent thread guarantee follows.

## Standalone run costs

Times and child peaks follow the convention in section 6. Each
entry uses the final TinyCC run on the same machine. All builds
and runs exited 0 except the noted system lock error.

| Step | Build, seconds / MiB | Run, seconds / MiB |
|---|---|---|
| Temporary domain | Embed 0.025 / 2.6, build 0.085 / 6.7 | 0.284 / 1.7 |
| Graphs, lattice, histories and updates | 0.087 / 6.6 | 4.520 / 1.4 |
| Hash vectors | 0.078 / 6.6 | 0.400 / 1.4 |
| System SQLite | 0.066 / 6.7 | 0.276 / 2.9 |
| System SQLite, mixed | 0.054 / 6.7 | 0.197 / 2.9, exit 1 |
| Pinned SQLite object | 0.114 / 14.5 | Linked below |
| Pinned SQLite | 0.061 / 7.7 | 0.201 / 3.9 |
| Pinned SQLite, mixed | 0.083 / 7.8 | 0.188 / 3.8 |

## Consequences for S2

Carry sections 3 to 5 into the refusal suite. Preserve the distinction
between declaration and use from section 7. Keep the general eta,
bad component and bad reflexivity examples in sections 8 and 9 when
testing path conversion. Replace assumptions about safety with checked
evidence before enabling any executable profile.
