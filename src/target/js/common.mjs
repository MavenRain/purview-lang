// purview-lang js-v1. Check the complete file against its entry before use.
// All private storage is made while loading. Only validated, disjoint byte
// views cross the boundary. Ignore user properties, iterators and methods.
const typed = Object.getPrototypeOf(Uint8Array.prototype);
function getter(proto, key) {
  return Function.prototype.call.bind(Object.getOwnPropertyDescriptor(proto, key).get);
}
const brand = getter(typed, Symbol.toStringTag);
const size = getter(typed, 'length');
const backing = getter(typed, 'buffer');
const resizable = getter(ArrayBuffer.prototype, 'resizable');
const detached = getter(ArrayBuffer.prototype, 'detached');
const integer = Number.isSafeInteger;
const result = new Uint8Array(outputMax);

function room(view) {
  try {
    if (brand(view) !== 'Uint8Array') return null;
    const buf = backing(view);
    // These getters also reject shared backing storage.
    return resizable(buf) || detached(buf) ? null : buf;
  } catch {
    return null;
  }
}
function allowance(n) {
  return integer(n) && n >= 0;
}
export function run(input, output, work, depth, slots, space) {
  if (arguments.length !== 6 || !allowance(work) || !allowance(depth) ||
      !allowance(slots) || !allowance(space)) return 'REFUSE_BOUND';
  if (depth < frames || slots < stack) return 'REFUSE_STACK';
  if (space < bytes) return 'REFUSE_MEMORY';
  if (work < steps) return 'REFUSE_STEPS';
  const src = room(input), dst = room(output);
  if (!src || !dst || src === dst || size(output) < outputMax) return 'REFUSE_MEMORY';
  const n = size(input);
  if (n > inputMax) return 'REFUSE_ENCODING';
  const count = evaluate(input, n);
  if (typeof count !== 'number') return count;
  if (!integer(count) || count < 1 || count > outputMax) return 'REFUSE_MODULE';
  for (let i = 0; i < count; i++) output[i] = result[i];
  return count;
}

// The checker permits only lowercase hex and an exact count of digits.
function unpack(text, width) {
  const dest = width === 2 ? new Uint8Array(text.length / 2) : new Uint32Array(text.length / 8);
  let p = 0;
  for (let i = 0; i < dest.length; i++) {
    let n = 0;
    for (let j = 0; j < width; j++) {
      const c = text.charCodeAt(p++);
      n = 16*n + (c <= 57 ? c - 48 : c - 87);
    }
    dest[i] = n;
  }
  return dest;
}
function be32(a, i) {
  return a[i]*16777216 + a[i+1]*65536 + a[i+2]*256 + a[i+3];
}
