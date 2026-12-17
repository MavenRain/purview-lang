# Checked JS ES modules

[Wasm](TARGETS.md) stays first. S9 adds a second target for the same
checked entries. One file implements one entry. It has no imports,
Wasm engine, host callback, dependency on a file name or access to a
program database. The checked launcher uses TinyCC and the Node
version in [PIN](../PIN). [S10](EVM-TARGETS.md) adds a third target
for a subset of these entries.

## Try one entry

Start in the repository root. Use a new file name for each `-o`.
The compiler creates a private file exclusively. It reports `IO`
and exits 2 if the destination already exists.

```text
make build
build/langc js test/kernel/entries.lang plus
build/langc js test/kernel/entries.lang plus -o build/plus.mjs
build/langc check-js test/kernel/entries.lang plus build/plus.mjs
build/langc run-js test/kernel/entries.lang plus build/plus.mjs 0x00000000000000130000000000000017
build/langc run-js test/kernel/entries.lang plus build/plus.mjs 0xffffffffffffffff0000000000000001
```

The check prints `ok`. The two calls return `0x0001000000000000002a`
(19 plus 23 gives some 42) and `0x0000` (overflow gives none).
`js` without `-o` prints the identity, capacities, file size and charges.
Here `plus` needs 76,086,944 steps, 9 frames, 1,032 stack slots and
4,210,714 bytes. The launcher reserves the exact certificate by default.
Append `--limits 76086944 9 1032 4210714` to exercise it explicitly.
Subtract one from the first limit to get `REFUSE_STEPS`.

```text
build/langc js lib/d4/entries.lang rootRows -o build/rootRows.mjs
build/langc run-js lib/d4/entries.lang rootRows build/rootRows.mjs 0x0000000000000009010000000000000000
build/langc js lib/d6/entries.lang checkEnvelope -o build/checkEnvelope.mjs
build/langc run-js lib/d6/entries.lang checkEnvelope build/checkEnvelope.mjs 0x000000000000001901000000000000002000000000000000010000000000600001
```

The first call returns `0x000100000000000000020100`. The second
returns `0x0001000000000000000106`. The inner 06 is the envelope
decision for a reported length one byte over 6 MiB. It is a successful
data result. A malformed outer length is a loader refusal. See the
[row](BYTE-TARGETS.md) and [page](PAGE-TARGETS.md) guides for the
inner encodings, limits and meaning of each answer.

## What is checked

1. `program` checks the entire source before selection. The same
   `checked_entry` or `checked_bytes` path as T1 supplies the entry.
   Unsupported demand, evidence, type, recursion and bound cases
   keep their exact errors. Dead alternatives still have to check.
   No literal from a JS file can become a definition or an opcode.
2. [The emitter](../src/target/js.c) encodes the common IR and
   checks it with `ir_decode` or `byte_ir_decode` against that entry.
   The JS file contains the complete lowercase hex image as `ir`.
   It includes the rules, definition and type digests, name, layout,
   IR charges and instructions. Its name bytes remain hex. The
   compiler never inserts a source identifier as executable text.
3. Rows and pages use the selected literal operation in the common
   IR. `byte_build` checks the pinned primitive expansion and resolves
   its control flow. The JS file gets the decoded tables and initial
   data. There is no Wasm binary or dynamic code generation in the
   file. The JS runtime implements the decoded operations directly.
4. The target adds its own charges with checked arithmetic. A separate
   reader consumes the emitted grammar. It checks every field, both
   fixed runtime fragments and the end of the file. The Makefile
   [pins the fragments](../test/js/template.sha256). `check-js` and
   `run-js` repeat the checks from source and require exact size and
   byte equality with the fresh result. This rejects another entry,
   a different type with identical code, a stale rule, an altered
   table or check, a noncanonical spelling, truncation or extra code.
5. The launcher checks the complete input and allowances, executes
   the reference IR and checks the primitive machine when applicable.
   It then runs the validated ES module, compares the entire framed
   reply and reserves the final copy as described below.

These steps add no kernel rule, conversion, proof shortcut, record
field or new IR version. A changed proof or type still goes through
the [same identity and replay checks](TRANSACTIONS.md). A different
rule profile fails even if it would compute the same word. The rules
remain `s8-v6`. A JS file is a derived artifact. It cannot authorize
a store migration. Program transactions and the transitions of an
authenticated view have different state and identities.

### File shape

`js-v1` is ASCII with LF endings and at most 524,288 bytes. In order
the exported constants are `ir`, `steps`, `frames`, `stack`, `bytes`,
`inputMax` and `outputMax`. All numeric fields are nonnegative safe
integers in canonical decimal. The common fragment defines `run` and
the boundary checks. Scalar files then have the scalar fragment.
A row or page file instead has these private lowercase hex strings
and the byte fragment.

| String | Decoded fields in order |
|---|---|
| `functions` | Four big-endian u32s per function. Start pc, argument count, result count and total local count. |
| `tape` | Big-endian u32 opcode, u32 argument and u64 immediate per instruction. |
| `initial` | The initialized read-only data bytes. |

Indices in the first two fields count records. At run time the loop
uses four u32 slots per record. A branch names the label whose
argument gives the destination pc. Its immediate gives the restored
operand height. The decoded table has at most 84 functions and
12,700 instructions. The page profile reaches both bounds. The
older library has 5,227 decoded instructions. The generated files for
`plus`, `rootRows` and `checkRange` are 6,994, 178,610 and 420,319
bytes respectively on the pinned build.

## Host boundary and admission

The module exports

```text
run(input, output, work, depth, slots, space)
```

A successful result is the number of bytes written from offset zero
in the output view. A refusal returns a fixed string and leaves the
output view unchanged. The input view is read-only. On success the
tail of the output also stays unchanged.

- Use two disjoint fixed, attached, non-shared `Uint8Array` views on
  different buffers. Either view may have a nonzero byte offset.
  Reserve `outputMax` bytes even for `none`. The boundary uses captured
  intrinsic getters for the typed array brand, length, backing buffer
  and its flags. A proxy, a lookalike or a detached, shared or resizable
  buffer fails before the machine runs. It never calls a supplied
  iterator, `set`, numeric conversion or property getter.
- Pass exactly four nonnegative safe integers after the two views.
  The exports `steps`, `frames`, `stack` and `bytes` give their minima
  in order. The CLI accepts canonical unsigned decimal up to
  18,446,744,073,709,551,615. It compares in C and sends the exact
  required charges to JS. No caller u64 passes through a JS number.
- Scalar words use eight big-endian bytes. Check the full input length
  and every argument, including unused flags and indices, before the
  first instruction. Byte inputs start with a big-endian u64 length.
  Check the high half for zero and the low half against the entire
  remaining size before copying. Inputs up to 8,192 bytes fit the
  8,200-byte frame. Answers allow 9,216 bytes plus the ten-byte header.
  Both answer layouts preserve the initial success byte. Interpret
  tags according to the checked result type. `00 00` can be false or
  none, and `00` alone can be unit.

| Condition | Result |
|---|---|
| Missing, extra or unsafe numeric argument at the export | `REFUSE_BOUND` |
| Too little work, depth or stack, or space | `REFUSE_STEPS`, `REFUSE_STACK` or `REFUSE_MEMORY` |
| Bad views or insufficient destination | `REFUSE_MEMORY` |
| Malformed frame, invalid flag or index | `REFUSE_ENCODING`, `REFUSE_TAG` or `REFUSE_INDEX` |
| Dynamic machine check fails, including the 64 partial reads case | `REFUSE_BOUND` |
| Wrong file or disagreement with a complete reference answer | `REFUSE_MODULE` |
| Unavailable host, exception, signal, diagnostic or malformed host reply | `REFUSE_HOST` in the CLI |
| Valid program result such as overflow, invalid claim, unavailable or absent | Encoded data, including `none` where specified |

The [TinyCC launcher](../src/target/js-host.c) owns the R1 admission
point. The raw export alone supplies a computation for preflight.
A number cannot guarantee a JS engine's allocation, compilation,
stack or exception behavior. The launcher handles those risks before
admission for **each particular call**, as follows.

1. Check the budget. Allocate the reference, receive and destination
   arrays in the private, bounded arena. Check the complete input
   with the decoded IR. For a primitive, also execute the typed
   machine in the C reservation. Require its dynamic checks to pass
   and compare the result with the IR.
2. Put the exact checked bytes and a fixed call with lowercase hex
   input in a private temporary stream. Use a new Node process,
   module mode, empty environment, no add-ons and no string code
   generation. The launcher chooses `node` on the trusted search
   path. It requires `v23.10.0`. It never reopens the original
   artifact path or executes text from a mismatched file.
3. Require a normal zero exit, empty stderr, EOF on both pipes,
   a four-byte `50 56 39 01` prefix and exactly the expected number
   of result bytes on stdout. Read at most one extra reply byte and
   one diagnostic byte. Consume at most 2,000 idle polls, requesting
   10 ms per wait. A timeout stops and reaps the child. Check every
   returned byte against the reference. Touch the whole destination.
4. **Entry.** Deliver the verified JS bytes from private memory with
   one bounded C loop. There is no second VM invocation. Printing
   hex is outside the operation. A loader failure has no admitted
   execution, result or transaction.

The physical host must provide a correct, trusted build and runtime,
valid OS process and file semantics, exclusive live storage, stable
backing for touched memory, adequate native stack, execution time
and freedom from interruption or quota withdrawal through delivery.
Use a trusted `PATH` and private scratch space. The build and loader
need their own stack, kernel arena (256 MiB cap), disk, pipe and
process resources. Node has a 128 MiB old-space setting. This is
only one part of the loader's memory use. There is no claim of a
portable process RSS bound or worst-case scheduling time. Errors
in these services can prevent admission. The enclosing driver must
supply the external guarantees or refuse. Do not treat a direct call
in an arbitrary realm as R1 admission. In particular, preloading a
module or catching a JS exception cannot reserve future GC or JIT work.

## Charges

Let `I` and `O` be the maximum framed input and output byte counts,
`K` the scalar instruction count, and `D = 134217728` the existing
primitive dispatch allowance. Start with the exact common IR
certificate. Add the following amounts. All sums and products are
checked. The final exported values must fit `2^53 - 1`.

```text
H = 128 * (524288 + 65536 + 4096 + 4*I + 6*O + 1)

                    scalar                 rows or pages
steps               H + 16384*K            H + 512*D
frames              8                      8 + 32
stack slots         1024                   1024 + 32*195
bytes               4194304                4194304 + 524288
```

These are conservative charges for logical word operations, byte
accesses, control and fixed storage. See also the [scalar](TARGETS.md),
[row](BYTE-TARGETS.md) and [page](PAGE-TARGETS.md) reference costs.
File I/O, OS services, source checking, parsing and compiling JS,
engine bookkeeping and any external instrumentation are loader costs.

- `H` covers the module, page and IR spans. Allow 128 operations per
  byte. Hex encoding writes two characters per input byte. Decoding
  accumulates one digit at a time for two or eight digits. Per digit
  there is one lookup, one test, a subtraction, a multiply and add,
  index and loop work. Field checking does one more pass and file
  comparison one further pass. This leaves room for framing, zeroing,
  the two initial page copies, scalar argument validation, the
  reference comparison, transfer and delivery. The four input and
  six output spans allow full copies even when the response is short.
- Each scalar instruction has fixed operand and result work. Even
  charging 128 operations per iteration, 64 division steps or the
  16 limb products, eight initializations and seven carry steps fit
  with over 8,000 operations left for dispatch, checks and stores.
- On each of the two primitive machines the counter starts at `D`.
  Every dispatch, including a back edge or return, uses one. Also
  charge each initialized local and every byte of a load or store.
  Check before subtracting. A dispatch has fixed work aside from
  those loops. It selects one case from fewer than 80, reads at most
  four instruction and four function fields, and performs one
  operation, branch, call or range check. Even a linear selection
  and a two-half rotate fit 256 word operations per machine per
  charge. A local or byte iteration needs fewer than 32. Refuse if
  the counter runs out before return.
- The JS call graph is fixed. The export calls the evaluator, then
  at most the machine and one primitive helper, or arithmetic and
  one limb or comparison helper. Reserve eight frames with 128
  logical words each. The primitive's 32 explicit frames each use
  128 locals, 64 operands and three link fields. There is no JS
  recursion or operand array growth.
- Scalar typed storage has 264 pairs of u32s, 264 tags, eight u16
  limbs, eight exact numeric accumulators, the IR bytes and the
  result. The primitive tables use at most `16*(84+12700)` bytes.
  Add 4,096 initialized bytes, a 65,536-byte page, `32*192*8`
  register bytes, `32*3*4` link bytes and the result. Each case is
  below 384 KiB including the JS request and reply. Allow two
  512 KiB C source buffers, a private request stream below 544 KiB,
  two bytes per module character, 384 KiB for the machine arrays,
  and 512 KiB for remaining C objects, scratch, wire copies and
  logical stack. This fits 4 MiB. Add the separate 512 KiB C
  primitive reservation. The exact host arrays are allocated before
  use. The admitted loop needs only the already allocated receive
  and destination arrays and its live native frame.

## Correspondence argument

This is a hand argument about the checked templates and bounded
machines. It is separate from [finite evidence](VALIDATION.md) and
from a [proof of execution](EXECUTION.md).

### Scalars

Represent a word as `hi*2^32 + lo` with two unsigned 32-bit halves.
No single JS number contains the combined word. Arguments occupy
slots 0 through 7 and instruction `i` writes slot `8+i`. By the IR
checker, `0 <= i < K <= 256` and a register read is of an earlier
result. The type determines which halves and tags matter. Reading
four bytes by successive powers of 256 is exact. The boundary
establishes the argument invariant.

Induct on the next instruction. Argument, literal, unit, index and
value operations copy their encoded values. None and some set the
option tag. A conditional copies the selected slot and tag. Compare
the high half first. For addition, carry from a low sum at most
`2^33 - 2` and test the high sum for overflow. For subtraction,
return zero if the left operand is smaller, otherwise subtract the
low borrow from the high difference.

[Multiplication](../src/target/js/scalar.mjs) uses four limbs of
16 bits. Each column contains at most four products and the carry
from its predecessor, below `2^35`. These integers and division by
`2^16` are exact. Propagating carries gives eight limbs. A nonzero
upper limb means overflow. Checked operations then return none.
For plain addition and multiplication the IR fit evidence excludes
overflow. Restoring division considers the 64 dividend bits from high
to low. Before each step the remainder is below the nonzero divisor
and no larger than the prefix already read. Doubling and inserting
the next bit fits the next prefix, so it fits 64 bits. One comparison
and at most one subtraction restore the invariant and choose the
quotient bit. Division or remainder by zero gives none. The final
slot determines the response type, tag, length and big-endian bytes.

### Rows and pages

Relate the [JS state](../src/target/js/bytes.mjs) to the
[resolved machine](../src/target/byte-exec.c) at each instruction.
The same table and start pc, zeroed page, restored data, framed
input and stack pointer establish the relation. Live locals and
operands are equal as pairs of halves. A call saves the return pc,
parent operand height and result flag. It copies only the i32
arguments, clears the remaining locals and advances by 192 slots.
The decoder checks the signature, operand effects, bounds and the
acyclic direct call graph. Every return restores the saved state.
The top-level stub has only its length argument. Its return checks
the restored stack pointer. Old local and operand bytes outside the
live ranges cannot affect a later invocation.

Control instructions use the same resolved labels and heights.
i32 arithmetic narrows modulo `2^32` with typed writes and
`Math.imul`. Signed comparisons use signed 32-bit conversion.
i64 logical operations, equality, unsigned order and shifts use the
two halves. Mask shift counts to six bits, exchange or clear the
appropriate half at 32 and handle a residual shift of zero separately.
The high half of each live i32 is zero. The effective address is the
sum of two u32s. Even after adding eight it is exactly representable.
Require the entire access within the same allowed span as T1 before
indexing memory. Only initialized data and the actual input are
readable in those two reservations. Stores cannot change either.
Loads and stores use little-endian byte order inside the machine.
The external layout stays big-endian. Check the stack pointer after
every change, including alignment and the 4,096-byte lower bound.

Each transition has the same charge, updated state and dynamic
refusal condition. The counter bounds every path even when a loop
is taken. A failed transition ends preflight. A successful return
also passes the independent length and option check. The C launcher
requires exact equality of the JS bytes with the IR reply on that
input. This last check covers even a discrepancy in the expansion,
host or implementation on a particular run.

## Scope and tests

Run `make check-js` from the root. Each comparison driver starts
with the original source, IR and independent Wasm checks. It saves
the exact framed cases in private temporary storage. The JS client
checks the module against the IR, reconstructs the target charges,
imports the exact file and compares the complete answers and shared
input failures. Host-specific failures are counted separately.
`make check-js-files` isolates the CLI and file tests.

The `tcc-js` host kit supplied a useful single-file model. Its
exception paths, growing data structures and unbounded host calls
do not supply this admission contract. S9 keeps the same bounded
scalar and literal primitive fragments as T1. It adds no wire
codec, authenticated disk state, Rust correspondence, remote proof
or guarantee for another JS engine. The concrete obligations in
[verification](VERIFICATION.md) and [commands](COMMANDS.md) remain
open. Non-lattice post-quantum zero knowledge and tooling remain
later work.
