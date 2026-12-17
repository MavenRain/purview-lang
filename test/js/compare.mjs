// The Wasm drivers produce an exact binary log only after each comparison.
// A frame starts with one of the two ASCII lines in vectors.h. A case may
// refer to any earlier module, including after calls to other modules.
import assert from 'node:assert/strict';
import {spawnSync} from 'node:child_process';
import {mkdtempSync, readFileSync, rmSync} from 'node:fs';
import {tmpdir} from 'node:os';
import {join} from 'node:path';
import {pathToFileURL} from 'node:url';
import {arithmetic, boundary, budget} from './boundary.mjs';

const [langc, profile, driver, replay] = process.argv.slice(2);
const totals = {
  scalar: [31, 136057, 486, 93],
  fixtures: [3, 1571, 235, 13],
  words: [7, 42756, 6097, 14],
  rows: [17, 42344, 219, 85],
  pages: [11, 15064, 595, 56],
  prefixes: [2, 16386, 0, 10]
};
assert.ok(Object.hasOwn(totals, profile));
function call(file, args, env) {
  const r = spawnSync(file, args, {stdio: 'inherit', env});
  if (r.error) throw r.error;
  assert.equal(r.signal, null);
  assert.equal(r.status, 0, file + ' ' + args.join(' '));
}

const root = mkdtempSync(join(tmpdir(), 'purview-js-'));
try {
  const path = replay ?? join(root, 'vectors');
  if (driver === '--replay') assert.ok(replay);
  else {
    assert.equal(replay, undefined);
    const flags = profile === 'fixtures' || profile === 'words' ? ['--' + profile] : [];
    call(driver, flags, {...process.env, PURVIEW_JS_VECTORS: path});
  }
  const data = readFileSync(path), modules = new Map();
  let pos = 0, answers = 0, none = 0, refused = 0, denied = 0, extra = 0;
  let largestIn = 0, largestOut = 0, exhausted = 0;
  function take(n) {
    assert.ok(Number.isSafeInteger(n) && n >= 0 && pos + n <= data.length);
    pos += n;
    return data.subarray(pos - n, pos);
  }
  while (pos < data.length) {
    const end = data.indexOf(10, pos);
    const line = take(end - pos).toString('ascii').split(' ');
    assert.equal(line.length, 5);
    take(1);
    const [tag, id, a, b, c] = line;
    assert.match(id, /^\d+$/);
    if (tag === 'entry') {
      assert.ok(!modules.has(id));
      const image = take(+c);
      const dest = join(root, id + '.mjs');
      call(langc, ['js', a, b, '-o', dest]);
      call(langc, ['check-js', a, b, dest]);
      const source = readFileSync(dest, 'latin1');
      assert.ok(source.length <= 524288);
      assert.match(source, /^[\x20-\x7e\n]+\n$/);
      assert.doesNotMatch(source, /\b(WebAssembly|import|eval|BigInt|require|fetch|process)\b/);
      const m = await import(pathToFileURL(dest));
      const limits = budget(m, image);
      const maybe = image[4] !== 1 || image[103 + image[101] + 9*image[102 + image[101]]] === 4;
      const exact = [];
      extra += arithmetic(b, m, limits, profile === 'words' ? (input, result) => {
        exact.push([input, Uint8Array.from(result)]);
      } : undefined);
      exact.reverse();
      const out = new Uint8Array(m.outputMax + 2);
      modules.set(id, {m, limits, maybe, file: a, name: b, dest, out, exact, tested: false});
      continue;
    }
    assert.equal(tag, 'case');
    const state = modules.get(id);
    const {m, limits, out, name, maybe} = state;
    const original = take(+a), input = Uint8Array.from(original);
    const want = Uint8Array.from(take(+b));
    const label = name + ' vector ' + (answers + refused + 1);
    out.fill(0xa7);
    const n = m.run(input, out.subarray(1, out.length - 1), ...limits);
    assert.equal(Buffer.compare(input, original), 0, label);
    if (c === 'ok') {
      if (profile === 'words') {
        const [pair, result] = state.exact.pop();
        assert.deepEqual(original, pair, label);
        assert.deepEqual(want, result, label);
      }
      assert.ok(want.length && want.length <= m.outputMax);
      assert.equal(n, want.length, label);
      assert.deepEqual(out.subarray(1, n + 1), want, label);
      if (maybe && n === 2) {
        assert.deepEqual(want, Uint8Array.of(0, 0));
        none++;
      }
      if (!state.tested) {
        denied += boundary(m, limits, input, want);
        state.tested = true;
      }
      answers++;
    } else {
      assert.equal(+b, 0);
      assert.match(c, /^REFUSE_(ENCODING|INDEX|TAG|BOUND)$/);
      assert.equal(n, c, label);
      refused++;
    }
    assert.equal(out[0], 0xa7);
    for (let j = 1 + want.length; j < out.length; j++) assert.equal(out[j], 0xa7, label);
    if ((c === 'ok' && ((input.length > largestIn && input.length === 8200) ||
                        (want.length > largestOut && want.length === 9226))) ||
        c === 'REFUSE_BOUND') {
      const r = spawnSync(langc, ['run-js', state.file, name, state.dest,
                                 '0x' + original.toString('hex')], {encoding: 'utf8'});
      assert.equal(r.status, c === 'ok' ? 0 : 1, label + ' ' + r.stderr);
      if (c === 'ok') {
        assert.equal(r.stdout, '0x' + Buffer.from(want).toString('hex') + '\n');
        largestIn = Math.max(largestIn, input.length);
        largestOut = Math.max(largestOut, want.length);
      } else {
        assert.match(r.stderr, /^langc: REFUSE_BOUND:/);
        assert.equal(r.stdout, '');
        exhausted++;
      }
    }
  }
  for (const {tested, name, exact} of modules.values()) {
    assert.ok(tested, name);
    assert.equal(exact.length, 0, name);
  }
  assert.deepEqual([modules.size, answers, none, refused], totals[profile]);
  if (profile === 'scalar') assert.ok(extra >= 7*5120);
  else if (profile === 'words') assert.equal(extra, 42756);
  else if (profile === 'fixtures') assert.equal(extra, 0);
  else assert.equal(largestIn, 8200);
  if (profile === 'pages') assert.deepEqual([largestOut, exhausted], [9226, 1]);
  console.log('js ' + profile + ': ' + modules.size + ' modules, ' + answers +
              ' answers (' + none + ' none), ' + refused + ' refused inputs, ' +
              denied + ' host refusals, ' + extra + ' arithmetic comparisons');
} finally {
  rmSync(root, {recursive: true, force: true});
}
