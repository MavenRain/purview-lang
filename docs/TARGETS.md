# Checked scalar executables

S6 implements the common first-order IR and its first target, WebAssembly.
The compiler and checked launcher are part of the TinyCC host. The S1 kit
has a different language, writer and runner. It cannot certify this profile.
For byte lists, separate budgets and module layouts, see [row
entries](BYTE-TARGETS.md) and [page entries](PAGE-TARGETS.md).
All three profiles use the same current
rules identity. Regenerate files produced with earlier rules.

## Run an entry

Run these commands from the checkout root. Use unused output names.
The inputs are 19 and 23, each an unsigned eight-byte big-endian word.

```sh
make build
build/langc eval test/kernel/entries.lang plus 19 23
build/langc ir test/kernel/entries.lang plus
build/langc abi test/kernel/entries.lang plus
build/langc ir test/kernel/entries.lang plus -o build/add.pvi
build/langc build test/kernel/entries.lang plus -o build/add.wasm
build/langc check-wasm test/kernel/entries.lang plus build/add.wasm
build/langc eval-hex test/kernel/entries.lang plus 0x00000000000000130000000000000017
build/langc run-ir test/kernel/entries.lang plus build/add.pvi 0x00000000000000130000000000000017
build/langc run-wasm test/kernel/entries.lang plus build/add.wasm 0x00000000000000130000000000000017
```

The text answer is `ok some 42`. All three byte answers are
`0x0001000000000000002a`. With `0xffffffffffffffff0000000000000001`
the checked addition returns `0x0000`, meaning `ok none`.
The export also returns a byte count, so that two-byte answer is
distinct from a rejected call.

- `ir` prints the identity, layout, costs and instructions. `abi`
  describes the actual Wasm export and its second resource check.
  `build` without `-o` prints the module as lower-case hex with `0x`.
- `-o NEW` writes the binary artifact with exclusive creation. A refusal
  precedes file creation. Discard a partial file after an I/O error.
- `check-wasm` checks the entire module against a freshly checked
  definition. Both run commands do this binding again for their own
  artifact. No stored success or caller-supplied hash grants admission.
- Either run command takes an optional `--limits STEPS FRAMES STACK BYTES`
  after the input. Use four canonical decimal unsigned 64-bit numbers.
  Omission requests exactly the recomputed certificate. A C caller must
  pass an allowance. A missing, partial or smaller reservation cannot run.
- Exit 0 includes modeled outcomes such as `none`. Exit 1 includes
  target argument errors such as a partial `--limits` and refusals
  during source checking, lowering or admission. An unknown command,
  a missing source-file argument or an artifact I/O failure gives exit 2.
  [S9](JS-TARGETS.md) adds `js`, `check-js` and `run-js` with the
  same scalar IR and layouts. [S10](EVM-TARGETS.md) adds `evm`,
  `check-evm` and `run-evm`. Require the Cancun entry gas separately.

## What can run

[Entry selection](../src/kernel/main.c) checks the prelude and the
whole source under the usual kernel rules, including every law. Select
a user definition. The source view has at most 512 slots including 11
prelude definitions. An entry name occupies 1 to 63 bytes. These are
executable identity limits. Checking a theorem needs no machine layout.

[Lowering](../src/kernel/profile.c) uses the same scalar plan as
`certify`, `eval` and `eval-hex`. There can be zero to eight explicit
parameters. Their types and the result must have a fixed layout.
The checker can reduce closed type heads and static bounds. Each
function binder must be present in the term and the layout may not
depend on its value. The body is read as checked syntax, including
both arms and every referenced definition it expands. A copy of a
closed term costs as much as the original. There are no residual
calls, closures, loops, heap pointers, readers or imports.

| Value | Bytes in argument order or after the result envelope |
|---|---|
| `Nat` | 8 bytes, 0 through 2^64 - 1 |
| `Fin n` | 8 bytes, strictly below the checked positive constant `n` |
| `Flag` | `00` or `01` |
| `Unit` | empty |
| `Option Nat`, result only | `00` for none, `01` then 8 bytes for some |

A successful result starts with `00` and occupies 1 to 10 bytes.
There is no padding. The textual spelling of the empty input is `0x`.
The launcher checks the full binary input length before narrowing it
to an i32. The CLI requires exactly two lower-case hex digits for
each expected byte and rejects any suffix. Check every tag and index,
including unused arguments. A failed decode has no answer.
There are no digest, list, map, dependent pair or general sum codecs
in this version. These bytes are distinct from D4 commitments, D6
witnesses and S3 program records.

The S5 proofs connect [one step](../lib/cells/tick-entry.lang) to
`invert` and [three input bits](../lib/d3/presence-entry.lang) to
`presenceEntry`. Build those scalar implementations. `oneAdvance`,
a residual application and a term containing even an unselected
`hcomp` have no such lowering. A finite bound on observation depth
alone cannot bound how often a reader runs or how much work it does.
See [cells and histories](CELLS.md) for the general results.

## Identity and binary formats

[Entry identity](../src/target/entry.c) uses the checked declaration
trace, before the separate profile demands. Follow the durable proof
links back to earlier slots, including type inputs and support. Hash
the needed types and definitions in forward order with the existing
[s8-v6 encoder](../src/db/record.c). Every reference in a record
therefore uses its checked dependency hash. Unrelated slots and local
binder names need no new identities. Changing a written type can
invalidate an artifact even if it would still return the same number.
The entry name is an additional selector. No store is opened or
upgraded. These hashes rely on the same identity assumptions as S5.
The [client test](../test/target/client.c) retains the exact S6
and S7 `price` IR and S7 `rootRows` IR. It checks their rejection
and compares the current bytes, including S8 `provePoint`.
Fresh checking and exact byte comparison are both required.

The C interfaces are internal. Follow the [CLI](../src/kernel/main.c)
through `program`, entry selection and `checked_entry` in a fresh
kernel. Keep that IR as the expected value. Pass untrusted bytes
separately to `ir_decode` or `wasm_launch`. An `ir_check` on a
hand-built structure can check layout and cost but cannot establish
that its plan came from the declaration named by its hashes.
Only the fresh source check and complete artifact comparison
establish that connection.

### IR v1

[The common encoder](../src/target/ir.c) uses the fields below in order.
Integers are unsigned big-endian. There is no native structure padding.
Let `A` be the input count, `I` the exact input bytes, `O` the maximum
result bytes and `K` the instruction count.

| Field | Encoding |
|---|---|
| Format | ASCII `pvir` then byte 1 |
| Identity | Rules, definition, type, 32 bytes each |
| Selector | One length byte and exactly those name bytes |
| Layout | `A` in one byte, then `A` input descriptors and one result descriptor |
| Sizes | One byte each for `I` and `O` |
| Certificate | Steps, frames, stack, bytes, eight bytes each |
| Code | Two bytes for `K`, then `K` instructions of 12 bytes each |

A descriptor is a one-byte kind and an eight-byte inclusive maximum.
In order from zero the kinds are word, flag, unit, index and optional
word. Their maxima are `2^64 - 1`, 1, 0, `n - 1` and `2^64 - 1`.
An instruction has four single bytes `op x y z` and an eight-byte
immediate. Unused fields must be zero. The destination is its zero-based
position. Opcodes in order from zero are

```text
arg nat flag unit index value none some if
add mul sub le eq try-add try-mul div mod
```

`arg` uses argument `x`. Literals use the immediate. `value` and `some`
use register `x`. `if` selects `y` when `x` is true and `z` otherwise.
Binary operations use `x` and `y`. Every register read must precede
the destination. The final register is the result. The exact length
is `139 + nameBytes + 9*(A+1) + 12*K`, at most 3,355 bytes within
the 4,096-byte cap. Validate the freshly generated IR and compare all
bytes and the length before taking any slice from the supplied IR.
Decode and check the recovered plan again. The [price vector](../test/target/client.c)
fixes the complete encoding independently of the reader.

### Wasm v1

[Emission](../src/target/binary.c) fixes the Wasm v1 header, one
function type `(i32) -> i32`, function 0 of that type, one
unshared linear memory of minimum and maximum one 65,536-byte page,
the two exports `memory` and `run`, and one body. The only further
section is the custom section `purview.v1`. After the standard name
come a four-byte IR length, the complete IR image, three four-byte
counts for instructions, locals and peak operands, then the four
eight-byte target charges in IR order. These custom data use big-endian
integers. Wasm fields use the standard section format and shortest LEB
encodings. The full file is bounded at 32,768 bytes.

The loader checks the exact translation of the fresh IR, including
every section, local group, instruction, immediate, size and custom
byte. This excludes alternative exports, imports, extra code, tables,
calls, starts, global state, data, growth and trailers. A separate
[body decoder](../src/target/verify.c) reads the supplied instructions,
checks bounded signed and unsigned LEB values, validates types and
addresses and recomputes the charges. It leaves private decoded
instructions for [the launcher](../src/target/launch.c). A Wasm
validator alone cannot establish entry identity or this cost contract.

The launcher checks the full host length before conversion to `i32`,
checks all values and reservations and instantiates a zero page. It
places the input at offset 0 and invokes `run(I)`. Output starts at
64. A direct caller must supply the complete input at offset 0
and pass its exact byte count. The export checks that count before its
first load, then checks tags and indices before any store. Invalid
lengths, including negative bit patterns, or invalid fields return
length zero with no write. An admitted call returns 1 to `O` bytes.
Only those bytes form the answer. A direct ABI call does not by itself
establish the host contract.

## Correspondence and safety argument

This is a hand argument about the admitted fragment. Assume the checked
source judgement, the kernel's stated scalar reduction rules, correct
arithmetic and memory semantics on the host and the caller conditions
below. It does not assert normalization of the entire kernel or supply
an S11 execution proof.

The name `plus` alone does not identify the [S11 entry](../test/execution/addition.lang).
The experiment fixes its `Word` dependency, both entry hashes, the
rules and all 206 IR bytes. It also commits to the emitted files and
their allowances. The [row argument](EXECUTION-ARGUMENT.md) concerns
that IR. Applying it to any target still requires the target checks
and the caller assumptions.

**Claim.** For a checked entry that the profile accepts, each canonical
input and sufficient reservations, the source scalar result, its plan,
the decoded IR and the validated Wasm export give the same answer bytes.
All admitted execution paths terminate within the certificates.

**From source to registers.** Substitute the decoded arguments for the
explicit binders. Induct on the finite expansion consumed by the builder.
An argument names exactly its binder. A referenced definition is closed
and earlier, so expansion evaluates that definition with no dynamic call.
Literals give their scalar values. `Unit` has a unique value.
`finValue` retains the value of the index. The static `Fin` bound stays
in the type check, the argument check and the result range check. For
`some` and `none` use the presence bit and, only when present, the
payload. A branch agrees by the induction hypothesis on its test and
chosen arm. Evaluating both arms in the machine adds work but cannot
introduce an effect or failure, by the totality check on each arm.

The only fit evidence discarded is a checked `fits` or a chain of
aliases ending there. The typing judgement ties it to the same operands.
It cannot affect scalar reduction. The range pass separately checks
safety even if the proof is omitted from the machine. Types used solely
to select a layout have already reduced to that layout. No path value,
transport, Kan operation, proof parameter or arbitrary function is erased
to obtain a result. A residual case has no code. In particular, matching
endpoints or a constant family alone cannot authorize dropping a term.
No directed step is converted into a path equality.

**Ranges and arithmetic.** [Plan inspection](../src/kernel/machine.c)
computes a kind and an inclusive upper bound for each register in order.
Arguments and literals satisfy their bounds. A conditional joins equal
kinds using the larger maximum. A scalar projection keeps its bound and
the result must fit the declared layout. With `M = 2^64 - 1`, addition
requires `a <= M - b` on upper bounds. Multiplication requires `b = 0`
or `a <= M / b`. Both tests precede bound arithmetic. Truncated subtraction
is at most its left operand. Equality and unsigned order give 0 or 1.
Checked addition and multiplication perform the fit tests on actual
operands, returning none on overflow. Checked division and remainder
return none for zero divisors. On success the result is the unsigned
quotient or remainder. These are exactly the source scalar rules. An
ordered array of `K` instructions implements the expansion with no
backward control transfer. Rechecking a uniquely decoded IR preserves
this induction.

**From registers to Wasm.** The first local is the length, followed
by `A` zero-initialized i64 argument locals and a pair of i64 locals
for each register. For every accepted argument, induction on the bytes
read gives the same big-endian prefix after each shift by eight and OR.
At each instruction boundary the operand stack is empty. Each earlier
payload agrees with its register whenever observable, and every option
tag agrees. The following cases preserve this invariant.

| Cases | Why the emitted instructions agree |
|---|---|
| Argument, literal, unit, index, projection | Local reads and bit-exact constants preserve the payload. Unit uses zero. |
| Some, none | Presence is one for some and initially zero for none. None has no observed payload. |
| Conditional | Select the false local on a zero test, else the true local. Use the same test on both components. |
| Equality and order | Compare i64 words with unsigned order and extend the boolean without a sign. |
| Add, multiply, subtract | Static bounds prevent observable wrap for unchecked add and multiply. Select zero on subtract underflow before exposing the modular difference. |
| Checked add and multiply | Use `a <= M-b` or `a <= M/d` for the tag, where `d` is 1 for zero `b` and `b` otherwise. For multiplication by zero this always succeeds. A wrapped payload on overflow cannot be observed. |
| Checked divide and remainder | The tag tests `b != 0`. Use the same positive `d` unconditionally, so even a discarded result cannot trap. |

No instruction extracts a payload from an optional word. Only the
conditional and the result encoder can consume it. The encoder writes
the envelope and any tag first, then exits early for none. Otherwise
it uses a single byte for a flag or shifts by 56 through 0 and stores
the low byte for a word. Those stores invert the decoder. Thus the
payload invariant implies equality of the complete, length-delimited
answers, including modeled failures.

**From Wasm bytes to the launcher.** The body decoder maintains a
stack of 32-bit and 64-bit types. Each accepted instruction has its
specified input and output types. A local access checks the full index.
A memory access consumes an i32 zero constant and an unsigned byte
offset in the input or output span. Alignment is zero. The validator
requires a nonzero fact for unsigned divide and remainder. It knows
that selecting a nonzero value on `eqz(b)` and that very local `b`
otherwise yields a nonzero word. A local write must leave the operand
stack empty, so it cannot invalidate a live fact.

Every `if` consumes the only stack value, an i32, and contains exactly
a constant, return and end. The only early returns are rejection at
length or field checks, or a completed none. The final end consumes
the literal maximum answer length and leaves no pending work.
The opcode loop implements the stack effects above using unsigned
words, including masked shift counts. It folds each checked conditional
return into one dispatch, equivalent on both branches. An induction on
the instruction position therefore agrees with Wasm execution. A
dispatch either advances or returns. No call, branch back, indirect
access, signed division, trapping conversion or allocation remains.

## Certificate and caller obligations

The units below are machine steps, activation frames, logical stack
slots and live bytes. They bound a single invocation. They do not
measure compilation, wall time, native CPU instructions or EVM gas.

| Quantity | Common IR | Wasm launcher |
|---|---|---|
| Steps | `1 + A + I + K + O` | `1 + 65536 + A + 2*I + O + L + N` |
| Frames | 1 | 1 |
| Stack | `A + 2*K` | `L + P + 2` |
| Bytes | `16384 + I + O` | `212992 + I + O` |

- The IR charges each argument and byte decoded, each expanded
  instruction, each possible result byte and completion. A register
  has two words. Code and the scalar frame have 8 KiB each.
- Wasm charges one page initialization, field and byte validation, the
  input copy, output copy, `L = 1 + A + 2*K` local initializations,
  every Wasm instruction `N` and completion. The instruction count
  includes all input decoding, result encoding, guards, both arms,
  early returns and the final end, even when some do not execute.
  `P` is the maximum operand height. Two more slots cover the
  function and conditional labels. The fixed 208 KiB holds the
  entire decoded program, locals, operands and page. Both profiles
  add the external input and maximum answer space.
- `1 <= K <= 256`, `A <= 8`, `I <= 64` and `O <= 10`. Before emission
  all operand indices are smaller than their destination or their
  argument count. The largest register index is 255. The largest
  Wasm local index is 520, with at most eight operands and 8,192
  instructions. These caps are checked independently. For example,
  the length check uses seven instructions, each argument at most
  49, each IR step at most 15 and the output at most 52. Thus even
  the loose bound `7 + 49*8 + 15*256 + 52 = 4291` fits.
- Certificate additions of `count * unit` first compare `unit` with
  `(UINT64_MAX - total) / count` for nonzero counts. Other offset
  sums use the preceding small caps. Byte writers check the space
  left before each span or establish the entire size in advance.
  Both profiles check actual C object sizes
  with 1 KiB left for the native execution loop. The host checks
  capacity, the whole certificate and input before entering that loop.

The last host setup operation clears the reserved page with one
fixed-size `memset` and copies at most 64 input bytes. The cost above
includes both, even though they precede entry. The call itself starts
at `run_export`, which makes no calls. On return, the launcher copies
the reported number of bytes, at most the checked maximum, then
records that count. For IR the corresponding entry point is `execute`.
It writes its complete answer into the reserved frame. Both loops use
only their validated code, fixed storage and unsigned word operations.

The launcher owns the reserved operand and local arrays. It needs
no dynamic Wasm control stack because the validator folded the
conditional returns. The caller must provide disjoint aligned buffers
of the stated sizes, keep the checked IR and artifacts immutable and
give this invocation exclusive use of the frame. Use a fresh checked
source environment, fixed-size objects and a preallocated stack with
sufficient remaining space. Account for the surrounding loader and
runtime separately. On a new host verify the compiler's frame sizes,
helper calls and arithmetic behavior, or refuse the build. Reserve
backing storage before admission and exclude asynchronous termination,
concurrent modification and quota withdrawal. A numeric allowance
alone cannot supply physical memory or scheduling guarantees.

For example, an embedding can assign each worker its own reserved
stack, frame and two byte buffers. Copy an input into the worker's
buffer while the worker is idle. Check the available stack against
the measured build, including the load phase. Keep the reservation
and input fixed through the last output copy. If the worker is busy
or any reservation is unavailable, refuse before the call. Scratch
space can change during validation. A refusal leaves the caller's
Wasm result buffer and length untouched.

The CLI creates its objects in the bounded source arena and on the host
stack before entry. The loading phase includes file I/O, checking,
hashing, canonical re-encoding and decoding. It can refuse. It needs
the normal kernel arena (256 MiB cap) and stack, including a temporary
32 KiB body buffer for the module check. Source fuel and depth remain
independent tool limits. No I/O, allocator, lazy compilation or growth
is needed in the admitted loops. An external Wasm engine must finish
validation, compilation and instantiation first and reserve its own
stack and resources. Disable interruption and fuel exhaustion or supply
an independently justified engine-specific allowance. The CLI uses a
fixed interpreter so it need not assume a third-party JIT meets R1.

For [the validation results](VALIDATION.md#s6-checked-ir-and-wasm)
and exact test scope, see `make check-target`. Passing finite cases
cannot establish correctness for every program or reserve resources
on a different host.
