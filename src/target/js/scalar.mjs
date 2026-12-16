// PVIR v1. Arguments occupy 0..7 and a definition at pc owns slot 8+pc.
const program = unpack(ir, 2);
const layout = 103 + program[101], arity = program[layout - 1];
const kind = layout + 9*arity, start = kind + 9 + 36;
const count = program[start - 2]*256 + program[start - 1];
const hi = new Uint32Array(264), lo = new Uint32Array(264);
const tag = new Uint8Array(264);
const left = new Uint16Array(4), right = new Uint16Array(4);
const product = new Float64Array(8);
const floor = Math.floor;

function put(i, w) {
  result[i] = w >>> 24;
  result[i+1] = w >>> 16;
  result[i+2] = w >>> 8;
  result[i+3] = w;
}
function less(ah, al, bh, bl) {
  return ah < bh || (ah === bh && al < bl);
}
function limbs(a, h, l) {
  a[0] = l; a[1] = l >>> 16;
  a[2] = h; a[3] = h >>> 16;
}
function multiply(r, x, y) {
  limbs(left, hi[x], lo[x]);
  limbs(right, hi[y], lo[y]);
  for (let i = 0; i < 8; i++) product[i] = 0;
  for (let i = 0; i < 4; i++)
    for (let j = 0; j < 4; j++) product[i+j] += left[i]*right[j];
  for (let i = 0; i < 7; i++) {
    product[i+1] += floor(product[i] / 65536);
    product[i] &= 65535;
  }
  if (product[4] || product[5] || product[6] || product[7]) return;
  tag[r] = 1;
  hi[r] = product[3]*65536 + product[2];
  lo[r] = product[1]*65536 + product[0];
}
function divide(r, x, y, remainder) {
  const dh = hi[y], dl = lo[y];
  if (!(dh || dl)) return;
  let h = 0, l = 0, qh = 0, ql = 0;
  for (let i = 63; i >= 0; i--) {
    const bit = ((i >= 32 ? hi[x] : lo[x]) >>> (i & 31)) & 1;
    h = ((h << 1) | (l >>> 31)) >>> 0;
    l = ((l << 1) | bit) >>> 0;
    if (!less(h, l, dh, dl)) {
      h = (h - dh - (l < dl ? 1 : 0)) >>> 0;
      l = (l - dl) >>> 0;
      if (i >= 32) qh |= 1 << (i - 32);
      else ql |= 1 << i;
    }
  }
  hi[r] = remainder ? h : qh;
  lo[r] = remainder ? l : ql;
  tag[r] = 1;
}

function evaluate(input, n) {
  if (n !== inputMax) return 'REFUSE_ENCODING';
  for (let i = 0, j = 0; i < arity; i++) {
    const p = layout + 9*i, t = program[p];
    hi[i] = lo[i] = 0;
    if (t === 1) {
      lo[i] = input[j++];
      if (lo[i] > 1) return 'REFUSE_TAG';
    } else if (t !== 2) {
      hi[i] = be32(input, j);
      lo[i] = be32(input, j + 4);
      if (less(be32(program, p+1), be32(program, p+5), hi[i], lo[i])) return 'REFUSE_INDEX';
      j += 8;
    }
  }
  for (let pc = 0; pc < count; pc++) {
    const p = start + 12*pc, op = program[p], r = pc + 8;
    const x = 8 + program[p+1], y = 8 + program[p+2];
    hi[r] = lo[r] = tag[r] = 0;
    switch (op) {
    case 0:
      hi[r] = hi[x-8]; lo[r] = lo[x-8];
      break;
    case 1: case 2: case 4:
      hi[r] = be32(program, p+4); lo[r] = be32(program, p+8);
      break;
    case 3: case 6:
      break;
    case 5: case 7:
      hi[r] = hi[x]; lo[r] = lo[x]; tag[r] = op === 7 ? 1 : 0;
      break;
    case 8: {
      const arm = lo[x] ? y : 8 + program[p+3];
      hi[r] = hi[arm]; lo[r] = lo[arm]; tag[r] = tag[arm];
      break;
    }
    case 9: case 14: {
      const low = lo[x] + lo[y];
      const high = hi[x] + hi[y] + (low > 0xffffffff ? 1 : 0);
      if (high <= 0xffffffff) {
        hi[r] = high; lo[r] = low; tag[r] = 1;
      }
      break;
    }
    case 10: case 15:
      multiply(r, x, y);
      break;
    case 11:
      if (!less(hi[x], lo[x], hi[y], lo[y])) {
        hi[r] = hi[x] - hi[y] - (lo[x] < lo[y] ? 1 : 0);
        lo[r] = lo[x] - lo[y];
      }
      break;
    case 12:
      lo[r] = less(hi[y], lo[y], hi[x], lo[x]) ? 0 : 1;
      break;
    case 13:
      lo[r] = hi[x] === hi[y] && lo[x] === lo[y] ? 1 : 0;
      break;
    case 16: case 17:
      divide(r, x, y, op === 17);
      break;
    default: return 'REFUSE_MODULE';
    }
  }
  const last = 7 + count, t = program[kind];
  result[0] = 0;
  if (t === 2) return 1;
  if (t === 1) {
    result[1] = lo[last];
    return 2;
  }
  if (t === 4) {
    result[1] = tag[last];
    if (!tag[last]) return 2;
  }
  const p = t === 4 ? 2 : 1;
  put(p, hi[last]);
  put(p + 4, lo[last]);
  return p + 8;
}
