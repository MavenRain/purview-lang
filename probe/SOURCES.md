# S1 source checks

These are candidates for specific ports. S1 leaves the compiler and
domain unchanged. For each local repository use `git show REV:path`,
`git show -s --format=%B REV` and `git ls-tree -r REV -- path`. Resolve
the full revision below before comparing. Check `git diff REV -- path`
and untracked files before compiling from a working tree. A later branch
tip can contain unrelated work.

## Kernel ancestry

| Repository and revision | Evidence and scope |
|---|---|
| errand-lang `6e2f63ef95ab55cdcb1518089db327af6e8160a0` | S1 comparison and driver pin. See SPEC lines 196-207, domain/domain.lang lines 1-18 and src/front. |
| errand-lang `eeb80ab5a07a7582cef4a53467a6d47d1f18059e` | Actual S2 port. The commit identifies the notary kernel, R1 checks, three fixes and strict W-types. See also test/notraptool.c at this revision. |
| notary-lang `1bcab1494178dc3dc3ef4d56ada2904e65f68d1d` | Direct S2 base named in that port. Its commit and prelude identify rampart. |
| notary-lang `68a7ae7dea8839ffd463489624fe00f3d41428ad` | Compare the later front-end changes, especially the bidirectional fallbacks in check.c. Exclude unrelated domain operations. |
| rampart-lang `b935f1a3b1b0a910d11e5541c4cf6de677d1598f` and pontoon-lang `a82331d4b0139c3e6cde30f309917b16df3aa64a` | The inherited errand domain header names these earlier ports. The check.c, eval.c, core.h and wasm.c blob prefixes match across this pair (`8942b46f`, `0045e084`, `1437b0a0`, `931bf483`). |
| barter-lang `a8f0f52a956524c63ec6ce83c940a69d90f0b85e` | Earlier source for pontoon. Its own domain header names ratify-lang `a2322ef7ff75da256f0ae45bf14d320f5b57e924` and permit-lang `3d4712091f7ae1c10d8cd8367c4a8fca01d69394`. |
| sealed-lang `872b0b43811fb423a3297209ef7cd05dfb3fa181` | Kan prelude example. Lines 8-17 of domain/domain.lang and lines 9-18 at the errand comparison pin share SHA-256 `f558b7ea84bd5b9be51789c5b379755216726e5edcc11221a714a6b6cee034a8`. |

The parser blob `ad1947916cb51eba54609a20ae13ea306eb7e1f4` is shared
by pontoon, rampart, notary S2 and errand S2. The last two share wasm.c
`43dd5d7aefbfd6f758848adcce39e621b805029f`. Their checks, evaluator,
core and complete prelude differ. Use the errand fixes as regressions.

- Varying `Fin`, `Map`, `NonZero`, `AddFits` and `MulFits` lines cannot
  return the base by the constant transport rule. See notary S4
  `transp_data` and errand `test/check/transp-fin-nonconst.lang`.
- Check a pair or a conditional of pairs against the component type
  when inferring the argument of `first` or `second` fails. Check
  `either` and `option` scrutinees against branch domains in the
  analogous case. See `examples/s4-elab.lang`.

Try the parser structure, bidirectional checker, scoped values,
positivity checks and safe arithmetic premises in `src/front/check.c`.
Port positive and negative tests together. Inspect `examples/paths.lang`,
`examples/glue.lang` and the `hcomp-*`, `glue-*` and `trap-*` refusals.
Keep ordinary and dependent paths. Replace the signed literal De Morgan
normalizer and face handling in `src/front/eval.c` (lines 362-553).
The [two sorts](../docs/INTERVALS.md) change substitution, equality,
Kan rules and tests. Recheck every use of reversal. Historical erasure,
a trap scan and the W-type subset cannot justify the new eliminators,
productivity, representation or resource bounds.

## Program database and tooling

Use the errand comparison pin above. Its SPEC also traces the database
to notary-lang `e8525837a989aade988044e7cbcaf7fa7da13442`.

| Source | Reuse candidate | Gap to close |
|---|---|---|
| src/db/tree.h and store.h | De Bruijn variables, byte encoding and program references by hash. The store hashes term bytes followed by the type hash. | Resolve domain and kit references too. Cover versions, primitive semantics, dependencies and recursive groups. |
| src/db/fr.c and poseidon2.c | BN254 scalar field arithmetic, width 3, 8 full and 56 partial rounds, fifth powers, rate 2. Compare test/gate.sh lines 987-994. | Specify exact constants, framing and hashing independently. Check full bytes on a matching key. |
| src/db/db.c and store.c | Tables for records, references, names, checks and history. Immediate write transaction, foreign keys and change classification. | At lines 145-153 of store.c an ignored insertion can succeed without comparing the complete bytes. Lines 375-429 and 496-513 handle changes with a restricted update set. Check closure and conflicts. |
| vendor/sqlite/sqlite3.c and sqlite3.h | SQLite 3.54.1 at this pin, blob IDs `ac7549011639e3f1df0b6ef6faf85760a2d2292e` and `30d431bc34ae21b25cb1906ca0b88cbb5d2b3ac2`. Both [live file modes](CAPABILITY.md#publication-experiment) passed. | The pinned flags disable thread safety. Recheck the actual S3 build and reader policy. |
| src/main.c lines 620-645 | Recheck hook and retained definitions. | Reconstructing and checking joined text does not demonstrate conversion-only replay. Follow the [S3 procedure](../docs/TRANSACTIONS.md). |
| src/db/query.h and src/mcp.c | Eight queries, an isolated arena per call and read-only handles for queries. | Bound inputs, cost and outputs. Audit snapshot consistency and replace platform-specific streams where needed. No payment path follows from these handlers. |
| src/fmt.c and src/check_json.c | Printer precedence, structural round trips, diagnostics and code-indexed repair hints. | Update for both dimension sorts, evidence, counts and the Purview signature. |

## Targets and hashes

`lang-template` at `5265a2aad2a258bb0819714ec7e71cebdb663e59`
provides the following reference files under `hosts/`.

- `tcc-wasm/src/wasm.c` shows section and instruction emission.
  Replace allocator and flag traps. Re-establish validation,
  correspondence, resource bounds and checked entry.
- `tcc-js/src/js.c` shows expression emission and BigInt use.
  Its generated runtime can throw. Revisit demand, conversion,
  host exceptions and the module interface.
- `tcc-evm/src/evm.c` shows label resolution and stack operations.
  Inspect `tcc-evm-contract/src/{asm,evm,lower}.c` separately.
  Existing revert exits and trap labels conflict with the error
  contract. Prove fork-specific code, stack and gas bounds.
- Compare errand `src/front/crypto.c` and its call in `src/front/eval.c`
  with template `tcc-evm/src/keccak.c` (136-byte rate, delimiter 0x01).
  Keep SHA-256 and Ethereum Keccak-256 distinct. For `abc` compare
  [NIST's SHA-256 example](https://www.nist.gov/itl/ai/ai-standards-and-guidelines-group/nsrl-test-data)
  and [Go Ethereum's Keccak test](https://github.com/ethereum/go-ethereum/blob/master/crypto/crypto_test.go).
  [Hash vectors](hash-vectors.c) exercise the external C sources.
  Require independent reference functions, message and length bounds,
  block-boundary tests and cross-target checks before accepting a port.

## docket-lang experiment

The checkout's seed revision `fefc9a96045edf3515a5a65955cfdb3c3c73ff30`
**does not contain** these untracked files. Identify the inspected
copies by SHA-256. No part of this experiment was imported or run.

| File | SHA-256 |
|---|---|
| docs/STARK.md | `25195611cc12fccb91a1de2f076f8e953f475a23d602616b09586f952508db5b` |
| src/stark.c | `59c55e85bfa92300a85e01ec078477cdfafdde22cf1f0e4802d715bc766c79fe` |
| src/stark_fri.inc | `05ce1fd798d4307cae4c8b87ce81c3cea4f0d4ddbffea1608eb21c356cbcaf08` |

Read the note at lines 77-113 and 171-206 alongside the FRI code
at lines 124-161. It uses the large prime `2^251 + 17*2^192 + 1`,
one wide row at zero, masked degree-one wires, auxiliary masks,
a combined residual and a quotient. The eight-symbol batch has
one fold and one sampled opening. In isolation, one uniform sample
misses one specified bad position with probability 7/8. This simple
sampling calculation is no soundness bound for the full transcript.
A deterministic test seed cannot provide fresh secret coins. Salts
and masks need a joint simulator.

Reuse the idea of tiny deterministic vectors and altered transcript,
opening and constraint tests. The field, trace shape, degree accounting,
sampling and privacy analysis need new work. Follow the
[S11 proof obligations](../docs/EXECUTION.md) before making any
security claim.

## External Agda companions

Q-S1-9 keeps both files external. SHA-256 of the copies inspected
as references follows.

| File | SHA-256 |
|---|---|
| Firewood.agda | `039a9a3146ef035ff123ecbfff5e755dea8879bae72dce4f47d7d84fdbd95d14` |
| FirewoodExamples.agda | `3b943579398653e4a90946ee6b9b58d3b17fa2b6f9d679a70bffd727ad34b910` |

Compare `action-computes` at lines 357-358 of Firewood.agda,
coverage around 418, verified cuts around 497 and stability around
558 and 572 with [D8](../design/DESIGN.md). S1 performed no Agda run.
Any transfer to a mixed kernel, Ethereum mode families, concrete
authentication or implementation correspondence needs its own proof.
