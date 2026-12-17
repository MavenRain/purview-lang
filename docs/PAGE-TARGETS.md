# Finite witnesses, pages and completed calls

The eleven [checked entries](../lib/d6/entries.lang) use
`pageRun : Fin 11 -> List (Fin 256) -> Option (List (Fin 256))`.
Each entry fixes one selector. The input and output below are the
inner bytes. The compiler uses [the common byte ABI](BYTE-TARGETS.md)
outside them. These packets exercise the [finite verifier](VERIFICATION.md)
and [command model](COMMANDS.md). A production proof codec, zstd
adapter and persistent store are separate obligations.

[S9 JS ES modules](JS-TARGETS.md) share these eleven selectors, IR,
byte layouts and dynamic machine checks. The JS launcher has its own
work and storage charges. This guide gives the Wasm contract first.

## Reading a packet

All numbers denoted by `N` are unsigned 64-bit big-endian. A flag,
selector, mode or status takes one byte. `?X` is 0 or 1 followed by X
when present. `[X]` is an N count and that many X values. `B` is a
length-prefixed byte string, `H` exactly 32 bytes. Concatenation is
left to right. Missing and present-empty fields differ.

| Symbol | Meaning |
|---|---|
| M | 0 for Ethereum, 1 for MerkleDB |
| T | Trusted `M ?H`, supplied separately from any witness |
| Q | `?B ?B ?N` for inclusive lower, inclusive upper and optional item cap |
| P, L | `[B B]` for physical or logical rows, respectively |
| E | `[B ?B]` for point edits, with absence denoting deletion |
| D | 0 for no boundary, or `1 B ?H` for a key and optional digest of its value |
| F | `[?H N prefix H]` for optional storage scope, nibble depth, packed prefix and child commitment |
| Trail | `[B]` in search order |
| C | 0 for no continuation, or `1 B ?B` for the next lower and original upper |

Tables and edit lists have at most 16 strictly increasing keys of up
to 1,024 bytes and values of up to 2,048 bytes. MerkleDB can store
empty bytes. Ethereum uses the 32-byte account and 64-byte slot keys
and nonempty payloads of [D4](ROOTS.md). A physical account carries
the four canonical RLP fields. A logical account omits the derived
storage root. Publication recomputes that field. A folded map requires
an account for each slot. Queries and bounds can be longer than a
write key, subject to the 8,192-byte packet limit.

F uses up to 16 entries in scope and prefix order. A scope must be an
Ethereum account hash. Prefixes take the ceiling of half the nibble
count in bytes, with any unused low nibble zero. Depth is positive
and at most 64 in Ethereum or 2,048 in MerkleDB. The whole subtree
must be outside the certified interval. In particular, an Ethereum
state child can cover both accounts and their storage. The fold checks
that each opaque piece fits an actual child edge.

A malformed packet normally yields `none`. A present reply starts
with one status byte. Only status 0 has a possible payload. Early
decisions such as a missing end or wrong mode can precede decoding
the rest. Structural acceptance does not imply authentication.

| Status | Meaning |
|---|---|
| 0 | Success |
| 1 | Empty ordinary point witness |
| 2 | Empty unbounded range |
| 3, 4 | Missing end, missing start |
| 5 | Wrong mode |
| 6 | Invalid claim, state or envelope |
| 7 | Commitment mismatch |
| 8 | Finite capacity exceeded, including reply space |
| 9 | Serialization failure |

The 9,216-byte reply limit includes the status. Generation can
return a witness too large to submit with the trusted root, request
and base in an 8,192-byte input. Check the whole next packet before
entry. For example, in [the size tests](../test/s8/pages.c) a bounded
empty result carries a 4,580-byte upper twice, as the certified upper
and as an absent terminal. With a present lower of length 0, 1 or 2,
the full reply would take 9,215, 9,216 or 9,217 bytes. The first two
fit. The last gives only status 8. Both modes follow this rule for
range and change generation.

## Selectors 0 through 9

The table omits the initial status byte from successful replies.
`Wpoint` is `M B ?B D P Trail Trail`. It includes the key, the optional
answer, the boundary for that key, the full published table and the
state and storage search paths. A MerkleDB path contains digests.
An Ethereum path contains RLP node images, including inline children
along the search. Each trail decoder admits at most 64 images.

`Wr` is `M ?B P D D P F`. Its fields after the mode are the certified
upper, range pairs, lower and upper boundaries, explicit target
exterior rows and opaque exterior children. `Wc` uses E in place of
the first P. The request supplies the lower in both cases. `R` in a
reply is `M ?B ?B` for mode and both certified bounds.

| Selector and entry | Input | Payload on success |
|---|---|---|
| 0 `provePoint` | `M B P` | `Wpoint` |
| 1 `checkPoint` | `T B Wpoint` | `M ?B` |
| 2 `ethGetProof` | `M H [H] P` | `H B B H H Trail [H ?B Trail]` |
| 3 `proveRange` | `M Q P` | `Wr` |
| 4 `checkRange` | `T Q P Wr` | `R P L C` |
| 5 `proveChanges` | `M Q ?P ?P` | `Wc` |
| 6 `changeStructure` | `T Q Wc` | `R` |
| 7 `checkChanges` | `T Q P Wc` | `R E L C` |
| 8 `collectItems` | `?N [N N]` | `N flag` for count and more |
| 9 `checkEnvelope` | `flag N N N` | Empty |

Point generation and verification reject an empty table. Verification
recreates the canonical witness and checks the root. A missing answer
in a nonempty map can succeed. Ethereum export is separate. It takes
an address hash and up to 16 slot hashes, retaining order and repeats.
It returns the address, minimal nonce and balance bytes, code hash,
storage hash, account trail and each requested slot, answer and trail.
An absent account gets empty scalars, Keccak of empty bytes for code,
Keccak of the RLP empty string for storage and absent slot answers.
MerkleDB gets status 5.

The range and change generators require ordered bounds and a positive
effective limit. An empty unbounded range gets status 2. A bounded
empty result can succeed. Change generation resolves the end first,
then the start, and compares published rows in order. The first item
past the cap narrows the upper to the preceding item's key, even if
that item was a deletion. Generation uses explicit exterior rows.
The verifier also accepts disjoint opaque children.

For 4 and 7 the P following Q is the pinned local base. Both verify
the frozen packet. The proposal uses the local exterior. A temporary
fork uses the target exterior including storage for the root and both
boundary checks. Without boundaries this checks the whole candidate.
A range also checks the exact published pairs. A change compares
logical contents after erasing derived fields. A supplied boundary
value digest still has to match. A missing edit keeps the local cell.
An explicit deletion clears it. There is no prefix-deletion tag in E
and no requirement to supply a starting revision. Operation 6 stops
after structure checks and has no agreement conclusion.

Only the certified interval is installed. When the upper is shortened,
C starts the next query at the last key with a zero byte appended
and keeps the original requested upper. The cursor has no bearing on
the authenticated interval. For example a page of `a` through `c`
ending at `ab` covers `ab` inclusively. Its next query starts at the
three bytes `61 62 00`.

The collector accepts at most 512 runs of (positive repetition count,
item byte size) subject to packet length. It takes at most the smaller
of the caller's cap and 65,536 items. It keeps a large first item
when the cap permits it, then stops before crossing 5 MiB or taking
another item after an oversized first item. It returns whether items
remain. The separate envelope input is serialization success, header
length, zstd frame count and decoded length. Success requires 32 bytes,
one frame and at most 6 MiB decoded. These are supplied observations.
They do not implement serialization or decompression.

### A prefix you can run

Take a MerkleDB target with `ab = x` and `b = y`. Ask for `a` through
`c` with a limit of one. The receiver has `a = x`, `b = z` and `c = w`.
The three commands below use inner bytes. The last command includes
the mode and digest from the first command and the witness from the
second, omitting its success byte.

```text
build/langc eval lib/d4/entries.lang rootRows 0x01000000000000000200000000000000026162000000000000000178000000000000000162000000000000000179
build/langc eval lib/d6/entries.lang proveRange 0x010100000000000000016101000000000000000163010000000000000001000000000000000200000000000000026162000000000000000178000000000000000162000000000000000179
build/langc eval lib/d6/entries.lang checkRange 0x0101a5bf6f72dc9b5e21007a32499c9ef1006867e8b2f396c972a41c5fe4a108296a0100000000000000016101000000000000000163010000000000000001000000000000000300000000000000016100000000000000017800000000000000016200000000000000017a00000000000000016300000000000000017701010000000000000002616200000000000000010000000000000002616200000000000000017801000000000000000161000100000000000000026162012d711642b726b04401627ca9fbac32f5c8530fb1903cc4db02258717921a488100000000000000010000000000000001620000000000000001790000000000000000
```

For this example we know the complete target. In real verification
the trusted root must come from an independent source. It starts
with `a5 bf 6f 72`. Replacing the first byte with `b5` yields
`ok some 0x07` (commitment mismatch).

| Successful check field | Decoded result |
|---|---|
| R | MerkleDB, `a` through `ab` inclusive |
| P | `ab = x` |
| L | `ab = x`, `b = z`, `c = w` |
| C | Lower `61 62 00`, upper `63` in hex |

The absent `a` clears a local row. The target row `b = y` helps
reconstruct the trusted root and never overwrites local `b = z`.
For `eval-hex`, `run-ir` or `run-wasm` put the eight-byte input length
`00000000000000fd` just after the last command's `0x`. The common
framed result starts with success and some (`00 01`), then length
135 and those 135 bytes including the inner success status.

## Selector 10, completedCalls

A trace starts with `M instance retention archive capacity L N`.
The four fields after M are bytes. Instance and pending-write capacity
are positive. Retention is 1 through 64 and archive is a flag. N is
the number of commands, at most 64. The initial revision has identity
1. Later identities use the position 2 through 65 in their namespace.
A live handle or ticket names an earlier step of the current
instance. Slot 0 holds the empty state for lookup.
Snapshot entries index a common pool of at most 128 inserted atoms.

Each command starts with three bytes `op x y`. Emit zero for unused
operands. The trace interpreter ignores them. A child request adds
`[B tag payload]` with a byte tag.
For y = 0 this is a sorted patch. For y = 1 it is an ordered batch.
Tag 0 deletes one key, tag 1 writes a B logical value and tag 2
deletes a prefix in a batch only. Each has at most 16 operations.
Intermediate tables must also fit. An empty child request preserves
the sealed map. With a missing handle or a consumed right, the
request still has to parse and its inserts still use the input pool.
No edits apply in this case. In particular, a slot is never checked
against an unrelated head. A lookup adds a single H after the command
bytes.

| Op | Meaning of x and y |
|---|---|
| 0 propose | x = 0 for head or the parent proposal, y selects patch or batch |
| 1 reconstruct | x is the read handle consumed on success, y as for propose |
| 2 hold | x is a live proposal, return a pinned view |
| 3 drop | x is a proposal right or read handle |
| 4, 5 decide | x is the instance and y the proposal, ordinary or allowing rebase |
| 6 clean | x is the successful decision step, even on reuse |
| 7 read root | Current head |
| 8, 9, 10 lookup | Committed, general or dynamic committed lookup of the following H |
| 11 scan | x = 0 for head or the read handle, y is the number of available rows before error |
| 12 write | Complete the latest visible write and optionally archive it |
| 13 fail | Mark the worker failed |
| 14 close | Persist the latest head and join on success |
| 15 reopen | x is mode and y a fresh nonzero instance |
| 16 capture | Save the root of top-level proposal x before ordinary commit |
| 17 update result | x is the ordinary decision, consume the saved receipt |
| 18 failed check | Same operands as propose, leave a registered proposal without its right |

The successful trace payload is an N count then one report per step.
Each completed report contains seven bytes for outcome, result id,
head, visible sequence, written sequence, worker and instance. The
worker codes are 0 running, 1 failed and 2 closed. An id of 0 can
denote no named result. A successful lookup pins a read handle at the
lookup step even when the report gives the source id. Successful
root reads, captures and update receipts append `?H`. Successful or
partial scans append P. A failed scan can thus expose a prefix.
A blocked marker has only its tag and is legal only at the end.
It describes the attempted next step, which has no successor.

| Tags in increasing order | Outcomes |
|---|---|
| 0 to 4 | Done, missing, no right, stale, parent pending |
| 5 to 9 | Reused, installed, indexed, synthesized default, archived |
| 10 to 14 | Registered, dynamic miss, foreign, worker fault, stopped |
| 15 to 18 | Partial read, wrong reopen mode, bad proof, blocked |

This is a trace of the decision and cleanup phases, including more
observations than a unit-returning commit. A stale rebasing success
uses a fresh candidate. Its ticket has no original children to
reparent. Consuming a right leaves a possible lookup entry until
cleanup. Reopening changes the instance, resets the recent index to
the restored head and makes old rights, registry entries, held reads
and cleanup tickets unavailable. The archive can still refer to
completed writes. An old handle number in a fixed-size request
denotes a missing resource. A decision with a different instance
reports a foreign instance first. For a child request a nonzero
source outside the current instance's earlier steps is malformed.
After close, only reopen can resume service. A child or lookup request
(ops 0, 1, 8, 9, 10 and 18, which carry bytes beyond `op x y`) while
closed is outside this trace format and yields `none`.

## Checking and artifact identity

The parser, checker, evaluator and equality engine treat `pageRun`
as a distinct saturated operation. The selector has type `Fin 11`.
A neutral call stays neutral. The evaluation charge for a concrete
call is `65536 + 64*n` in checker fuel for n input bytes, at most
589,824, in addition to checking and reducing the surrounding term.
This is a checker limit. The invocation certificate below charges
the executable work separately.

The record table appends tag 96 after the row operation's tag 95.
The page signature includes the selector order, version and bounds.
The active transparent profile is `s8-v6`. Its rules digest is
`2db125f81d1cdc3313ff135c7b89780c31598c732e1c640de565a7080a518a00`.
For `def price := 19` the definition digest is
`0230516917717d9efd7d80be8b2766a4eb98cf5c229acfa80db09717796f27b7`.
A changed profile changes primitive, type, definition and evidence
identities, including for old source terms. Historical records remain
test fixtures. Recheck source in a fresh store. The loader refuses
incompatible stores and the artifact reader requires the current
checked entry identity.

The byte reader requires the same exact entry form as
[S7](BYTE-TARGETS.md), with a static selector. It accepts no dynamic
choice of operation. The page IR has the following canonical bytes.

```text
pvir 03                    four ASCII bytes and version byte
rules definition type      three 32-byte digests
length name                one byte and that many name bytes
02                         page layout
8192 9216                  two N bounds on inner bytes
steps frames stack bytes   four N charges
01 60 op                   one instruction, hex 60, one selector byte
```

The length is `154 + name length` with at most 63 name bytes. The
row IR keeps version 2, layout 1 and opcode 95. The same checked
identity is required by all decoders.

`build/pages.wasm` is the separately pinned 26,729-byte library,
SHA-256 `f3bc66ab8c8bf950f01abdf17e482d67f65c4a72396294a9789994952789cb1f`.
Its wrapper starts at offset 203. Emission checks the stub and
replaces the selector literal at offset 208. The custom section adds
one id byte, two length bytes, a one-byte name length, the 13 bytes
of `purview.pages`, one version byte, four N charges and the exact
IR. Total length is `26729 + 50 + 154 + name length`, at most 26,996.
The launcher re-emits, compares all bytes and checks the selected
library, including its exact sections, code and data. The row
library has its own pin, selector position and smaller profile.

The page decoder requires 26,729 bytes, 84 functions, exactly 12,700
instructions in all and at most 8,192 per body. Direct-call closure must fit 32
frames and have no cycle. There are at most 64 active labels,
128 locals and 64 operand slots per frame. A loop can also return
one i32 in this profile. Branches back to its start have no loop
arguments. A reachable end has the declared height and result type.
The decoder resolves branches and checks the function stack effects
before execution. Independent validation and execution use WABT and
Wasmtime in the tests. Neither is part of the checked launcher.

## R1 charges

The [host requirements](TARGETS.md#certificate-and-caller-obligations)
and [S7 units](BYTE-TARGETS.md#r1-charges-for-one-invocation) apply.
Reserve the loader, source checking, file operations, definition
hashing and validation separately. Every entry has the same
worst-case invocation costs. The cost builder uses checked
multiplication and addition. Missing or insufficient allowances,
short or overlapping buffers, invalid input framing, stale artifacts
and failed preflight are refusals before entry.

| Charge | Evaluator and IR | Checked Wasm |
|---|---:|---:|
| Steps | 135291505704 | 135560124505 |
| Frames | 32 | 64 |
| Stack words | 16384 | 22624 |
| Bytes | 295954 | 851334 |

Let I = 8,200 for the outer length and input and O = 9,226 for success,
option, length and output. One unit U covers S7 block, scan and other
work, including path handling and node encodings.

```text
U            = 8192*65536 + 4096*65536 + 512*262144
native steps = 1 + (I + 3*O + 1) + 144*U
native bytes = 131072 + 131072 + 16384 + I + O
Wasm steps   = native steps + 2*134217728
             + 2*(65536 + 4096 + I + O + 1) + O + 1
Wasm bytes   = native bytes + 524288 + 26996 + 4096
Wasm frames  = 32 + 32
Wasm stack   = 16384 + 32*(128 + 64 + 3)
```

The native terms include dispatch, framed input, scratch reply, IR
reply, final copy and completion. The private 9,216-byte writer
collapses a failed operation to its status and returns `none` on bad
syntax. Inner answers can exceed capacity, for example when a scan
repeats large values. Every write checks its span. Capacity failure
is explicit. The evaluator uses the IR allowance even when skipping
one copy. The byte charge reserves host stack, code and constants,
16 KiB of IR work space and both outer buffers.

### Hand count for the native loops

Use the [S7 block and scan counts](BYTE-TARGETS.md#hand-bounds-for-the-native-instruction).
The counts below apply also to refused inner packets up to the first
failure. A scan unit allows 65,536 word or byte operations. A work
item allows 262,144. One U has 8,192 block units, 4,096 scans and
512 work items. Larger units here mean additional reservations of
those same counts.

- A publication and top fold take one U. Even with 16 opaque
  children and 16 material rows there are at most 32 paths in the
  folds combined. There are at most 63 vertices plus the empty roots.
  Each scoped child belongs to one account. Account existence and
  scope checks, 16 storage folds visiting at most 32 descriptors each
  and a top fold fit the scan allowance. The hash and RLP image
  bounds are unchanged.
- Each command can seal one resulting state or reconstruct published
  rows for one scan. The other U per command covers parsing and
  table work. A rebase processes at most 16 old and 16 proposed rows.
  Each can search 16, delete among 16 and shift at most 16 entries.
  Allow 32 value comparisons and 16 further comparisons per row.
  A batch can instead run 16 delete-and-insert steps of that size.
  Lookup inspects at most three groups of 65 identities. Cleanup
  has four sweeps of at most 65 slots. These fit 4,096 scans.
  Slot arithmetic, flags and index moves use bounded word operations.
  Charge the 32 row steps, initialization of the world, the four
  sweeps, the lookup loops, 16 reported rows and the fixed report
  to fewer than 128 work items. The largest table has 16 rows.
  Clearing even 16 KiB at 8 operations per byte fits one item.
  Reserve two more U for the empty and initial snapshots. Thus a
  trace needs at most 130 U.
- On other selectors there are at most two supplied endpoint maps,
  one candidate and a fork. Even allowing one U each for four full
  publications and four more for pair checks, boundary hashing,
  merging, interval tests, copying and continuation gives eight U.
  A merge makes at most 32 advances. Each list has at most 16
  entries and a nested endpoint or account scan examines at most 16.
  A packed exterior expands into at most 1,024 bytes for a separation
  test. Comparisons of arbitrary query bytes, a frozen witness or
  a whole packet can take two scan units each, up to 8,192 byte
  pairs. Charge the 16 expansions, 128 merge steps, 64 rows,
  128 trail fields, boundary encodings and packet copies to the
  additional work items.
- A trail has at most 16 paths and 31 vertices. Re-encoding the
  visited nodes can emit an extension and branch separately.
  Budget two U per trail for construction and extraction. Even the
  account and 16 requested slots cost at most 34 U, independent of
  repeated slot requests. The writer stops at capacity.
- A collector run reads two eight-byte quantities and uses at most
  23 division iterations. It never expands repetitions. At most
  512 runs fit the count bound. Charge one work item per run and
  another for the envelope and fixed setup. Accumulation saturates
  above 6 MiB. A quantity step multiplies at most 24,576 by 256
  before adding at most 255. Doubling a remainder below 6,291,457
  and adding a bit fits 32 bits. A positive size times the admitted
  count is at most the remaining budget or one oversized item.
  Zero sizes consume the item limit. Output counts include the bit
  for 65,536.

These alternatives fit 144 U. The estimates are by inspection of the
bounded C loops. They are separate from the Wasm machine's exact
dynamic counters.

### Stack and storage

On the measured AArch64 TinyCC build the large fixed local sizes in
the native call graph, counting even mutually exclusive paths, were

```text
1696 2144 5152 2304 2688 8000 2480 2544
7136 1104 2480 10336 9264 3248 2336 8672
```

These total 71,584. The path from launch through a completed command,
child construction, publication, fold, MPT encoding and permutation
has fewer than 20 frames. So do the verifier, trail and collector
paths. There is no recursion. Allow 32 frames, each with another
1,024 bytes of small locals, 224 bytes of prologue and 128 bytes of
outgoing arguments. That gives 115,616 of 131,072 stack bytes.
Validation returns before evaluation. Its file copy uses a measured
27,056-byte local area. Building and validation each use one such
area and never call one another. Counting it, the 4,144 and 4,160
byte encoding areas, the 1,120-byte decoder area and the same 32
frame allowance gives 80,512 bytes for this phase. Those file and
encoding areas are gone before the native fold or either Wasm pass.
The measured primitive and dispatch text intervals cover 69,156 and
30,900 bytes including some loading code. The remaining 31,016
bytes of the code allowance cover constants, byte helpers, budget
reservation and the bounded library operations. This is a build
check with the stated host assumptions. Repeat it for another linker.

Wasm uses one fixed page. Offsets and sizes in bytes follow.

| Object | Offset | Reserved |
|---|---:|---:|
| Linear stack | 0 | 40960 |
| Static image | 40960 | 4096 |
| Input | 45056 | 8200 |
| Output | 53264 | 9226 |

Only 956 static bytes are used. The LLVM stack usage reports sum to
47,312 bytes. The direct call graph is acyclic. A call enters at
most one of `witness` (11,648) and `pv_completed` (8,768).
The two traversals `pv_fold` (4,640) and `pv_trail` (4,560) never
call one another. The mode picks either `mpt_node` (2,112) or
`merkle_node` (1,648). Subtract the smaller size in each disjoint
pair. At most 32,336 bytes can be live together. The launcher
rejects stack pointers below 4,096 or off a 16-byte boundary, so
36,864 bytes are available. Check again if changing the compiler,
flags or inlining. The fixed page is part of the machine allocation.

The checked machine takes 334,096 bytes in the measured native layout.
It uses 84 function entries of 28 bytes, 12,700 decoded operations of
16 bytes, 12 bytes of counters, 4,096 static bytes, 4 bytes of
alignment, 32 frames of 1,552 bytes, a four-byte global, the page,
9,226 reference bytes and two final bytes of alignment. This fits
the 524,288 byte reserve. The file allowance counts the 26,996
payload bytes separately from 4,096 bytes of metadata. The measured
file object is 27,008 bytes and the IR descriptor is 200 bytes.
The older byte instructions share the larger machine arrays within
their existing reserve.

There are two Wasm passes. Reset the page, global and frames, copy
the static data and input, and count each dispatch and the charged
local and byte accesses against the per-pass limit of 134,217,728.
Compare the framed reply with the native preflight. The second
pass has the same immutable inputs and decoded operations, so the
first proves that the second can finish within the budget under the
host assumptions. The launcher copies the result on success. A
valid source answer can still exceed the checked machine's dynamic
limit. One regression uses a full 8,192-byte input and 64 partial
reads with an 8,521-byte result. Source, IR and independent Wasm
agree. The checked launcher returns `REFUSE_BOUND` before entry,
leaving the output and count untouched.

[S10](EVM-TARGETS.md) checks separate Cancun implementations of
`collectItems` and `checkEnvelope`. The other nine operations,
including `completedCalls`, give `REFUSE_TARGET` on the EVM.

The caller supplies live, aligned, disjoint buffers, keeps inputs
and code fixed, reserves physical stack and storage, resolves the
bounded memory routines in advance and prevents asynchronous
interference. No allocation, lazy binding or fallible callback is
allowed during entry. Recheck the bounds or refuse on another
build. This separates the R1 claim from compiler correctness, host
faults and resource exhaustion during loading.
