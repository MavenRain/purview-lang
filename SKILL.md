---
name: purview-lang
description: Check Purview definitions and laws, run bounded entries and inspect certified page coverage offline with the local TinyCC compiler.
---

# Use purview-lang

Use this checkout to reason about authenticated views, patches, finite
witnesses and total scalar operations. Use Errand for file and process
automation. A checked theorem need not have an executable lowering.
A finite witness does not decode or authenticate a production proof.

Work at the checkout root. Run `make build` using [PIN](PIN). Invoke
`build/langc` explicitly. A command on PATH may belong to another language.
Write the law first. Read the first diagnostic and the progress counts,
repair the indicated definition and repeat the same check. Review
`build/langc fmt FILE` on stdout before saving. It discards source comments.
Never redirect it to its input. Use `make check-agent` for all four lessons.

## 1. Check a fixed calculation

`build/langc check --json examples/skill/squares.lang` reports seven
parsed and typed declarations and one discharged path. Each multiplication
and addition carries its bound. Run `build/langc eval examples/skill/squares.lang total`
for `ok 385`, the sum of the first ten positive squares.

## 2. Handle overflow as data

Run `build/langc fmt --check examples/skill/checked.lang` for a silent
success. The law pairs a successful sum and an absent result. Run
`build/langc eval examples/skill/checked.lang plus 18446744073709551615 1`
for `ok none`. An input outside the word range fails before entry.

## 3. Inspect a dependent path

Run `build/langc evidence test/kernel/action.lang actionComputes`.
Look for `ref actionPath` and `ref along`. The proof checks that
changing from a history to its patch preserves the action. These are
in-memory conversion observations. Use a separate fresh database for
persisted queries as described in [AGENTS.md](AGENTS.md).

## 4. Check a supplied page

After `make build/agent-mcp`, run `build/agent-mcp build/langc`. The local
client sends the [bounded range](docs/PAGE-TARGETS.md#a-prefix-you-can-run)
to `build/langc mcp`. Confirm coverage through `ab` inclusive, a cursor at
`ab` followed by byte zero and unchanged receiver values at `b` and `c`.
Use the independently trusted mode and root. Refuse raw proofs.
See [the tool guide](docs/AGENT-TOOLS.md) for the packet and limits.

Wasm comes first, JS ES modules second and offline EVM bytecode third.
No production admission or concrete post-quantum privacy claim follows.
