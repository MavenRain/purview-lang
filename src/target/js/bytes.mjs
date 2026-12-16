// The checker supplies only typed, resolved instructions. Both tables
// have four u32 fields per record. The last pair encodes an exact u64.
const fn = unpack(functions, 8), code = unpack(tape, 8);
const data = unpack(initial, 2);
const memory = new Uint8Array(65536);
const base = 40960, at = 45056, dest = 53264;
const lo = new Uint32Array(32*192), hi = new Uint32Array(32*192);
const link = new Uint32Array(32*3);
const imul = Math.imul;

function binary(op, a, b) {
  switch (op) {
  case 0x46: return a === b;
  case 0x47: return a !== b;
  case 0x48: return (a|0) < (b|0);
  case 0x49: return a < b;
  case 0x4a: return (a|0) > (b|0);
  case 0x4b: return a > b;
  case 0x4c: return (a|0) <= (b|0);
  case 0x4d: return a <= b;
  case 0x4e: return (a|0) >= (b|0);
  case 0x4f: return a >= b;
  case 0x6a: return a + b;
  case 0x6b: return a - b;
  case 0x6c: return imul(a, b);
  case 0x71: return a & b;
  case 0x72: return a | b;
  case 0x73: return a ^ b;
  case 0x74: return a << b;
  case 0x75: return a >> b;
  case 0x76: return a >>> b;
  case 0x77: return (a << b) | (a >>> -b);
  case 0x78: return (a >>> b) | (a << -b);
  }
}

// A bit shift in JS reduces its distance modulo 32. Separate the
// two whole-word cases before combining the cross-word fragments.
function wide(op, i) {
  const h = hi[i], l = lo[i], y = lo[i+1], n = y & 63;
  switch (op) {
  case 0x51: case 0x52: {
    const same = h === hi[i+1] && l === y;
    lo[i] = op === 0x51 ? same : !same;
    hi[i] = 0;
    break;
  }
  case 0x54:
    lo[i] = h < hi[i+1] || (h === hi[i+1] && l < y);
    hi[i] = 0;
    break;
  case 0x83:
    hi[i] = h & hi[i+1]; lo[i] = l & y;
    break;
  case 0x85:
    hi[i] = h ^ hi[i+1]; lo[i] = l ^ y;
    break;
  case 0x86:
    if (n >= 32) { hi[i] = l << (n-32); lo[i] = 0; }
    else if (n) { hi[i] = (h << n) | (l >>> (32-n)); lo[i] = l << n; }
    break;
  case 0x88:
    if (n >= 32) { lo[i] = h >>> (n-32); hi[i] = 0; }
    else if (n) { lo[i] = (l >>> n) | (h << (32-n)); hi[i] = h >>> n; }
    break;
  case 0x89: {
    const a = n < 32 ? h : l, b = n < 32 ? l : h, r = n & 31;
    hi[i] = r ? (a << r) | (b >>> (32-r)) : a;
    lo[i] = r ? (b << r) | (a >>> (32-r)) : b;
    break;
  }
  }
}

function transfer(op, offset, i, n, width) {
  // Add both u32 operands and the width before any narrowing.
  const p = lo[i] + offset, end = p + width, write = op >= 0x36;
  if (end > 65536 ||
      !(end <= base || (p >= dest && end <= dest + outputMax) ||
        (!write && p >= base && end <= base + data.length) ||
        (!write && p >= at && end <= at + n))) return false;
  if (write) {
    for (let j = 0; j < width; j++)
      memory[p+j] = (j < 4 ? lo[i+1] : hi[i+1]) >>> (8*(j & 3));
  } else {
    let l = 0, h = 0;
    for (let j = 0; j < width; j++) {
      if (j < 4) l |= memory[p+j] << (8*j);
      else h |= memory[p+j] << (8*(j-4));
    }
    lo[i] = op === 0x2c && l >= 128 ? l | 0xffffff00 : l;
    hi[i] = h;
  }
  return true;
}

function execute(n) {
  // 128 locals and 64 operand slots per frame. Save the return pc, the
  // caller's stack pointer and the presence of a result on each call.
  let global = base, pc = 0, start = 0, sp = 128, links = 0, left = 134217728;
  hi[0] = 0; lo[0] = n;
  while (left > 0) {
    left--;
    if (pc >= code.length) return 0;
    const op = code[pc], a = code[pc+1];
    pc += 4;
    switch (op) {
    case 2: case 3: case 11: break;
    case 12: case 13:
      if (op === 12 || lo[--sp]) {
        sp = start + 128 + code[pc-1];
        pc = 4*code[4*a+1];
      }
      break;
    case 15: {
      if (links === 0) return global === base ? lo[sp-1] : 0;
      const value = link[--links], r = value ? lo[sp-1] : 0;
      sp = link[--links];
      pc = link[--links];
      start -= 192;
      if (value) { hi[sp] = 0; lo[sp++] = r; }
      break;
    }
    case 16: {
      const f = 4*a, args = fn[f+1], locals = fn[f+3];
      if (start >= 31*192 || left < locals) return 0;
      left -= locals;
      sp -= args;
      link[links++] = pc;
      link[links++] = sp;
      link[links++] = fn[f+2];
      pc = 4*fn[f];
      start += 192;
      for (let i = 0; i < locals; i++) {
        hi[start+i] = 0;
        lo[start+i] = i < args ? lo[sp+i] : 0;
      }
      sp = start + 128;
      break;
    }
    case 0x1b:
      if (!lo[sp-1]) { hi[sp-3] = hi[sp-2]; lo[sp-3] = lo[sp-2]; }
      sp -= 2;
      break;
    case 0x20:
      hi[sp] = hi[start+a]; lo[sp++] = lo[start+a];
      break;
    case 0x21: case 0x22:
      hi[start+a] = hi[sp-1]; lo[start+a] = lo[sp-1];
      if (op === 0x21) sp--;
      break;
    case 0x23:
      hi[sp] = 0; lo[sp++] = global;
      break;
    case 0x24:
      global = lo[--sp];
      if (global > base || global < 4096 || (global & 15)) return 0;
      break;
    case 0x28: case 0x29: case 0x2c: case 0x2d: case 0x31:
    case 0x36: case 0x37: case 0x3a: case 0x3c: {
      const w = op === 0x28 || op === 0x36 ? 4 : op === 0x29 || op === 0x37 ? 8 : 1;
      const store = op >= 0x36;
      if (left < w || !transfer(op, a, sp - (store ? 2 : 1), n, w)) return 0;
      left -= w;
      if (store) sp -= 2;
      break;
    }
    case 0x41: case 0x42:
      hi[sp] = code[pc-2]; lo[sp++] = code[pc-1];
      break;
    case 0x45: case 0x50:
      lo[sp-1] = !(lo[sp-1] || hi[sp-1]);
      hi[sp-1] = 0;
      break;
    case 0xa7: case 0xad:
      hi[sp-1] = 0;
      break;
    case 0x51: case 0x52: case 0x54: case 0x83: case 0x85:
    case 0x86: case 0x88: case 0x89:
      wide(op, sp-2);
      sp--;
      break;
    default:
      lo[sp-2] = binary(op, lo[sp-2], lo[sp-1]);
      hi[sp-2] = 0;
      sp--;
    }
  }
  return 0;
}

function evaluate(input, n) {
  if (n < 8 || be32(input, 0) !== 0 || be32(input, 4) !== n-8) return 'REFUSE_ENCODING';
  for (let i = 0; i < 65536; i++) memory[i] = 0;
  for (let i = 0; i < data.length; i++) memory[base+i] = data[i];
  for (let i = 0; i < n; i++) memory[at+i] = input[i];
  const length = execute(n);
  if (!length) return 'REFUSE_BOUND';
  if (length > outputMax || memory[dest] !== 0 ||
      (length === 2 ? memory[dest+1] !== 0 :
       length < 10 || memory[dest+1] !== 1 ||
       be32(memory, dest+2) !== 0 || be32(memory, dest+6) !== length-10))
    return 'REFUSE_MODULE';
  for (let i = 0; i < length; i++) result[i] = memory[dest+i];
  return length;
}
