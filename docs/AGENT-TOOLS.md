# Working with Purview source and pages

Run `make build` in the checkout with the [pinned tools](../PIN). Use
`build/langc` here. Other projects also ship a command called langc.
Try the [four lessons](../SKILL.md) with `make check-agent`. These tools
work on a supplied file, source string or finite packet. They neither
load nor update a program database. For stored definitions, use the
[database commands](../AGENTS.md#program-database).

## Check and repair

Save these lines in a fresh file called example.lang.

```text
def n := 1
def keep : Path Nat n 1 := refl
def answer : Nat := flagNo
```

`build/langc check --json example.lang` exits 1. The first diagnostic
is TYPE_MISMATCH in answer at line 3, byte column 21. Two declarations
typed and one path passed. Replace flagNo with n, then check again.
Exit 0 prints the following single line on stdout.

```json
{"schema":"purview-check-v1","ok":true,"counts":{"parsed":3,"typed":3,"laws_discharged":1},"diagnostics":[]}
```

On refusal, diagnostics contains one object with code, file, def, line,
col, message and hint. Use code to branch. Treat the hint as a proposed
next step. The message includes context and can be truncated to 511
bytes. The file and the known source name are separate fields. A dash
means no known definition. Line and column start at one, with zero
for an unavailable position. LF advances the line. A tab takes one byte.
The encoder quotes controls, quotes and backslashes, copies valid UTF-8
and escapes malformed path or message bytes individually as U+00xx.
Keep the original file name for opening a file again.

- The checker lexes the whole source first. A lexical error has zero
  progress. A parser error retains complete preceding declarations.
  Checking begins after a complete parse. A type error counts only
  definitions that finished checking before it. The prelude is excluded.
- The law count uses the [database predicate](../src/db/candidate.c).
  It follows checked function binders and weak head reduction to Path,
  PathP, AddFits or MulFits. One path over a pair counts once. Two
  proofs stored inside a pair do not make the pair a law. A definition
  of a type whose inhabitants are proofs also does not count. A checked
  alias of a proof counts. The separate counting pass can refuse on
  resource limits. It preserves any earlier diagnostic.
- A source refusal exits 1. Unreadable or over-1-MiB files and bad
  argument counts for `check --json` exit 2. With the flag in that
  position the diagnostic goes into the JSON line and stderr stays
  empty. A broken output stream can prevent delivery. The plain
  `check FILE` prints ok on success and a human diagnostic on failure.

## Format without changing the original

Use `build/langc fmt FILE` and review stdout. Save it to a separate
file. **Redirecting stdout to the input can truncate it before the
compiler starts.** Use `build/langc fmt --check FILE` for a silent
success or exit 1 with FMT_DIFF on stderr. A refused program fails
before either output or comparison. File and usage errors exit 2.

One checked declaration per line, single spaces, decimal literals,
one binder at a time and precedence for application, @, meet and join
give a stable spelling. The printer keeps names, order, explicit types
and the distinction between a declared and an inferred type. It drops
input comments. For example, the first line above becomes
`def n := 1 -- inferred Nat`. The inferred type is a display comment.
Its local names use dollar signs and one-based binder positions.
Copying the display into an annotation can change checking evidence.

The printer reparses the bytes, compares declaration and term trees
apart from locations, checks them again, and requires the next print
to be identical. A shared type can expand when printed. A source or
output above 1 MiB fails. A print limit, scope failure or failed
round trip gives FMT_LIMIT, FMT_SCOPE or FMT_ROUNDTRIP respectively.
Nothing is emitted before these checks. A write failure can leave an
incomplete destination. Check the exit before using it. The two-store
test checks every definition row in its example. File and location
metadata can change [snapshot roots](TRANSACTIONS.md).

## Local MCP session

Run `build/langc mcp`. Send one UTF-8 JSON-RPC 2.0 object per line,
including the final LF. Stdio is the only transport. These are the
first four input frames for a client.

```jsonl
{"jsonrpc":"2.0","id":0,"method":"initialize","params":{"protocolVersion":"2025-06-18","capabilities":{},"clientInfo":{"name":"local","version":"1"}}}
{"jsonrpc":"2.0","method":"notifications/initialized"}
{"jsonrpc":"2.0","id":1,"method":"tools/list"}
{"jsonrpc":"2.0","id":2,"method":"tools/call","params":{"name":"inspect","arguments":{"source":"def a := 2\ndef b := a\ndef d := b","name":"b"}}}
```

Wait for the initialize result. The server offers version 2025-06-18
and tools. End the session if the version is unsuitable. Send the
notification only after a successful negotiation. It gets no reply.
The last call returns Nat, the direct reference a and the direct caller
d. A ping is allowed before readiness. No pagination, subscriptions,
HTTP, file access by a tool, external calls or account operations are
provided. The server accepts one initialization per process.

| Tool | Required arguments | Result |
|---|---|---|
| check | source | The JSON check record with file `<source>` on a diagnostic. |
| inspect | source, name | Display type, direct references and callers from checked, non-speculative reference events in declaration order. Name is 1 to 63 bytes. |
| page | Fields below | Certified coverage, supplied checked rows, new logical receiver and continuation. |

Reject unknown tool arguments. A completed call carries a JSON object
in structuredContent and the same JSON in content[0].text. Check
isError before using the result. A refusal has a code or a failed
check record. An unknown definition gives UNKNOWN_NAME. Overlong input
or displayed type can give BYTES or OUTPUT. Resource errors may
instead give a JSON-RPC error. The tool does not run a refused source.

## Check a page

The [client](../test/agent/mcp.c) gives the exact request VALID and
expected output for [the prefix example](PAGE-TARGETS.md#a-prefix-you-can-run).
Run `make build build/agent-mcp` then `build/agent-mcp build/langc`.
This also runs the [account and size checks](../test/agent/pages.h).

Supply these ten fields in arguments. Each byte string starts with
0x and has pairs of lowercase hexadecimal digits. Distinguish null
from a present empty string written as `"0x"`.

| Field | Contract |
|---|---|
| profile, format | `s8-v6`, `finite`. No raw proofs. |
| mode, root | Independently trusted `MerkleDB` or `Ethereum`, and a 32-byte digest. Only MerkleDB accepts a null root for the empty map. |
| claim | `range` or `change`. |
| lower, upper | Inclusive query bounds, each bytes or null for no bound. Lower cannot exceed upper. |
| limit | A decimal integer from 1 through 16, with no exponent or fraction. |
| receiver | Physical table P including its count. Pin this local base for the check. |
| witness | Wr for range or Wc for change. Include its mode. Omit the generation status and outer ABI. |

Use the exact [S8 packet layouts](PAGE-TARGETS.md#reading-a-packet).
The adapter constructs T and Q itself, checks the receiver separately,
then sends T Q P Wr to selector 4 or T Q P Wc to selector 7. Both
verify a frozen packet, including the target exterior, boundaries
and root. The change structure check alone grants no coverage.

On success lower and upper are the **certified** interval. The rows
are published pairs for range or supplied point edits for change.
A null edit value means deletion. A missing range key is absent.
A missing change keeps the local cell. The returned receiver has
logical values and retains its own exterior. On Ethereum an account
in the receiver omits the derived storage root. A change can carry a
different supplied root because verification recomputes it. A range
must match the exact published bytes. Republish a logical account
before supplying it as a physical row.

In the example, request a through c, but install only a through ab.
The returned b and c keep the receiver's old values. A continuation
is null or has the last key followed by byte 00 as lower and the
requested upper as upper. A cursor may exceed the write key limit.
It grants no additional coverage. A new base or a rebase needs a
fresh check or the [stability argument](COMMANDS.md).

PROFILE, UNSUPPORTED_PROOF, FIELDS, MODE, CLAIM, ROOT, BOUNDS, LIMIT,
ROWS, RECEIVER and BYTES are input refusals. MALFORMED covers a
packet that cannot be decoded. INVALID, EMPTY_RANGE, ROOT_MISMATCH
and CAPACITY report verifier refusals. RESULT indicates an unexpected
reply layout. Checks stop on the first applicable error, so a mode
mismatch can precede a malformed body. No refusal supplies a receiver.

The caller must trust the root and mode independently, the frozen
request and receiver, the finite codec, reconstruction and execution
of the C verifier. Assume canonical inputs, completeness of the target
with the provided exterior, and binding for the preimages compared.
The [model](VERIFICATION.md#assumptions-and-scope) proves conditional
consequences. There is no verified correspondence to a production
decoder, authenticated store or network. This is a local fixture.

## Limits per process and call

- At most 64 frames, including notifications and malformed lines.
  Use a new session after the last one. A line has at most 32,768
  bytes before LF, 256 JSON values including the root and depth
  at most 12 below the root. Duplicate decoded keys, NUL, malformed
  UTF-8 and unpaired surrogates fail. An ID is a string of at most
  128 decoded bytes or an integer spelling of at most 16 bytes.
  If present, params and its _meta must be objects.
- Parse error -32700, invalid envelope -32600, unknown method -32601,
  invalid parameters -32602, internal failure -32603, limit -32001
  and pending initialization -32002 are transport errors. A line over
  the cap or missing its LF ends the session with exit 1. An I/O or
  response buffer failure can end it with 2. Normal EOF exits 0.
- Source calls take at most 8,192 decoded source bytes. Each checker
  has a 256 MiB arena, depth limit 384 and 4,000,000 fuel units.
  Counting can use one additional arena and fuel allowance. Inspect
  limits the displayed type to 8,192 bytes. These are tool limits,
  separate from checked entry reservations.
- Each assembled page packet fits 8,192 bytes. Each table has at most
  16 sorted unique rows, keys up to 1,024 bytes and values up to 2,048
  bytes. At most 16 opaque exterior entries are allowed. Input and
  merged tables must fit. Check the [Ethereum rules](ROOTS.md).
  There is one full verifier invocation. Its inner reply, including
  status, fits 9,216 bytes or fails. The [S8 work bounds](PAGE-TARGETS.md#r1-charges)
  allow 135291505704 native steps for the underlying page operation.
- The adapter separately scans a bounded line and tree. Duplicate
  checks compare at most 256 squared keys, each within the line
  bound. It decodes one packet, checks at most 16 receiver accounts
  and prints up to two 16-row tables. A tool body can occupy at most
  24,576 bytes before wrapping, a response at most 65,536 bytes
  including LF. The server checks the sizes before delivery. These
  limits apply to delivery. Allow separately for host buffers,
  allocation, stdio and scheduling. No wall-time or operating-system
  guarantee follows from the kernel or page counts.
