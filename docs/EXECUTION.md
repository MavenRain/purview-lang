# Evidence for execution proofs

For the S11 test profile see [the relation and arguments](EXECUTION-ARGUMENT.md).
Run `make check-execution` for the checked operation, trace, prover,
standalone reader, simulation and local cost model. Run
`make check-execution-engine` for the pinned offline engine and
`make check-execution-bytes` for the extended replay. The public
vectors use reproducible coins. Never use them as private examples.

Q-S1-8 selects a transparent small-field STARK with FRI. Start with
an off-chain verifier. Study an EVM verifier separately. R6 requires
post-quantum soundness and zero knowledge without lattice assumptions.
S1 selects a route. It supplies no proof system or security claim.

[S6](TARGETS.md) fixes one versioned IR and one executable refinement
for scalar entries. Its identity, sizes, instruction stream, budget and
complete encoded input and output give concrete fields for the future
relation. S6 checks correspondence by a hand argument and finite tests.
The custom section is public metadata. It gives neither evidence of
execution nor a hiding commitment. S11 tests one fixed IR. A proof
for the full scalar instruction set remains open.

[S7](BYTE-TARGETS.md) adds a byte instruction and separate checked
Wasm program. A future execution proof must constrain the work
inside that instruction, including padding, both hash functions,
trie encodings, range decisions and error results. Bind the exact
selector and layout to the current rules. The preflight comparison
is a local admission check. It supplies no proof to a remote party.
Keep data commitments, program identity and the proof transcript
in separate domains.

[S8](PAGE-TARGETS.md) adds a second byte instruction. Include the
trusted mode, commitment, full request, supplied witness and resulting
coverage in the relation for a page check. Constrain validation,
reconstruction, each fork and the returned result, including errors.
For a trace bind the initial world, each completed call, its result
and successor. Distinguish refusal before entry from a completed
error. The [finite correspondence](COMMANDS.md) covers a model of
these calls. Relating it to the machine and proving execution with
quantum soundness and privacy remain open.

[S9](JS-TARGETS.md) binds the JS ES module to the same common IR
and checks a local result before delivery. For a claim about JS,
bind the exact target artifact, charges, input and output. Establish
the relation to the scalar word pairs or resolved primitive machine
and model the admission conditions. Local equality with the IR does
not authenticate a remote run. A public module also exposes its IR.
Hiding private program or witness data remains a separate obligation.

## Statement and relation

Fix canonical, versioned encodings and a verification profile. Bind the
following public data into the relation and the first transcript message.

- The checked definition and dependency hashes, the entry, the semantics
  version, the program or a binding commitment to the exact IR, and the
  verification profile. Check the resolution from a trusted program
  record to the committed program.
- The public input and output, including the success or error tag,
  public resource bounds, padded shape, and any authenticated commitments
  to private inputs or external observations required by the application.
- Where relevant, the target profile, state roots, mode and context.
  Bind freshness or a request identifier if the application needs it.

The witness contains the private input, openings and trace. Acceptance
means that there exists a matching execution from the prescribed initial
state to that result. It says nothing about who ran it. Check membership
of any claimed private input in the committed data. An unbound private
input is existential. A proof for the IR also needs checked compilation
and a refinement argument for each target in [SPEC section 7](../SPEC.md#7-target-and-instance-encoding).

A D6 proof authenticates a complete page against a trusted root under
D4 and D6 assumptions. It cannot establish execution. If the program
checks a page, constrain the verification itself or bind an independently
checked result to that exact request. Proving that a program returned a
particular value cannot supply an omitted trust premise.

## Replay the public vectors

Use a fresh build with the [pinned tools](../PIN). From the project
root, run the following commands separately under the
[validation guard](VALIDATION.md#s11-trial-gates).

```text
make check-execution
build/execution/replay build/execution/vectors.bin
make check-execution-engine
make check-execution-bytes
```

The first command checks the [source laws](../test/execution/addition.lang),
rebuilds the program record from checked source and verifies the
[vector digest](../test/execution/vectors.sha256). The second repeats
just the standalone read. The last two run the separate engine and
mutation checks. The reader takes two consecutive pairs, each with
673 statement bytes followed by 156072 proof bytes. A short file,
trailing data or a failed check gives exit 1. Success gives exit 0.

| Public word | Result bytes in hex | Meaning |
|---|---|---|
| 19 | `0001000000000000002a` | Successful sum of 42 |
| 18446744073709551615 | `0000` | Successful absence on overflow |

The [fixture reader](../test/execution/replay.c) uses fixed expected
claims and checks a pin on the record in the file. In the
[C interface](../src/execution/execution.h), supply an independently
checked program and a trusted current claim to `xp_verify`. Keep all
live objects disjoint and the inputs fixed. A matching header or
record pin cannot authenticate the authority or establish freshness.
The tests publish the inputs and coins. They provide no confidentiality.

## Construction and remaining obligations

1. Specify a small first-order machine and prove that its traces agree
   with evaluation. Encode initial and final states, opcode selection,
   program fetch, operand ranges, carries, branches, read-after-write
   consistency, immutable inputs, bounded resources and exactly one
   transition into halt. Constrain every padding row to stutter after
   halt. Bind result bytes and lengths. Cover every error outcome.
2. Try the prime `2^31 - 2^27 + 1` as an engineering example. The
   [pinned field definition](https://github.com/Plonky3/Plonky3/blob/0d803737b681774186cd283b1fd2d8e493655c82/baby-bear/src/baby_bear.rs)
   gives a comparison point. The two-adic valuation of `p - 1` is 27.
   Count padding, masks and low-degree extension when fitting a radix-two
   evaluation domain. Prove limb, carry and byte ranges so field equality
   cannot hide word overflow. Choose an extension and unbiased challenge
   sampler with a justified error budget. A field element alone offers
   too few challenges for a strong bound.
3. Express these conditions as polynomial constraints with explicit
   degree bounds. Commit to randomized trace and auxiliary oracles.
   Derive challenges after the messages they bind. Specify the quotient
   identity and decomposition, opening reductions, batching, folding,
   final degree check and consistency of every authentication path.
   [FRI](https://doi.org/10.4230/LIPIcs.ICALP.2018.14) tests proximity
   to a Reed-Solomon code. The constraint reduction must still relate
   proximity to valid computation.
4. Pin transcript framing, domain separation, hashes, leaf order, salts,
   index sampling and the exact transform from the public-coin protocol.
   Independently implement a bounded verifier in TinyCC. Before allocating
   or indexing, check every field encoding, shape, degree, domain, round,
   opening count and proof length against the trusted profile. Require
   complete consumption and a positive query count. The
   [pinned FRI verifier](https://github.com/Plonky3/Plonky3/blob/0d803737b681774186cd283b1fd2d8e493655c82/fri/src/verifier.rs)
   offers comparison cases. Audit its assumptions before any reuse.

## Two independent arguments

**Quantum soundness.** Prove completeness first. For false statements,
derive the algebraic reduction error including random linear combinations,
permutation tests, degree, proximity, batching and repetitions. Quantify
the adversary, oracle access, adaptivity and query budget. Show the
round-by-round hypotheses for the *whole* interactive oracle proof, then
bound the loss from commitments and the noninteractive transform.
[Fiat-Shamir Security of FRI and Related SNARKs](https://eprint.iacr.org/2023/1071)
studies particular protocols. Match every variant and parameter before
using a bound. Specify a concrete security target and sum all applicable
errors. If claiming knowledge, supply the independent extraction argument.

**Privacy.** Declare leakage, including public bounds and all visible
sizes. Pad secret-dependent lengths and use fresh private randomness
with a specified entropy and failure contract. Construct a simulator
from the public statement for the intended quantum verifier with side
information. Account for all correlated views of a witness, including
auxiliary columns, quotient pieces, evaluation points, repeated queries,
folds, final coefficients, authentication paths and transcript challenges.
Show that masking survives these joint observations and composition across
proofs. Check the degree and independence needed after quotient splitting.
See [A note on adding zero-knowledge to STARKs](https://eprint.iacr.org/2024/1037).
Handle timing and other implementation leakage separately.

For one possible transform,
[Succinct Arguments in the Quantum Random Oracle Model, theorem 8.6](https://eprint.iacr.org/2019/834.pdf#page=42)
gives a conditional route for its BCS construction. The soundness result
uses round-by-round soundness. The privacy result needs honest-verifier
zero knowledge of the underlying protocol. Verify the exact commitment
and oracle construction, simulator, query losses and assumptions. A
different transcript or hash requires justification. Name the idealized
oracle assumptions and assess any concrete hash instantiation separately.
The record hash in S3 supplies neither argument.

## Evidence and EVM feasibility

Keep a tiny reference prover, independent verifier, valid transcripts
and negative cases. Change a statement field, dependency, instruction,
carry, memory row, halt, padding, output, opening, path, transcript order
or final polynomial. Include truncated, oversized and noncanonical proofs.
Compare reference and optimized computations on the same vectors. Use
the [docket-lang experiment](../probe/SOURCES.md#docket-lang-experiment)
for test ideas only.

Only after fixing a reviewable off-chain profile, price the same verifier
on a named EVM fork. Measure code and deployment size, proof bytes,
calldata, decoding, transcript hashes, field and extension arithmetic,
path checks, memory expansion, worst stack use and all exits. Compare
the sum of worst-case gas costs, including dispatch and forwarding, with
an enforceable caller allowance and the fork limits. Compare both valid
and malformed bounded inputs with the off-chain verifier. Reject the
contract route if the limits, R1 or cryptographic assumptions fail.
Report the shortfall. This study authorizes no deployment.
