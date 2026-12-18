# What the addition experiment establishes

This is a conditional argument about the relation in src/execution.
The experimental reader must stay outside production admission. A pass
does not identify a runner, authenticate a view, establish freshness
or certify a target image. The caller must supply a checked program
and the expected observation independently. The reader reconstructs
all 673 statement bytes before reading the 156072 proof bytes.

## Relation and target boundary

The trusted caller checks the source and supplies the output of
xp_record. The record starts with pv11plus, the 206-byte canonical IR
and the Word dependency identity. The admitted plan is ARG 0, ARG 1,
TRY_ADD 0 1 with two words and an optional word result. The record
also binds the Wasm, JS ES module and Cancun artifacts in that order,
with allowances and the EVM cost fields. A Keccak pin restricts the
record. Rebuild it locally from the checked entry. The pin alone
cannot establish provenance. Admission and the compiler's separate
refinement obligations still apply to each artifact. The AIR proves
no Wasm, JS or EVM instruction trace.

The public request and authority must be nonzero. The observer,
observation time and observed word must match authority, epoch and x.
The caller authenticates these premises. The witness opens SHA-256
of the eight ASCII bytes PV11open, a 32-byte nonce and big-endian y.
Use a fresh unpredictable nonce. A matching opening is existential.
Inferring a particular opening chosen earlier requires binding.
Pre-entry refusals have no execution. This plan has no completed
error, transaction, view change or page authentication.

### Why the rows constrain words

On the trace domain each selector is a row indicator. The edge factor
is one through row 126 and zero at row 127. Each update copies its old
value except at a selected write. No write crosses the last row.

* SHA state bits, unpacked schedule bits and carry bits satisfy
  b(b-1) = 0. The initial block fixes the tag, y, padding and 384-bit
  length. The eight free nonce words and the two words linked to y
  shift through position 1, which is decomposed into bits. Each newly
  expanded word enters position 15 and then passes through the other
  decomposition at position 14. Thus every half-word used is bounded,
  including the private input. After 48 expansions the window shifts
  in zeros for the remaining rounds.
* The bit formulas implement XOR, choose and majority. The two halves
  of each sum are linked by the low carry. Expansion adds four words,
  the two state updates add at most seven, and feed-forward adds two.
  Their outgoing carries fit two, three and one bits respectively.
  Both sides of each integer limb equation are below 8*65536, well
  below p. Hence equality in the field enforces integer equality.
  The initial state, 64 transitions and feed-forward at row 64 bind
  the digest, assuming the SHA constants and rotations are correct.
* Four 16-bit limbs of x and y stay immutable. Registers start at
  zero and load on rows 64 and 65. On row 66 each limb adds its two
  registers and the previous limb's outgoing carry, starting at zero.
  Boolean next-row sum bits and carries make this decomposition unique.
  The program counter, operands and opcode are fixed by the schedule.
  The halt flag rises at 67 and stays high through 127. The final carry
  selects absence on overflow (two zero bytes). Otherwise the result
  is status zero, tag one and the eight big-endian sum bytes. The
  statement requires zero unused payload and the exact length.

## Wire format and challenges

All integers are big-endian. The 64-byte header starts with pv11stmt
or pv11fri1, followed by fourteen 32-bit words in xp_header order.
They fix p, generator, H size, mask size, domain size, width, trace
and batch degree bounds, query and fold counts, final coefficient
count, proof and statement sizes and retry cap. A field element is
one 32-bit word strictly below p. An extension element is two such
words, base coefficient first. Reject any unused input.

### Statement offsets

The [encoder](../src/execution/wire.c) uses the following zero-based
offsets. The fixed statement stores the observed triple once, after
checking it against the trusted observation. The proof reader requires
byte equality with this encoding.

| Start | Bytes | Content |
|---:|---:|---|
| 0 | 64 | Statement header |
| 64 | 486 | Checked program record |
| 550 | 32 | Request identifier |
| 582 | 32 | Authority |
| 614 | 8 | Epoch |
| 622 | 8 | Public word x |
| 630 | 32 | Opening commitment |
| 662 | 1 | Actual result length, 2 or 10 |
| 663 | 10 | Status, option tag and word, with zero fill for absence |

Within the [record](../src/execution/bind.c), offsets 0, 8 and 214
start the eight-byte tag, IR and 32-byte dependency hash. At offsets
246, 314 and 382 each target contributes a Keccak-256 digest, a
four-byte artifact length and four eight-byte charges for steps,
frames, stack and bytes. EVM adds the gas grant, depth, call ceiling,
creation frame and total creation cost at 450, 458, 462, 470 and 478.
Depth uses four bytes. The other four values use eight bytes each.

### Transcript and packets

Frame Keccak-256 inputs with PV11, then 32-bit kind, index, payload
length and the payload itself. For tree t use kind 256+t on the
zero-based leaf index with 32 fresh salt bytes and row data. Use
512+t on the heap index (root 1) with left then right child hashes.
Paths list siblings bottom up. The seven trees have 2048, 2048,
1024, 512, 256, 128 and 64 leaves respectively.

Start the transcript at 32 zero bytes. Absorb the previous digest
concatenated with each message at kind 768+step, index zero. Step 0
absorbs the statement, step 1 the proof header and trace root, step 2
the Q and B root together, steps 3 through 7 the five intermediate
roots and step 8 the nine final coefficients in increasing order.
The proof prefix therefore takes 64 + 7*32 + 9*8 = 360 bytes.

Use kind 1024+id on the current digest with attempt indices 0 to 63.
Keep the low 31 bits of each of the first two words. Require both
below p and the second nonzero. Take the first success or abort.
Draw alpha (id 0) after step 1, gamma (1) and beta zero (2) after
step 2, then beta one through five (3 through 7) after the respective
roots. For draw j from 0 through 11 use kind 1280+j, index zero on
the final digest and the low ten bits of the first word. Each packet
has four trace openings, two Q and B openings and five opposite pairs
of folded openings. Consume exactly 12976 bytes even for a duplicate.

### Verification limits

The [standalone reader](../src/execution/verify.c) rejects wrong
sizes before taking any slice. It keeps a pointer and remaining length.
It checks each field word before arithmetic and consumes each path in
the order below. Start with pair index i and visit the lower member
first in every pair.

| Openings per query | Payload after salt | Siblings per path | Total bytes |
|---|---:|---:|---:|
| Four trace rows at i, i+16, i+1024 and i+1040 modulo 2048 | 1920 | 11 | 9216 |
| Two rows of Q then B at i and i+1024 | 16 | 11 | 800 |
| Five pairs of folded values | 8 | 10, 9, 8, 7, 6 | 2960 |

For each next domain, reduce the prior index modulo its half size
to obtain the lower index. The removed bit selects the value that
must match the preceding fold. Check the last fold against the final
polynomial. Each query uses 16 leaves and 146 siblings. The twelve
queries require 1944 leaf and path hashes in all. The program pin,
nine transcript messages, at most 8*64 challenge attempts and twelve
index draws bring the maximum to 2478 Keccak-256 calls in `xp_verify`.
The largest framed hash input has 1968 bytes. The reader checks each
packet length and requires zero bytes left. Its arrays have fixed
sizes and its loop bounds come from the profile. It assumes valid
disjoint buffers, adequate native stack and correct host arithmetic.
It shares the residual equations, field helpers, encodings and hash
code with the prover. Its path checks, challenge schedule, quotient
check and fold calculations do not call the prover.

## Completeness

Take a trace satisfying all 615 equations on all 128 rows. The
Lagrange selectors have degree at most 127. In air.c the nested XORs
and majority have at most three trace factors. The update multiplies
them by one selector sum. The selected SHA round constant is itself
multiplied by the round selector, giving degree at most 254 for
that term. No trace factor multiplies this selector product.
Work over p = 2013265921 with generator 31 and extension u^2 = 31.
Write H for the order-128 subgroup, Z = X^128 - 1 and h for its
generator. The evaluation coset is 31 times the group of order 2048.
Advancing by 16 positions multiplies X by h. Z never vanishes there.

Each of 480 interpolated columns T has degree below 128. Replace it
by T + ZR with independent uniform R of degree below 64. Values on
H are unchanged. Each residual has degree at most 3*191 + 127 = 700.
Their combination with successive powers of alpha vanishes on H,
so division by Z gives Q of degree at most 572. For uniform extension
polynomial B of degree below 576, the word mixed at gamma is

    B + gamma Q + sum_j gamma^(2+j) (1 + gamma^480 X^384) T'_j

where T' denotes the masked columns. Its degree is below 576.
Splitting F(X) = E(X^2) + X O(X^2) gives E + beta O on the squared
domain, exactly the line evaluation through opposite points. Six
folds give degree below 9. Honest openings agree with every path and
coefficient, including repetitions. This requires successful sampling,
consistent encoding and successful local allocation and execution.

With independent uniform draws the union bound for exhausting a
64-try sampler is at most

    (480*64 + 2*576) (1-p/2^31)^64 + 8 (1-p*(p-1)/2^62)^64.

The second term assumes independent ideal digest responses. An entropy
source failure is separate. A callback that returns success on biased
or short output violates the contract. Public fixtures provide no
secrecy.

For each base coefficient the prover takes the low 31 bits of a
fresh four-byte draw and rejects values at least p. Stop on the first
accepted value, fail after 64 attempts and stop immediately on a
callback error. The 6080 leaf salts each require 32 further independent
bytes. Keep the opening nonce independent of all those draws. Discard
all output on failure.

## Soundness with fixed classical words

Assume binding to whole classical arrays before each fresh challenge,
including the initial trace before alpha, Q and B before gamma, and
each word before its fold challenge. Fix the final coefficients before
12 independent uniform pair indices sampled with replacement. Each
field challenge is uniform on the p*(p-1) non-base elements. The
following counts condition on each previous history. They permit
adaptive choice of later words.

### Decoding a word depending on a challenge

At n distinct points x_i let the word values w_i(t) be polynomials of
degree at most k in the next challenge. Suppose n >= d + 2e. Except
at most ((d+1)(e+1)+n)k challenges, agreement with a degree-below-d
polynomial at n-e or more points implies simultaneous agreement of
all coefficient words on every agreeing coordinate.

To see this, form the homogeneous system A(x_i) = w_i(t) L(x_i)
with deg A < d+e and deg L <= e over the rational function field.
Only the e+1 locator columns depend on t. If full column rank, a
nonzero maximal minor has degree at most (e+1)k. Agreement forces it
to vanish by taking the product locator for the errors and A equal
to the locator times the decoded polynomial.

Otherwise take a maximal independent column set and one dependent
column. Cramer's rule after clearing the pivot minor gives a nonzero
polynomial solution whose entries have degree at most (e+1)k.
L cannot vanish identically since A would have n roots. Choose d
coordinates where L(x_i) is a nonzero polynomial. Exclude the roots
of these d polynomials. At any remaining successful challenge A
equals L times the decoded polynomial by agreement on at least d+e
points. Thus interpolation of w on the chosen d points supplies
the decoded polynomial, with coefficients of t-degree at most k.
Exclude at most nk more challenges where a nonidentical coordinate
residual vanishes. Every remaining agreement is a polynomial identity
in t. This argument needs no guess of the error set.

### From pairs to rows

If 688 starting pairs pass, at least 1376 positions agree initially.
After i squarings their images cover at least ceil(1376/2^i) positions.
Apply the lemma backwards from the final polynomial. At fold i use
n = 2048/2^i, d = 576/2^i and e = floor(672/2^i) for i = 6 down to 1,
k = 1. At i = 6 this means at least 22 of 32 points and at most ten
errors. The input to the lemma at each step is the word of lines
through the preceding fixed pairs, evaluated at that fold challenge.
Its coefficients are fixed before the draw. A later polynomial can
depend on the draw since the lemma covers every possible fit.
Recover both line coefficients and hence both values on each
agreeing pair. The reconstructed polynomial E(X^2)+X O(X^2) has
degree below 2d. For the batch use i = 0 and k = 961. The gamma
powers separate B, Q, all columns and their shifted copies. A shifted
column and X^384 times its column agree at 1376 points, more than
their maximum degree 959. Thus the column has degree below 192.

The recovered columns are unique before alpha since two such fits
agree at least 2*1376 - 2048 = 704 times. Their coefficients lie
in the base field by interpolation. At least 704 points have both
the current and next rows in the agreement set. The cross-multiplied
identity has degree at most max(700,575+128) = 703, so holds everywhere.
At any violated row on H a nonzero polynomial in alpha of degree at
most 614 would vanish. This accounts for the last exceptional event.

Summing the seven lemma bounds and 614 as in test/execution/bounds.c
gives 375277461. For an unsatisfiable AIR instance the ideal acceptance
probability is at most

    375277461 / 4053239666646712320 + (687/1024)^12 < 0.008315367.

At 687 pairs the guaranteed intersection drops to 700. The degree
argument then fails. A single transcript already shares all twelve
queries. Raising the entire bound to a power would need independent
repetitions with an appropriate conditional guarantee.

## Quantum soundness remains open

Even a quantum strategy sending classical words to the interaction
above is subject to the conditional count. The concrete verifier
receives roots instead. It derives challenges from public hashes.
No argument here extracts fixed words from those roots or bounds
adaptive quantum searches over prefixes. A transfer would need a
round-by-round argument for this exact order, a commitment theorem
and a transform loss as functions of the adversary's oracle queries.
Ordinary collision testing cannot supply them. There is no concrete
security level or knowledge claim.

## Privacy of a single ideal view

Consider a fixed true statement and a passive observer. Give the
simulator the public claim and checked program only. The public data
include the answer, observation, commitment and identifiers. Successful
addition may itself reveal the other operand by subtraction. Overflow
restricts its range. The sizes and profile are public. This experiment
does not hide consequences of the statement.

In a model with independent random tree labels, condition on the
labels and transcript coins through gamma. The pad B translates the
entire mixed polynomial uniformly in the space of degree below 576.
It follows that the simulator can sample that polynomial first,
independently of the trace. Compute all six folds, nine coefficients
and the query schedule together. Conditioning on them preserves the
trace masks. Each query asks for two opposite rows and both successors.
For m distinct requested rows, m <= 48, the evaluation map on 64
mask coefficients has rank m by its first m Vandermonde columns.
Multiplication by nonzero Z values preserves rank. Sample one uniform
base value per distinct row and column. Reuse each on every overlap.

Compute Q at each requested point from those two rows and the public
selectors. Solve for B at that point by subtraction from the sampled
mixed word. These are exactly the conditional values, including their
correlations with every revealed fold and final coefficient. Use one
fresh salt per opened leaf and consistent labels for all shared paths.
The model maps internal inputs and opened leaf inputs to those labels.
This describes the distribution intended by test/execution/simulate.c
with independent ideal coins. Its seeded tests only check consistency.

### Limited quantum observation model

Assume a fresh independent random function for the tree domain with
injective tree, level or node, and leaf framing. Assume distinct inputs
by position, independent 256-bit salts, a single publication, and
auxiliary information independent of these fresh coins and this oracle.
Assume the simulator can replace oracle values at publication. The
following hybrid explains why those assumptions matter.

There are 6080 leaves and 6073 internal nodes. Couple an honest tree
to random labels by assigning each node input its independent label
bottom up, keeping a common random function elsewhere. Before release,
compare oracle access to that assigned function against the untouched
function. In the untouched experiment no labels, salts or proof have
been revealed. For a fixed query address the probability of hitting
an assigned input is at most 12153 / 2^256 by the hidden salt or
child label and a union bound. This requires the transcript domain
to be independent and the statement fixed before these coins.

After release compare full assignment against assignment only at
internal nodes and opened leaves. In the latter experiment each
unopened salt remains independent of the observer's state, even
given the path labels and all opened data. The corresponding bound
is 6080 / 2^256. For either comparison, changing a function on a set
of query weight w changes the query state by norm at most 2 sqrt(w).
Telescope from the experiment without the hidden assignments, using
unitarity and concavity of square root. For q0 pre-release and q1
post-release queries this gives a distinguishing advantage at most

    2 q0 sqrt(12153 / 2^256) + 2 q1 sqrt(6080 / 2^256).

In the first comparison keep the same full assignment after release.
In the second keep the same untouched oracle before release. This
order prevents treating a published path as hidden. The remaining
view uses only the public simulation above. This is a programmable
oracle experiment. It does not implement programming of Keccak, cover
auxiliary information correlated with the fresh oracle, adaptive
statements, coin reuse, multiple proofs, failure leakage or timing.
Those gaps and the separate soundness gap keep O6 open.

## Offline Cancun study

The test assembler in test/execution builds a separate reader. Supply
a trusted 32-byte Keccak digest of the expected statement, followed
by the statement and proof. A caller letting the prover choose that
digest loses the link to the expected observation. The 156777-byte
frame exceeds the existing 8201-byte comparison caller by 148576 bytes.
The study uses its own caller and leaves existing admission unchanged.

The test counts instructions with bounded multiplicities, including
retry paths. Each canonical field component is below p < 2^31.
The fold difference lo + p - hi and the sum with Q before the last
gamma product can each reach almost 2p. Bound each operand component
of an extension product by 2^32. Packing at bit 128 keeps ac and
ad+bc separate in the low 256 bits, since ac < 2^64 and ad+bc < 2^65.
Compute the discarded bd term separately. Then ac + 31 bd < 2^69.
Normalize both components before reuse. The two dot products sum
at most 615 products of canonical components per lane, below 2^72.
The final division by two in a fold multiplies a sum below 3p by
(p+1)/2, also within one lane. These bounds rely on canonical input
checks and the specified order of reductions. A general proof of the
emitted bytecode remains open.

| Component | Gas ceiling |
|---|---:|
| Frame and decoding | 3446 |
| Transcript | 139181 |
| Authentication paths | 1685520 |
| Field work | 715105 |
| Constraints | 8991632 |
| Folds | 74088 |
| Total child | 11608972 |

The image has 13396 runtime bytes, 13406 init bytes, stack peak 8,
16384 memory bytes and at most 3522093 steps in the model. Creation
costs 2682072 in the local frame and 2937890 including the surrounding
charges. Separately, allowing 16 per calldata byte plus 21000 base
gives 14138404 for a top-level call, 861596 below the study's 15000000
test threshold. This is arithmetic under the pinned Cancun schedule.

The parent reserves 14730 for setup and copy, 61594 for expansion,
100 warm or 2600 cold access and G + floor((G-1)/63) to forward G.
This covers its 20 gas tail from the retained share. Totals are
11869665 warm and 11872165 cold. One less fails the grant test.
The test parent returns the success flag, the low byte of the return
size and the verdict to the local harness. The fixed child returns
one byte on both normal exits. The length byte alone would accept
other sizes congruent to one modulo 256 with an arbitrary child.
The harness checks all three bytes and the pinned child trace.
An exceptional exit supplies no affirmative answer.

The pinned local engine used 10995920 and 10995657 child gas for
the two valid vectors. A short frame, changed expected digest,
changed opening and changed last path byte returned zero at 56,
387, 272266 and 10987989 gas. A late failure can cost almost as
much as success. The comparison model rejected 27 malformed, stale
or unsupported frames and agreed with C on 33 rebuilt counterexamples.
No remote execution, admission for arbitrary programs or deployment
is implied.
