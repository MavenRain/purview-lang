# A fixed arithmetic comparison

Compute the sum of the squares of the integers 1 through 10 inclusive.
The answer is 385. The input is fixed in all three files. The [C
client](../test/agent/examples.c) runs each twice with empty stdin and
requires exit 0, empty stderr and exactly three decimal digits and LF.
It removes the evaluator's required `ok ` prefix only for Purview.
It separately checks that every normalized answer is `385\n`.

| Program, counted in full | Bytes | Source tokens | Failed check | Repair | Total |
|---|---:|---:|---:|---:|---:|
| [Purview](../examples/skill/squares.lang) | 509 | 188 | 16 | 10 | 214 |
| [Python](../test/agent/g1.py) | 416 | 118 | 16 | 10 | 144 |
| [Rust](../test/agent/g1.rs) | 491 | 158 | 16 | 10 | 184 |

Purview spells out the checked arithmetic and includes a path for
the answer. The supplied Python and Rust sources are unchanged copies
of errand-lang's test/tokens/g1.py and g1.rs. They define a function
and write to stdout. Rust uses checked multiplication and addition.
The functions are called with 10. This fixed example says little
about programs with other inputs or the relative cost of proving
a property in each language.

## What failed and what changed

All six program runs succeeded. The common oracle deliberately starts
with an incorrect expectation. It returns mismatch, then success after
the expected value is corrected. These four strings are counted
separately, with each `\n` denoting one LF byte.

| Attempt | Expected text | Tokens | Oracle receipt | Tokens |
|---|---|---:|---|---:|
| 1 | `384\n` | 4 | `expected 384, observed 385\n` | 12 |
| 2 | `385\n` | 4 | `ok 385\n` | 6 |

The total counts the source once and adds those four inputs to the
tokenizer. The repair changes only the oracle input. The measured
cost excludes the raw execution output, commands, compiler, client,
tool logs, prompting and any source edit. There was no model run,
network connection or payment.

## Reproduce locally

Use the project compiler built with [PIN](../PIN), TinyCC 0.9.28rc
2026-09-04 mob@0fb54300 on AArch64 Darwin. The tested compiler profile
is s8-v6. The run used Python 3.15.2, rustc 1.96.0-nightly
(cf7da0b72 2026-03-30) with edition 2021, and llama-tokenize 1.1.0
build 12774, commit 171527522.

Choose an unused path RUST_EXE outside the checkout. Substitute absolute
paths for TOKENIZER, GGUF, PYTHON and RUST_EXE below. Use local files
with the digests in this table. The comparison needs no model server.
The regular test gate uses only the compiler, the lessons and the
oracle self-tests. Run the vocabulary comparison separately.

```text
make build build/agent-examples
rustc --edition=2021 test/agent/g1.rs -o RUST_EXE
build/agent-examples build/langc TOKENIZER GGUF PYTHON test/agent/g1.py test/agent/g1.rs RUST_EXE
```

| File | SHA-256 |
|---|---|
| squares.lang | c566f1f47ae22640b1bdcdc92de7898365bbcebfcf5f1d976b2a7386e4d1e375 |
| g1.py | 634f24208bc4bdc9e84b1732a03019f7ae29ce4f86574dcbf2e62544116f44e9 |
| g1.rs | 6c236d78660ac693c60ee068cb9fe9222774c53fff76c1e3b6a606a45cfa3e28 |
| llama-tokenize | 887523e42cb4e6510f9aa500d1d021eba63f8f7381fe9bcf8994d615abd88a4d |
| Local GGUF | 40477e985cc29efc484a7cd805519cf108a9d6801515e9ccc5036df662b97355 |

The driver reads raw source bytes, runs Python with `-P` and requests
`--offline -m GGUF --ids --no-bos --no-escape --no-parse-special --show-count --stdin`
for every tokenization. It checks the ID list length against the
reported count. Empty input must give zero. The tool warned about
the control type of token 128247 and context length 512 versus 0.
Special parsing was off. The counts refer to these exact files and
options. Changing the vocabulary can change them.
