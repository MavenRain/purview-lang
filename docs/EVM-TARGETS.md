# EVM bytecode for checked entries

The [S11 verifier study](EXECUTION-ARGUMENT.md#offline-cancun-study)
uses a separate test caller. Its input exceeds the comparison caller's
limit. None of the selectors or allowances below admits that reader.

Wasm comes first and the JS ES module second. The third target uses
legacy EVM bytecode with the Cancun rules in [PIN](../PIN). All commands
here are local. They need no node service, account, wallet or network.
Creation, calls and gas totals describe computation on fixed bytes.

## Try a scalar

Start with a fresh path for the image.

```text
make build
build/langc evm test/target/bounds.lang price
build/langc evm test/target/bounds.lang price -o build/price.evm
build/langc check-evm test/target/bounds.lang price build/price.evm
build/langc run-evm test/target/bounds.lang price build/price.evm 0x --gas 75
```

The last command prints `0x000000000000000013`, success followed by
19 in eight bytes. With 74 gas or no `--gas`, admission fails with
`REFUSE_GAS`. The grant covers every path from PC 0. A particular run
can use less. The optional suffix `--limits STEPS FRAMES STACK BYTES`
also caps the native reservation. Values are unsigned decimal words
without leading zeros. File creation uses exclusive access.

The source must pass the ordinary checker, including its laws.
The selected definition must have a supported checked entry. Reading
a file alone never supplies the expected source, layout or limits.
The first command after the build displays the definition, type and
rules hashes, lengths, resource bounds and gas figures.
`check-evm` validates the complete file. Execution uses the local
[checked launcher](../src/target/evm-run.c). The independent geth
binary is used in tests only.

## Scope and data

There is one entry at PC 0. Supply zero value and one complete
[common frame](../SPEC.md#7-target-and-instance-encoding) as all
calldata. Read the entire return buffer. There is no selector word,
offset table, padding or trailing input. Each instance fixes its
definition. The entry reads no account state, storage, logs or block
data. Its only possible call is to the fixed SHA-256 precompile.

* The [scalar profile](TARGETS.md) uses IR v1, all 18 operations,
  at most eight inputs, 256 instructions, 64 input bytes and ten
  result bytes. `Nat` and `Fin n` each occupy eight big-endian bytes.
  A flag is exactly 00 or 01. Unit takes no bytes. Check the total
  size, each tag and each index, including unused arguments, before
  evaluating the plan. Read just the high bits of a calldata word.
  Size checks cover every significant byte even at the last field.
* [Byte IR v2](BYTE-TARGETS.md) supports `sha256` (0) and
  `keccak256` (1). [Page IR v3](PAGE-TARGETS.md) supports
  `collectItems` (8) and `checkEnvelope` (9). The instruction
  and selector must be fixed at checking time. All other current
  byte and page selectors give `REFUSE_TARGET`. This includes
  `rootRows`, `checkRange` and `completedCalls`. An unsupported
  target produces no file.
* Both byte layouts start with the big-endian eight-byte length.
  Check 8 through 8200 bytes and equality of the full length plus
  eight to the frame size. The sum fits 65 bits. The common output
  reservation stays 9226 bytes. The largest actual replies here
  are 42 bytes for a digest, 20 for the collector and 11 for the
  envelope. The 9226-byte witness cases belong to other selectors.

Every success starts with 00. The unit reply is just 00. An option
uses a further 00 for absence or 01 followed by the payload for
presence. A present list includes its eight-byte length. A malformed
outer frame fails admission. The raw code returns zero bytes on
failed frame checks, distinct from every successful reply.
A valid outer frame can contain bad page data. Its reply can be
`00 00`. Checked arithmetic failure is also a successful absence.
A status code inside a present list is data. No path uses REVERT.

## Binding and file layout

The [emitter](../src/target/evm.c) encodes and decodes the selected
IR against the checked entry before lowering it. The existing
`pvir` formats, s8-v6 rule identity, program records and replay
checks stay unchanged. Keep all [evidence obligations](TARGETS.md)
including certificates for exact arithmetic and the demand checks on
both arms. No new erasure rule or database reader is involved.

The file is the exact ten-byte creation prefix followed by L runtime
bytes. The runtime consists of the executable body, the complete IR
and this 64-byte trailer. All integers are unsigned big-endian.

| Byte offsets | Width | Meaning |
|---|---:|---|
| 0..3 | 4 | ASCII `pvev` |
| 4, 5, 6 | 1 each | Format 1, Cancun 1, cost table 1 |
| 7 | 1 | Required frames starting with this entry |
| 8, 10 | 2 each | Body and IR lengths |
| 12, 14 | 2 each | Input and output reservations |
| 16, 18 | 2 each | Peak stack words and exclusive memory byte end |
| 20 | 4 | Upper bound on executed instructions |
| 24 | 8 | Entry gas G |
| 32, 40, 48, 56 | 8 each | Native steps, frames, stack words and bytes |

The validator first builds the canonical image again. It checks
length and every byte before taking slices at trusted offsets.
It decodes the bound IR, checks the executable prefix again and
recomputes the creation charges from the actual bytes. This binds
identity, program, fork, caller profile, resource figures and every
unreachable byte. The creation total stays outside its own byte
count. No execution falls through or jumps into the trailer.

## Lowering arguments

These are hand arguments about the generated code. The bytecode
checks below enforce stack, control, memory and cost constraints.
A proof of the entire translation is still open.

### Scalars

Keep a 32-byte slot at `32*(i+1)` for instruction i. The 256th
result ends at 8224. Only the final answer uses slot zero. The checked
plan refers only to earlier results. Its range check justifies the
exact operations, including those in the unchosen branch. Select by
multiplying the two results by a bit and its complement and adding.
Represent an absent word by zero and a present one by `2^64 + x`.
The high byte gives the option tag. Store the value right-aligned and
return exactly the statically known suffix with the success byte.
Absence takes its own two-byte exit.

A sum of two words fits 65 bits and a product fits 128. Test the
bits above bit 63 before committing a checked result. A negative
difference modulo `2^256` has a nonzero high part. Mask that result
to zero for truncated Nat subtraction. Mask the tagged quotient and
remainder to absence for a zero divisor. Push the right operand
before the left for SUB, DIV, MOD and GT. `lessEq` negates GT.
No result depends on narrowing an out-of-range integer.

### Byte lists and pages

The digest bodies copy exactly the payload to offset 64. Both the
copy and the hash use the full length modulo 8193. The guard has
already established the identity of this remainder with the length.
KECCAK256 hashes the unpadded payload. SHA-256 uses STATICCALL to
address 2 only. Require success and exactly 32 returned bytes before
using the precompile answer. Place the digest at 32 and the tagged
length in slot zero. Read 42 bytes from offset 22. Even the empty
message uses a present digest.

The [collector and envelope](../src/bytes/page.c) use the finite
S8 page inputs. Keep header lengths and counts as full words. Values
larger than the S8 saturation threshold compare above every relevant
cap. The collector's one exception for a first oversized item moves
the byte count above the cap with either representation.

* For `checkEnvelope` require exactly 25 inner bytes and one flag
  in range. A serialization failure returns status 9. Otherwise
  header 32, count 1 and size at most 6291456 give status 0. A
  different triple gives 6. Return one status byte inside the list.
* For `collectItems` the cursor starts at frame byte 17 or 25 after
  the optional limit and run count. Check both the minimum length
  and `cursor + 16*runs == frame size`. This calculation fits 69
  bits. It implies at most 511 runs or 510 with a limit. Each
  unconsumed run has two complete words. Reject any zero repetition
  count as data absence, even after a truncation.
* The count cap is at most 65536. Start with zero total, bytes and
  continuation bit. Before a truncation, take at most the remaining
  count and the repetitions. At positive item size, also limit by
  the quotient of the remaining 5242880 bytes by the size. Raise
  a zero quotient to one only for the first item. A zero-size item
  consumes no bytes. Once over the byte limit take nothing more.
  Thus a run product either fits the remaining byte limit or is
  one oversized item. A subsequent run still undergoes structural
  checks. Return status zero, eight bytes of count and one bit of
  continuation in its own byte, within the list. The cursor advances
  by 16 each time. The first unavailable run is detected before a load.

### Instruction checks

[The checker](../src/target/evm-check.c) decodes the actual executable
prefix. It records instruction starts, then checks each jump target
against them. Each JUMPI immediately follows PUSH2 of a JUMPDEST in
the body. Joins require the empty stack, as does the state after
the two operands of JUMPI or RETURN have been consumed. A return can
only be followed by a targeted label or the end of the body. The last
instruction must be RETURN. Every push is complete. Reject underflow,
a 1025th stack item, a dynamic destination, unknown opcodes and
unsupported memory accesses.

Forward branches visit each instruction at most once outside the
collector loop. A single backward edge is allowed. Match a literal
511 initialization at slot 480, the loop head, and the decrement,
duplicate, store and conditional branch at the end, all on decoded
boundaries. No other store may overlap the 32-byte counter. No copy
or call is allowed in a looping body. No jump can enter past the
initialization. Branches may leave the loop early. Each traversal
that returns to the head decreases the positive counter by one.
Charge the whole head through the branch 511 times. Natural
fallthrough after iteration 511 reaches the answer.

The abstract stack tracks small literals, lengths bounded by the
positive divisor 8193, and unknown values. Require literal memory
addresses and literal return sizes. Check both ends of each range
against the 16384-byte interpreter memory. Check the digest spans,
gas request and fixed address explicitly. Variable memory lengths
require a checked remainder bound. The static high-water mark covers
all paths. The exact image comparison also excludes spliced bodies
that would pass instruction checks alone.

## Gas and sizes

Use W(n) = ceil(n/32) and C(w) = 3w + floor(w*w/512). An empty
range requires zero words regardless of its offset. [Arithmetic
checks](../src/target/evm-gas.c) reject overflow before using a sum,
square or product. In particular the word square must fit u64.

For the runtime, add the following charges over the entire body,
including every guard and both sides of a branch. Apply the loop
multiplicity above. Add C of the largest word extent once. Expansion
charges telescope because each expansion pays the difference between
the new and old costs. Each dynamic path is bounded by the resulting
G. The checked local machine also charges actual operations and actual
memory expansion from a fresh, zero-cost memory.

| Cancun operation | Gas before memory expansion |
|---|---:|
| PUSH0, CALLVALUE, CALLDATASIZE, RETURNDATASIZE, POP | 2 |
| PUSH1 through PUSH9, DUP1, SWAP1 | 3 |
| ADD, SUB, LT, GT, EQ, ISZERO, SHR | 3 |
| MUL, DIV, MOD | 5 |
| CALLDATALOAD, MLOAD, MSTORE, MSTORE8 | 3 |
| JUMPDEST, JUMPI, RETURN | 1, 10, 0 respectively |
| CALLDATACOPY for n bytes | 3 + 3 W(n) |
| KECCAK256 for n bytes | 30 + 6 W(n) |
| STATICCALL to the warm SHA-256 precompile | 100 + at most 3132 used by the child |

The largest copy and digest use 256 words. SHA-256 requests exactly
3132 gas, the maximum of `60 + 12 W(n)`. Add 49 to G for the
forwarding cap, even if the remaining instructions could supply
that margin. Precompile address 2 is warm at the start of a Cancun
transaction. The checked local implementation reserves two available
frames here and one elsewhere. The test engine checks success and
compares the resulting digest bytes with the reference. No storage
refund or returned child gas is needed to justify the bound.

### Creation

Require 1 through 24576 runtime bytes (EIP-170), no initial EF
(EIP-3541) and 1 through 49152 initcode bytes (EIP-3860). The two
size limits apply independently. The specific wrapper limits initcode
to 24586 bytes. It accepts no appended data or constructor arguments.

```text
61 HH LL 80 60 0a 5f 39 5f f3
```

PUSH2 of L, DUP1, PUSH1 of 10 and PUSH0 give a peak of four. CODECOPY
reads [10, 10+L) into [0, L). PUSH0 and RETURN use the retained L.
The fixed charge is 16 gas. Copy adds 3 W(L), memory adds C(W(L))
and deposit adds 200 L. The sum is `create_frame`. This is also the
gas tested in a local direct creation frame. The enclosing arithmetic
is checked separately.

Let D(B) be four times the zero-byte count plus sixteen times the
nonzero count in bytes B. Assume zero value, no access list, no other
data, no refunds and ordinary Cancun intrinsic charges.

| Offline context | Sufficient gas |
|---|---|
| Entry frame | G at PC 0 |
| Top-level call | 21000 + D(calldata) + G |
| Top-level creation | 53000 + D(initcode) + 2 W(10+L) + create_frame |

`call_total_max` uses 16 times the input reservation in place of D.
`create_total` counts every actual byte, including the trailer.
For an enclosing limit require a positive need, at least that much
supplied and no more supplied than the remaining allowance.
No balance, fee, inclusion or state-transition claim follows.

### Caller guarantee

A host must reserve the actual engine resources and meter **before**
the first opcode. Checking GAS inside the callee cannot ensure this.
The local launcher instantiates its own meter with exactly G after
checking the requested allowance. It never contacts geth. An external
caller must independently guarantee the destination code, fork, zero
value, calldata, stack and available depth. Refuse if any is missing.

For a nested STATICCALL request exactly G. Subtract all prior work,
account access (2600 cold, 100 only if known warm) and incremental
expansion for the union of both spans. The previously paid extent
is in bytes. Let X be what remains and P the full continuation,
including copying, checking return size and bytes and any further
calls. [The forwarding check](../src/target/evm-gas.c) requires

```text
X - floor(X/64) >= G
X - G >= P
```

For positive G write G = 63q + r with 1 <= r <= 63. At X = 64q + r
the cap is G. One less yields G-1. Monotonicity gives the minimum
`G + max(floor((G-1)/63), P)`. Check the arithmetic before use.
A numeric budget or computed threshold supplies no physical reservation.
Nested creation is outside this profile.

## Checked launch and host assumptions

Use [the C interface](../src/target/evm.h) with exactly one fresh
checked entry. Keep code, input and allowance immutable. Supply
disjoint live objects, exclusive eight-byte aligned scratch and the
entire reply reservation, including space for a present answer when
the result is absent. File and source checks precede admission.

1. Reconstruct the image, verify its complete contents and recheck
   the charges. Require an explicit gas permit, enough EVM depth
   and all four native reservations. Check capacity and overlap.
2. Run the checked IR on the supplied input. It retains the original
   errors for size, tag and index failures. Execute the validated
   EVM code in private memory. Require the same success length and
   every result byte. An unavailable allowance, failed validation
   or mismatch refuses before delivery.
3. Admit only the bounded copy of the computed EVM bytes and the
   length store. No other engine runs after this point. Scratch may
   change on refusal. The caller's output and count stay untouched.

The interpreter uses eight little-endian 32-bit limbs internally
and explicit big-endian loads and stores. Addition, subtraction,
multiplication and shifts implement the 256-bit operations. Every
DIV and MOD here uses two inputs that fit u64. The machine checks
that fact, handles zero explicitly and checks every address before
a host access. A separate operation counter bounds the loop even
for zero-cost exits. The SHA-256 case checks the actual cap after
expansion and access and charges the actual digest length.

The 131072-byte scratch reservation contains the spend counter
(eight bytes), 1024 stack words of 32 bytes, 16384 memory bytes,
16384 IR scratch bytes and 9226 comparison bytes. The following
reservations are **in addition** to the corresponding IR budget.
I and O are the input and output reservations, N is the measured
instruction bound, and native stack words are eight bytes.

| Quantity | Added allowance |
|---|---|
| Native frames | 32 |
| Native stack words | 32768 |
| Bytes | 262144 stack + 262144 code + 131072 scratch + 24586 image + I + O |
| Steps | 131072 + 4(I+O+32) + 8192 N + 256 * 65536 |

These are conservative accounting units for bounded work, separate
from gas or CPU instructions. The first two step terms cover scratch,
buffer passes and output. Each ordinary instruction has bounded
stack operations on 32-byte words. Multiplication visits 36 limb
pairs, shifts visit at most eight limbs, and an ordinary word load
or store handles at most 32 bytes. Reserve 8192 word or byte steps
per instruction. A payload copy is covered by the buffer passes.
There is at most one hash. SHA-256 uses at most 129 blocks of 64
rounds and Keccak at most 61 permutations of 24 rounds. The last
term reserves 256 complete blocks at 65536 steps each, including
padding, absorption and output. The IR computation has its own
independent allowance. These loop counts and the implementation
review are hand arguments.

As for [Wasm](TARGETS.md#certificate-and-caller-obligations), a
host must establish actual stack, code, backing storage and
uninterrupted execution. Keep the loader, kernel arena, OS and
diagnostics separately provisioned. The CLI allocates its buffers
in the bounded source arena before delivery. It assumes the measured
build, ordinary flat pointers, valid objects, working C library
primitives and no concurrent modification, quota withdrawal or
asynchronous termination. Recheck native frames, helper calls,
integer widths and arithmetic on a different build. Refuse without
those guarantees. The local engine has no JIT or post-entry I/O.

## Comparisons and limits

`make check-evm-files` checks arithmetic, mutations, bounds and CLI
requests. `make check-evm` adds the pinned independent local engine
and compares the same frames on the evaluator, IR, Wasm and JS.
Use `make check` and `make check-sanitize` for the complete gates.
The [validation notes](VALIDATION.md) give counts, sample costs and
limits. The geth tests use a fresh prestate, matching gas limit and
command allowance, activation checks and exact first trace gas.
They inspect the whole final record, including errors even at exit
zero. The batched caller checks the success bit, full return size
and bytes of every child. For successful data the charged local
cost must equal the child's trace cost through RETURN.

A feasibility check reused T1's resolved instruction format as
a fixed 16-byte table after an 18-byte read routine. The table and
routine alone take 83650 bytes for the 5227 row instructions or
203218 bytes for the 12700 page instructions. They exceed both
size limits before handlers, constants or identity. A direct
instruction read in the local engine does not test those size
limits. The experiment rules out this particular layout. It gives
no impossibility result for specialized implementations. Keep each
remaining selector refused until a complete lowering passes.

The tests establish finite agreement under the specified machine
and caller assumptions. General refinement and [proofs of
execution](EXECUTION.md) remain open. The finite page data supplies
no concrete proof wire, storage engine, authenticated persistence,
Rust correspondence or evidence for a remote computation.
