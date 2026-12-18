# Checked byte entries and Wasm

This guide covers the S7 [publication and difference entries](ROOTS.md#row-interface).
For S8's separate module, selectors, counters and the current shared
machine layout see [the page guide](PAGE-TARGETS.md).
The [scalar target](TARGETS.md) retains its layouts and instruction set.
Both require a fresh checked definition. Neither the file nor an
untrusted caller selects its own expected identity or budget.

## Source and records

```text
make build
build/langc certify lib/d4/entries.lang rootRows
build/langc ir lib/d4/entries.lang rootRows
build/langc abi lib/d4/entries.lang rootRows
```

`byteRun` takes two arguments, a `Fin 17` and a `List (Fin 256)`.
Its result is `Option (List (Fin 256))`. The kernel checks both inputs.
Reduction demands a concrete selector and then list cells and bytes.
It leaves a neutral demand stuck. The first cell past 8,192 known
bytes gives none. A completed input costs an additional `4096 + 16*n`
units of source fuel. The input and output scratch (8,192 and 9,216
bytes) and all constructed terms use the capped kernel arena. Fuel,
depth and arena exhaustion remain checking errors. Data results and
target reservations are separate.

Conversion compares two stuck calls at their respective argument types.
The checker records conversion requirements. The [replay checker](TRANSACTIONS.md)
reconstructs and re-evaluates them under the candidate definitions.
The appended binary term uses tag 95 and arity two, selector before
input. The rules preimage includes the new descriptor, selector order
and bounds. S7 used `s7-v5`. Adding `pageRun` in S8 changes the
rules to `s8-v6`, including the definition, type, proof, store and
target identities of row calls. Keep historical images under
their own descriptors. A new compiler refuses incompatible stores,
including old exports, and refuses artifacts with stale bindings.

The target accepts one direct lambda whose body is `byteRun` applied
to a fixed literal and the bound argument itself. The checker verifies
the whole arrow type. Extra parameters, dynamic selectors and an
unbounded residual computation cannot borrow the certificate. The
entry identity uses the declaration trace before lowering. A later
target check cannot silently change a definition hash.

The native primitive in [src/bytes](../src/bytes) is trusted computing
code in this kernel. The kernel can check paths by reduction on concrete
calls. The arbitrary-state laws use the [separate guest definitions](ROOTS.md).
Neither the independent C model nor linking the same primitive source
into Wasm constitutes a general proof of refinement.

## Artifact bytes

Byte IR has one instruction. `pvir` with version byte 2 distinguishes
it from scalar IR. Integer words below are unsigned big-endian.

| Offset | Size | Data |
|---:|---:|---|
| 0 | 5 | `70 76 69 72 02` |
| 5 | 96 | Rules, definition and type identity in that order |
| 101 | 1 + N | Name length and exactly N name bytes, 1 through 63 |
| 102 + N | 1 | `01` for the row layout |
| 103 + N | 16 | Raw input and result caps, two 64-bit words |
| 119 + N | 32 | Steps, frames, stack and bytes, four 64-bit words |
| 151 + N | 3 | Instruction count 1, opcode 95, selector 0 through 16 |

The reader regenerates all `154 + N` bytes from the checked entry and
requires exact length and content before reconstructing the instruction.
A file with a different budget, name or trailing byte fails just like
one with the wrong operation.

TinyCC builds the compiler, writer and checked launcher. The Makefile
also builds a freestanding Wasm integer library with the pinned Clang
and wasm-ld tools. It has no libc imports. The build checks the
[template digest](../test/s7/template.sha256) before embedding this
11,077-byte library. The template is a build product. Its wrapper
contains the signed LEB literal 47 at offset 155. The writer checks the
surrounding bytes and replaces just that literal by the one-byte
nonnegative selector. A final custom section has ID zero, a two-byte
unsigned LEB payload length, the length-prefixed name `purview.bytes`,
version 1, four 64-bit Wasm charges and the whole byte IR. Its payload
length is `47 + IR size`. For `rootRows` the IR has 162 bytes and the
finished module has 11,289. The reader requires the canonical module
byte for byte and independently decodes the program.

### Decoder and launch

[The decoder](../src/target/byte-decode.c) accepts the fixed section
order, MVP integers, one memory of exactly one page, one initialized
mutable stack pointer, exports `memory` and `run`, and one data segment.
It admits at most 16 signatures, 32 functions in this profile, 128
locals including arguments per function, 64 operand slots per frame,
64 nested labels and 8,192 instructions total. It checks canonical
LEB values, section and body ends, operand types, access widths,
alignment hints, index bounds and the wrapper shape. It rejects
recursion by computing transitive closure on 32 call bitsets. There
are no imports, indirect calls, host callbacks, growth, division,
unreachable instructions or floating point. The pinned program has
5,227 body instructions including ends. Two more constants initialize
the global and the data offset.

The export is `run(i32 framedSize) -> i32`. Zero signals an invalid
frame when calling the raw export. A positive value gives the exact
framed reply length. Use a fresh initialized instance, leave its
stack and constants alone, put the entire framed input at offset
45,056 and read exactly the returned length at 53,264. The checked
launcher rejects bad outer inputs before entry. An external engine
needs its own validation, reservation and interruption policy.

| Half-open byte interval | Use |
|---|---|
| `[0,40960)` | Downward stack. The interpreter also rejects a stack pointer below 4,096 or off a 16-byte boundary. |
| `[40960,45056)` | Read-only data reservation, 504 initialized bytes in this template. Only the initialized data bytes are readable. |
| `[45056,53256)` | At most 8,200 read-only input bytes. Only the actual frame is readable. |
| `[53264,62490)` | At most 9,226 result bytes |
| Other | No guest memory access |

Block and loop labels have empty results. A branch drops to the
recorded base and goes past the block or back to the loop body.
A call removes exactly its arguments, initializes all callee locals
and uses a new frame. The wrapper only reads local zero. Each
reachable continuation has its checked stack shape. In particular,
unconditional transfer permits only an end before resuming ordinary
typing. The machine uses unsigned operations with masked shift
counts, explicit sign extension and little-endian byte loads and
stores. It tests the 64-bit sum of base, immediate offset and width
against the allowed spans. No access straddles spans.

[Launch](../src/target/byte-wasm.c) checks the file, scratch, budget
and input. It computes a bounded native reference and preflights
the decoded Wasm on this input. A failed dynamic check or exhausted
counter gives `REFUSE_BOUND`. A differing answer gives `REFUSE_MODULE`.
Both happen before admission. On admission it runs that same Wasm a
second time, then copies the witnessed byte count to the caller.

**Determinism argument.** The code, constants, lengths, input and
budget stay fixed. Both passes reinitialize the page, global,
program counter, live operands and reachable locals. The call graph
is acyclic. Every dispatch, frame initialization and memory transfer
has the same inputs at the same step by induction on the first run.
The witnessed execution therefore cannot reach a new address,
exhaust its counters or produce a different length on the second run.
This argument requires exclusive use of the reservation throughout.
It establishes the admission discipline for these runs. A full formal
simulation remains open. The [S11 addition experiment](EXECUTION.md)
does not cover `byteRun`. In particular, the SHA-256 computation in
its trace checks one fixed opening and length.

## R1 charges for one invocation

These are upper bounds in machine units. They are independent of
wall time and CPU instruction counts. As in [S6](TARGETS.md#certificate-and-caller-obligations),
file I/O, source checking, hashing definitions, decoding, linking,
checking the certificate and validating code are loading work. Reserve
the normal tool arena, temporary artifacts and loader stack separately.
The S7 budget additionally charges the reference computation and the
entire dynamic Wasm preflight even though they precede admission.

| Quantity | Native evaluator and byte IR | Checked Wasm |
|---|---:|---:|
| Steps | 939550750 | 1208169551 |
| Frames | 32 | 64 |
| Logical stack words | 16384 | 22624 |
| Bytes | 295954 | 840722 |

These are the same worst-case charges for all selectors. `I = 8200`,
`O = 9226` include framing. Each product is checked before addition
against the remaining unsigned 64-bit space. The reader recomputes the
certificate. A missing or short allowance in **any** component gives
a refusal. A short or overlapping buffer cannot be repaired by a large
numeric allowance.

```text
native steps = 1 + (I + 2*O + 1)
             + 8192*65536 + 4096*65536 + 512*262144
native bytes = 131072 + 131072 + 16384 + I + O
Wasm steps   = native steps + 2*134217728
             + 2*(65536 + 4096 + I + O + 1) + O + 1
Wasm bytes   = native bytes + 524288 + 16384 + 4096
Wasm frames  = 32 + 32
Wasm stack   = 16384 + 32*(128 + 64 + 3)
```

The native charge includes dispatch, input decoding, output encoding,
copy and completion. The evaluator shares the IR allowance even when
it can write directly to the caller. The first two byte reservations
cover the host stack and code with constants. Another 16 KiB covers
the IR frame. The Wasm allowance adds 512 KiB for the machine, 16 KiB
of module bytes and 4 KiB of IR bytes. In particular the machine holds
the page, data, reference reply, 32 function descriptions, 8,192
decoded instruction slots and 32 frames. Each frame has local and
operand banks and three indices. Padding is covered by the size check
on `ByteMachine`. Labels become resolved targets in the code. There
is no extra growing control stack.

Per Wasm pass the counter charges one dispatch per instruction
including branches, one unit per callee local copied or initialized
and one per byte loaded or stored. The other terms cover page clearing,
data installation, copying input, the wrapper argument, result checks,
final copy and completion. The entire 4,096-byte data reservation is
charged. Read and write effects of an instruction are part of its
dispatch cost. Failure of a dynamic limit in the first pass refuses
the call. Nothing relies on a wall-clock limit to stop admitted code.

### Hand bounds for the native instruction

A native step here is a byte access or a word operation (including
a word access, comparison or control transfer). The three product
terms are separate allowances for block compression, ordered scans
and the remaining row and node work. The following deliberately
loose estimates count the loops in [the bounded implementation](../src/bytes).
These estimates apply to source operations. The generated code needs
the additional host checks below.

1. **Sizes.** There are at most three input tables of 16 rows, a
   forest of 16 opaque children, 1,024 bytes per key and 2,048 per
   value. At most 32 material or opaque paths enter one fold.
   Charge one node to each terminal path including prefix values.
   Every remaining vertex has at least two children, so at most 31
   more vertices occur. Skips are represented by depths. The work
   arrays have 32 paths and 63 nodes. Ethereum groups slots by
   account. Each slot and exterior belongs to at most one group
   and each account appears once at the top. Two published endpoints
   together have at most 32 rows and no exterior. Thus all folds
   together have at most 32 nonempty path inputs and fewer than
   64 nodes, plus at most 32 empty storage roots or the empty state.
2. **Images.** For MerkleDB the largest possible image is bounded by
   `1 + 16*33 + 1 + 1 + 32 + 2 + 1024 = 1589` bytes. The buffer is
   1,592. For Ethereum a compact path has at most 33 bytes. An RLP
   leaf needs at most `3 + 34 + 3 + 2048 = 2088` bytes. A branch
   needs at most `3 + 16*33 + 1` and an extension at most
   `3 + 34 + 33`. The buffer is 2,091 with three bytes reserved
   for the list header. Account storage needs at most
   `2 + 9 + 33 + 33 + 33 = 110` bytes. Every writer checks its span.
3. **Blocks.** SHA-256 needs at most 26 blocks per MerkleDB node
   and 34 per separately hashed value, including padding. Keccak-256
   needs at most 16 permutations per nonempty Ethereum encoding.
   Count both branch and possible extension at every vertex, plus
   empty roots and the final hash if needed. A raw 8,192-byte input
   takes at most 129 SHA blocks or 61 Keccak permutations. Even
   adding these alternative workloads gives fewer than 8,192 blocks.
   For SHA, each of 64 rounds takes under 240 word operations including
   schedule, rotations and indexing. For Keccak, each of 24 rounds
   has 5 parities, 5 adjustments, 25 updates, 24 lane moves, 25
   saved lanes, 25 nonlinear updates and one round constant. Allow
   40 operations per parity and adjustment and 20 per other update,
   including loop work, below 2,400 per round. The remaining 7,936
   units per block cover initialization, rate input at up to 136
   bytes, padding and extraction. All rotations have nonzero fixed
   distances smaller than their word widths.
4. **Scans.** Sorting 32 paths by insertion needs at most 496 key
   comparisons and moves. There are at most 32 storage folds plus
   a top fold, each inspecting at most 32 rows and scopes. Account
   existence checks for slots and scoped pieces cost at most
   `2*16*16` comparisons. Merge advances at least one cursor each
   iteration, at most 48 iterations of up to ten comparisons. Reserve
   256 more for input ordering, interval, membership and query checks.
   There are at most 63 common-prefix scans. This totals less than
   4,096. A byte comparison reads at most 2,048 pairs for values,
   1,024 for keys or 4,096 for two interval ends sharing one packet.
   Budget 16 operations per pair, or 32 per shared nibble up to
   2,048. Path moves copy a fixed descriptor. The separate row
   allowance covers constant setup and exit costs.
5. **Other work.** Reserve 512 items for up to 48 decoded rows,
   16 exteriors, 48 merge iterations, 33 fold starts, 32 inserts,
   63 partition steps, 63 node encodings, at most 63 additional
   extension encodings and packet setup and completion. Each has
   262,144 units. A partition step groups at most 32 paths. A node
   visits at most 16 children and a leaf copies at most 2,048 value
   bytes. A fold start handles at most 32 descriptors. Even charging
   64 operations for each of 3,072 copied or visited bytes leaves
   65,536 for bounded field, header, cursor, index and control work.
   An eight-byte length is checked against its small limit after
   each byte. The largest intermediate is below `8193*256`. The
   path bit count fits two base-128 groups. The longest hash input
   is 65,536 bits.
6. **Replies.** Charge each emitted key and value to one occurrence
   in the input, using the value's own row for a put. Only publication
   from logical fields can expand an account, at most 34 bytes for
   each of 16 accounts. At most 32 edit tags are new. One output
   count and mode fit the input header. Even `8192 + 16*34 + 32`
   fits 9,216. Root, lookup and raw hash outputs are smaller. The
   implementation checks all fields and rejects any out-of-span edit
   or pair before starting the answer. Invalid inner packets leave
   the raw value buffer untouched.

### Native stack and host contract

On the checked arm64 TinyCC build the execution call graph is acyclic.
The largest row frame has `0xe0 + 0xf40 + 0x1000` bytes and at most
32 outgoing bytes. The fold uses `0xe0 + 0x420 + 0x1000`, the MPT
encoder `0xe0 + 0x860` and the MerkleDB encoder `0xe0 + 0x6a0`.
The two node encoders are alternatives. The Wasm dispatch loop has
`0xe0 + 0x60` bytes and calls the three small memory and arithmetic
helpers after page setup. It does not recursively invoke itself.
A path through packet, rows, conversion, fold, one encoder, hash,
round and rotation takes fewer than 16 application frames. Even
reserving 2 KiB each for 13 smaller frames plus the three largest
gives less than 48 KiB. The execution bodies and hash constants
fit 64 KiB on this build. For example, even the disassembly including
the selected scalar loops, validators and same-name helper symbols
has fewer than 11,000 four-byte instructions.

Use the [S6 embedding contract](TARGETS.md#certificate-and-caller-obligations).
The caller supplies disjoint, correctly typed live objects, immutable
metadata and input, and aligned writable scratch (eight-byte alignment
for the machine). Builder, validator and launcher each require at
least 524,288 bytes of machine space. They check its capacity before
decoding. The launcher also checks capacity and address distances
for byte buffers and result length. It requires the full output
reservation even for a two-byte response. It may use scratch on a
refusal but leaves the caller's answer and count alone. The platform
must provide a flat address space, the expected integer widths,
preallocated stack and backing memory and bounded, resolved memory
helpers. TinyCC emits calls to `memmove` for structure copies and
`memset` and `memcpy` for initialization and transfers. Charge the
bytes moved. Reserve their implementation within the remaining code,
frame and stack margins. Load-time comparisons also use `memcmp`.
No admitted path may require lazy binding, allocation, growth, I/O
or a fallible callback. Recheck the disassembly, constants, memory
helpers and available stack for a different build or refuse admission.

See [validation](VALIDATION.md) for the independent Wasm engine and
validator, refusal tests and open obligations. [S9](JS-TARGETS.md)
uses the same byte IR, selectors, layouts and resolved operations in
a JS ES module with separate host checks. [S10](EVM-TARGETS.md)
supports `sha256` and `keccak256` on Cancun. Other row selectors
still give `REFUSE_TARGET`.
