// Raw export tests. None of the bad arguments may invoke a user hook.
import assert from 'node:assert/strict';

export function budget(m, image) {
  assert.equal(m.ir, image.toString('hex'));
  const v = image[4], layout = 102 + image[101], scalar = v === 1;
  const sizes = layout + 1 + 9 * (image[layout] + 1);
  const i = scalar ? image[sizes] : 8200;
  const o = scalar ? image[sizes + 1] : 9226;
  const p = scalar ? sizes + 2 : layout + 17;
  const base = [0, 8, 16, 24].map(k => Number(image.readBigUInt64BE(p + k)));
  assert.deepEqual([m.inputMax, m.outputMax], [i, o]);
  const work = scalar ? 16384 * image.readUInt16BE(p + 32) : 512 * 134217728;
  const expected = [
    base[0] + 128 * (524288 + 65536 + 4096 + 4*i + 6*o + 1) + work,
    base[1] + 8 + (scalar ? 0 : 32),
    base[2] + 1024 + (scalar ? 0 : 32*195),
    base[3] + 4194304 + (scalar ? 0 : 524288)
  ];
  assert.deepEqual([m.steps, m.frames, m.stack, m.bytes], expected);
  assert.ok(expected.every(x => Number.isSafeInteger(x) && x > 0));
  return expected;
}

export function boundary(m, limits, input, want) {
  const bytes = n => new Uint8Array(n);
  const copy = Uint8Array.from(input);
  const out = bytes(m.outputMax + 2).fill(0xa7);
  const result = out.subarray(1, out.length - 1);
  let refused = 0, observed = 0;
  function no(why, ...args) {
    assert.equal(m.run(...args), why);
    assert.ok(out.every(x => x === 0xa7));
    assert.deepEqual(input, copy);
    refused++;
  }
  function observe() {
    observed++;
    throw new Error('called user code');
  }
  const fake = new Proxy(bytes(0), {get: observe, getPrototypeOf: observe});
  const revoked = Proxy.revocable(bytes(1), {});
  revoked.revoke();
  const detached = bytes(input.length);
  structuredClone(detached.buffer, {transfer: [detached.buffer]});
  for (const invalid of [null, 0, [], {}, '00', 1n, Symbol(), fake, revoked.proxy,
                         new DataView(new ArrayBuffer(1)), new Uint16Array(1),
                         new Uint8ClampedArray(m.outputMax), detached,
                         new Uint8Array(new SharedArrayBuffer(m.outputMax)),
                         new Uint8Array(new ArrayBuffer(m.outputMax, {maxByteLength: 16384})),
                         {[Symbol.toStringTag]: 'Uint8Array', get length() { observe(); }}]) {
    no('REFUSE_MEMORY', invalid, result, ...limits);
    no('REFUSE_MEMORY', copy, invalid, ...limits);
  }
  no('REFUSE_MEMORY', copy, bytes(m.outputMax - 1), ...limits);
  const shared = bytes(Math.max(m.outputMax, copy.length));
  shared.set(copy);
  const saved = shared.slice();
  no('REFUSE_MEMORY', shared.subarray(0, copy.length), shared, ...limits);
  assert.deepEqual(shared, saved);
  const low = ['REFUSE_STEPS', 'REFUSE_STACK', 'REFUSE_STACK', 'REFUSE_MEMORY'];
  for (let j = 0; j < 4; j++) {
    no('REFUSE_BOUND', copy, result, ...limits.slice(0, j));
    no(low[j], copy, result, ...limits.with(j, limits[j] - 1));
    for (const x of [undefined, null, NaN, Infinity, -1, 1.25, 2**53, 2**64,
                     '1', 1n, Symbol(), fake, {valueOf: observe}])
      no('REFUSE_BOUND', copy, result, ...limits.with(j, x));
  }
  no('REFUSE_BOUND', copy, result, ...limits, 0);
  no('REFUSE_ENCODING', bytes(m.inputMax + 1), result, ...limits);
  no('REFUSE_ENCODING', bytes(65536), result, ...limits);
  if (m.inputMax === 8200) {
    for (const n of [8193n, 1n << 32n, (1n << 53n) + 1n, (1n << 64n) - 1n]) {
      const frame = bytes(8);
      new DataView(frame.buffer).setBigUint64(0, n);
      no('REFUSE_ENCODING', frame, result, ...limits);
    }
  }
  // Use internal slots even when ordinary property reads would throw.
  class Unfriendly extends Uint8Array {
    get length() { observe(); }
    get byteLength() { observe(); }
    get buffer() { observe(); }
    get byteOffset() { observe(); }
    get [Symbol.toStringTag]() { observe(); }
    set() { observe(); }
    [Symbol.iterator]() { observe(); }
  }
  const src = new Unfriendly(copy.buffer);
  const dst = new Unfriendly(out.buffer, 1, m.outputMax);
  for (const permit of [limits, limits.map(() => Number.MAX_SAFE_INTEGER)]) {
    assert.equal(m.run(src, dst, ...permit), want.length);
    assert.deepEqual(result.slice(0, want.length), want);
    assert.ok(out[0] === 0xa7 && out.subarray(want.length + 1).every(x => x === 0xa7));
    out.fill(0xa7);
  }
  assert.equal(observed, 0);
  assert.deepEqual(input, copy);
  return refused;
}

// An independent, exact arithmetic oracle exercises carries, products
// at the fit threshold and division of full-width operands.
export function arithmetic(name, m, limits, record) {
  const max = (1n << 64n) - 1n;
  const op = {
    plus: (a,b) => a + b,
    times: (a,b) => a * b,
    minus: (a,b) => a < b ? 0n : a - b,
    divide: (a,b) => b === 0n ? null : a / b,
    modulo: (a,b) => b === 0n ? null : a % b,
    lessEq: (a,b) => a <= b,
    equal: (a,b) => a === b
  }[name];
  if (!op) return 0;
  let x = 0x4312fedca765890bn;
  function word() {
    x ^= (x << 13n) & max;
    x ^= x >> 7n;
    x ^= (x << 17n) & max;
    return x;
  }
  const input = Buffer.alloc(16), out = Buffer.alloc(m.outputMax);
  let comparisons = 0;
  function test(a, b) {
    input.writeBigUInt64BE(a);
    input.writeBigUInt64BE(b, 8);
    const r = op(a, b);
    const expected = typeof r === 'boolean' ? (r ? '0001' : '0000') :
        r === null || r > max ? '0000' :
        (name === 'minus' ? '00' : '0001') + r.toString(16).padStart(16, '0');
    const n = m.run(input, out, ...limits);
    assert.equal(n, expected.length / 2);
    assert.equal(out.toString('hex', 0, n), expected, name + ' ' + a + ' ' + b);
    if (record) record(Buffer.from(input), Buffer.from(expected, 'hex'));
    comparisons++;
  }
  for (let j = 0; j < 1024; j++) {
    const a = word(), b = word(), divisor = b >> BigInt(j % 64) || 1n;
    test(a, b);
    test(a, divisor);
    test(a, max - a);
    test(max / divisor, divisor);
    if (divisor > 1n) test(max / divisor + 1n, divisor);
    test(a, a);
  }
  return comparisons;
}
