import zlib from "node:zlib";
// --- PNG -> {w,h,pal(Uint8Array rgba)|null,data}
export function decodePng(b) {
  let p = 8, w, h, d, ct, il, idat = [], plte, trns;
  while (p < b.length) {
    const n = b.readUInt32BE(p), t = b.toString("latin1", p + 4, p + 8), c = b.subarray(p + 8, p + 8 + n); p += 12 + n;
    if (t === "IHDR") { w = c.readUInt32BE(0); h = c.readUInt32BE(4); d = c[8]; ct = c[9]; il = c[12]; }
    else if (t === "PLTE") plte = c; else if (t === "tRNS") trns = c; else if (t === "IDAT") idat.push(c); else if (t === "IEND") break;
  }
  const ch = [1, 0, 3, 1, 2, 0, 4][ct], raw = zlib.inflateSync(Buffer.concat(idat)), out = new Uint8Array(w * h * ch), bpp = Math.max(1, (ch * d) >> 3);
  let q = 0;
  const pass = (pw, ph, put) => {
    const rb = Math.ceil((pw * ch * d) / 8); let prev = new Uint8Array(rb);
    for (let y = 0; y < ph; y++) {
      const f = raw[q++], r = raw.subarray(q, q + rb); q += rb;
      for (let i = 0; i < rb; i++) {
        const a = i >= bpp ? r[i - bpp] : 0, u = prev[i], c = i >= bpp ? prev[i - bpp] : 0;
        if (f === 1) r[i] += a; else if (f === 2) r[i] += u; else if (f === 3) r[i] += (a + u) >> 1;
        else if (f === 4) { const e = a + u - c, pa = Math.abs(e - a), pb = Math.abs(e - u), pc = Math.abs(e - c); r[i] += pa <= pb && pa <= pc ? a : pb <= pc ? u : c; }
      }
      prev = r;
      for (let x = 0; x < pw; x++) for (let k = 0; k < ch; k++) {
        let v; const s = x * ch + k;
        if (d === 8) v = r[s]; else if (d === 16) v = r[s * 2];
        else { v = (r[(s * d) >> 3] >> (8 - d - ((s * d) & 7))) & ((1 << d) - 1); if (ct !== 3) v = Math.round((v * 255) / ((1 << d) - 1)); }
        out[put(x, y) * ch + k] = v;
      }
    }
  };
  if (!il) pass(w, h, (x, y) => y * w + x);
  else for (const [x0, y0, dx, dy] of [[0, 0, 8, 8], [4, 0, 8, 8], [0, 4, 4, 8], [2, 0, 4, 4], [0, 2, 2, 4], [1, 0, 2, 2], [0, 1, 1, 2]]) {
    const pw = Math.ceil((w - x0) / dx), ph = Math.ceil((h - y0) / dy); if (pw > 0 && ph > 0) pass(pw, ph, (x, y) => (y0 + y * dy) * w + x0 + x * dx);
  }
  // to RGBA words, then to a palette when there are at most 256 colours
  const px = new Uint32Array(w * h);
  for (let i = 0; i < px.length; i++) {
    let r, g, bl, a = 255;
    if (ct === 3) { const v = out[i]; r = plte[v * 3]; g = plte[v * 3 + 1]; bl = plte[v * 3 + 2]; a = trns && v < trns.length ? trns[v] : 255; }
    else if (ct === 0) { r = g = bl = out[i]; if (trns && trns[1] === r) a = 0; } else if (ct === 4) { r = g = bl = out[i * 2]; a = out[i * 2 + 1]; }
    else { r = out[i * ch]; g = out[i * ch + 1]; bl = out[i * ch + 2]; if (ct === 6) a = out[i * 4 + 3]; }
    px[i] = a === 0 ? 0 : (r | (g << 8) | (bl << 16) | (a << 24)) >>> 0;
  }
  return { w, h, px };
}
export function toIndexed({ w, h, px }) {
  const m = new Map(), idx = new Uint8Array(px.length); let exact = true;
  for (let i = 0; i < px.length; i++) { let k = m.get(px[i]); if (k === undefined) { if (m.size === 256) { exact = false; break; } m.set(px[i], (k = m.size)); } idx[i] = k; }
  if (exact) return { w, h, idx, pal: Uint32Array.from(m.keys()), exact };
  // median cut to 256
  const cnt = new Map(); for (const v of px) cnt.set(v, (cnt.get(v) ?? 0) + 1);
  const box = c => { const lo = [255, 255, 255, 255], hi = [0, 0, 0, 0]; let n = 0; for (const [v, k] of c) { n += k; for (let j = 0; j < 4; j++) { const e = (v >>> (j * 8)) & 255; if (e < lo[j]) lo[j] = e; if (e > hi[j]) hi[j] = e; } }
    let ax = 0; for (let j = 1; j < 4; j++) if (hi[j] - lo[j] > hi[ax] - lo[ax]) ax = j; return { c, ax, score: (hi[ax] - lo[ax]) * Math.sqrt(n) }; };
  const boxes = [box([...cnt])];
  while (boxes.length < 256) {
    let bi = 0; for (let i = 1; i < boxes.length; i++) if (boxes[i].score > boxes[bi].score) bi = i;
    const b = boxes[bi]; if (b.c.length < 2 || !b.score) break; const s = b.ax * 8; b.c.sort((x, y) => ((x[0] >>> s) & 255) - ((y[0] >>> s) & 255));
    let t = 0, half = b.c.reduce((a, x) => a + x[1], 0) / 2, i = 0; while (i < b.c.length - 1 && (t += b.c[i][1]) < half) i++; i = Math.max(1, Math.min(b.c.length - 1, i));
    boxes[bi] = box(b.c.slice(0, i)); boxes.push(box(b.c.slice(i)));
  }
  const map = new Map(), pal = new Uint32Array(boxes.length);
  boxes.forEach((b, i) => { const s = [0, 0, 0, 0]; let n = 0; for (const [v, k] of b.c) { map.set(v, i); n += k; for (let j = 0; j < 4; j++) s[j] += ((v >>> (j * 8)) & 255) * k; } pal[i] = (Math.round(s[0] / n) | (Math.round(s[1] / n) << 8) | (Math.round(s[2] / n) << 16) | (Math.round(s[3] / n) << 24)) >>> 0; });
  for (let i = 0; i < px.length; i++) idx[i] = map.get(px[i]);
  return { w, h, idx, pal, exact };
}
// --- LZ4 block format, greedy
const tab = new Int32Array(1 << 16);
export function lz4(src) {
  const n = src.length, out = Buffer.allocUnsafe(n + ((n / 255) | 0) + 16); let o = 0, a = 0, i = 0; tab.fill(-1);
  const len = v => { while (v >= 255) { out[o++] = 255; v -= 255; } out[o++] = v; };
  const seq = (litEnd, ml, off) => { const l = litEnd - a, t = o++; out[t] = (Math.min(l, 15) << 4) | (ml ? Math.min(ml - 4, 15) : 0); if (l >= 15) len(l - 15);
    for (let k = a; k < litEnd; k++) out[o++] = src[k]; if (ml) { out[o++] = off & 255; out[o++] = off >> 8; if (ml - 4 >= 15) len(ml - 19); } };
  const lim = n - 12;
  while (i < lim) {
    const v = src[i] | (src[i + 1] << 8) | (src[i + 2] << 16) | (src[i + 3] << 24), h = Math.imul(v, -1640531535) >>> 16, r = tab[h]; tab[h] = i;
    if (r >= 0 && i - r < 65536 && src[r] === src[i] && src[r + 1] === src[i + 1] && src[r + 2] === src[i + 2] && src[r + 3] === src[i + 3]) {
      let m = 4; while (i + m < n - 5 && src[r + m] === src[i + m]) m++; seq(i, m, i - r); i += m; a = i;
    } else i++;
  }
  seq(n, 0, 0); return out.subarray(0, o);
}
export function hash(s) { let h = 0xcbf29ce484222325n; for (const c of Buffer.from(s)) h = BigInt.asUintN(64, (h ^ BigInt(c)) * 0x100000001b3n); return h; }
// --- atlas JSON (array or hash) -> table
export function atlas(j) {
  let fr = j.textures ? j.textures[0].frames : j.frames; if (!fr) return null;
  if (!Array.isArray(fr)) fr = Object.entries(fr).map(([filename, v]) => ({ filename, ...v }));
  if (fr.some(f => f.rotated)) throw new Error("rotated frame");
  const names = Buffer.from(fr.map(f => String(f.filename) + "\0").join("")), b = Buffer.alloc(4 + fr.length * 16 + names.length); b.writeUInt32LE(fr.length, 0);
  fr.forEach((f, i) => { const s = f.spriteSourceSize ?? { x: 0, y: 0 }, z = f.sourceSize ?? f.frame; [f.frame.x, f.frame.y, f.frame.w, f.frame.h, s.x, s.y, z.w, z.h].forEach((v, k) => b.writeInt16LE(Math.round(v), 4 + i * 16 + k * 2)); });
  names.copy(b, 4 + fr.length * 16); return b;
}
// --- WAV -> mono 22050 IMA ADPCM: u32 samples, u32 rate, nibbles
const ST = [7,8,9,10,11,12,13,14,16,17,19,21,23,25,28,31,34,37,41,45,50,55,60,66,73,80,88,97,107,118,130,143,157,173,190,209,230,253,279,307,337,371,408,449,494,544,598,658,724,796,876,963,1060,1166,1282,1411,1552,1707,1878,2066,2272,2499,2749,3024,3327,3660,4026,4428,4871,5358,5894,6484,7132,7845,8630,9493,10442,11487,12635,13899,15289,16818,18500,20350,22385,24623,27086,29794,32767];
const IX = [-1, -1, -1, -1, 2, 4, 6, 8];
export function adpcm(b) {
  let p = 12, rate, data, ch; while (p + 8 <= b.length) { const t = b.toString("latin1", p, p + 4), n = b.readUInt32LE(p + 4); if (t === "fmt ") { ch = b.readUInt16LE(p + 10); rate = b.readUInt32LE(p + 12); } if (t === "data") { data = b.subarray(p + 8, Math.min(b.length, p + 8 + n)); break; } p += 8 + n + (n & 1); }
  const n = (data.length / (2 * ch)) | 0, out = Buffer.alloc(8 + ((n + 1) >> 1)); out.writeUInt32LE(n, 0); out.writeUInt32LE(rate, 4); let pr = 0, ix = 0;
  for (let i = 0; i < n; i++) { const s = data.readInt16LE(i * 2 * ch); let d = s - pr, c = 0; const st = ST[ix]; if (d < 0) { c = 8; d = -d; } let v = st >> 3; if (d >= st) { c |= 4; d -= st; v += st; } if (d >= st >> 1) { c |= 2; d -= st >> 1; v += st >> 1; } if (d >= st >> 2) { c |= 1; v += st >> 2; }
    pr = Math.max(-32768, Math.min(32767, pr + (c & 8 ? -v : v))); ix = Math.max(0, Math.min(88, ix + IX[c & 7])); out[8 + (i >> 1)] |= i & 1 ? c << 4 : c; }
  return out;
}
