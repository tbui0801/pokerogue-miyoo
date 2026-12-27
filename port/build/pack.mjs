// node pack.mjs <asset dir> <locales/en dir> <out.pak>: packs the offline game's assets for the Miyoo
import fs from "node:fs"; import path from "node:path"; import os from "node:os"; import { execFileSync } from "node:child_process";
import { Worker, isMainThread, parentPort, workerData } from "node:worker_threads";
import { decodePng, toIndexed, lz4, hash, atlas, adpcm } from "./packlib.mjs";
const LANG = /[_-](de|es-ES|es-419|es-MX|fr|it|ja|ko|pt-BR|zh-Hans|zh-Hant|tr|ru|pl|uk|ca|da|ro|sv|tl|th|hi|id|vi|eu|nb-NO|gl|he|af|cs|hu|nl|el)\.(png|json)$/;
function convert(name, file) {
  if (/\.(png)$/.test(name)) {
    const m = toIndexed(decodePng(fs.readFileSync(file))), z = lz4(m.idx), h = Buffer.alloc(8); h.writeUInt16LE(m.w, 0); h.writeUInt16LE(m.h, 2); h.writeUInt16LE(m.pal.length, 4); h.writeUInt16LE(m.exact ? 0 : 1, 6);
    return { type: 2, raw: m.idx.length, buf: Buffer.concat([h, Buffer.from(m.pal.buffer), z]), lossy: !m.exact };
  }
  if (/\.json$/.test(name)) {
    const j = JSON.parse(fs.readFileSync(file, "utf8")), a = name.startsWith("images/") ? atlas(j) : null;
    const b = a ?? Buffer.from(JSON.stringify(j)); return { type: a ? 3 : 1, raw: b.length, buf: lz4(b) };
  }
  if (/\.(wav|m4a)$/i.test(name)) {
    const t = path.join(os.tmpdir(), `pk${process.pid}_${workerData.id}.wav`);
    try { execFileSync("/usr/bin/afconvert", ["-f", "WAVE", "-d", "LEI16@22050", "-c", "1", "--mix", file, t], { stdio: "pipe" }); } catch { return { err: "audio " + name }; }
    const b = adpcm(fs.readFileSync(t)); fs.unlinkSync(t); return { type: 4, raw: b.length, buf: b };
  }
  const b = fs.readFileSync(file); return { type: 0, raw: b.length, buf: b };
}
if (!isMainThread) {
  const { files, part } = workerData, fd = fs.openSync(part, "w"); let off = 0; const idx = [], errs = []; let lossy = 0;
  for (const [n, f] of files) { try { const r = convert(n, f); if (r.err) { errs.push(r.err); continue; } fs.writeSync(fd, r.buf); idx.push([n, r.type, off, r.buf.length, r.raw]); off += r.buf.length; if (r.lossy) lossy++; } catch (e) { errs.push(n + ": " + e.message); } }
  fs.closeSync(fd); parentPort.postMessage({ idx, errs, lossy });
} else {
  const [src, loc, out] = process.argv.slice(2), files = [];
  const walk = (d, pre) => { for (const e of fs.readdirSync(d, { withFileTypes: true })) { if (e.name.startsWith(".")) continue; const n = pre + e.name, f = path.join(d, e.name); if (e.isDirectory()) walk(f, n + "/"); else files.push([n, f]); } };
  for (const d of ["images", "audio", "battle-anims", "fonts"]) walk(path.join(src, d), d + "/");
  for (const f of ["biome-bgm-loop-points.json", "exp-sprites.json", "starter-colors.json"]) files.push([f, path.join(src, f)]);
  walk(loc, "locales/en/");
  const only = process.env.ONLY && new RegExp(process.env.ONLY), keep = files.filter(([n]) => !LANG.test(n) && !/\.(mp4|md|txt|webm)$/.test(n) && !/devanagari|thai/.test(n) && (!only || only.test(n)));
  const N = Math.min(6, os.cpus().length), parts = Array.from({ length: N }, () => []); keep.map(f => [fs.statSync(f[1]).size, f]).sort((a, b) => b[0] - a[0]).forEach(([, f], i) => parts[i % N].push(f));
  const res = await Promise.all(parts.map((files, id) => new Promise((ok, no) => { const part = `${out}.${id}`; new Worker(new URL(import.meta.url), { workerData: { files, part, id } }).on("message", r => ok({ ...r, part })).on("error", no); })));
  const total = res.reduce((a, r) => a + r.idx.length, 0), hdr = 16 + total * 24, ents = []; let base = hdr;
  for (const r of res) { for (const [n, t, o, c, raw] of r.idx) ents.push([hash(n), base + o, c, raw, t, n]); base += fs.statSync(r.part).size; }
  ents.sort((a, b) => (a[0] < b[0] ? -1 : a[0] > b[0] ? 1 : 0)); for (let i = 1; i < ents.length; i++) if (ents[i][0] === ents[i - 1][0]) throw new Error("hash clash " + ents[i][5]);
  const h = Buffer.alloc(hdr); h.write("PKR1", 0); h.writeUInt32LE(total, 4); ents.forEach((e, i) => { const p = 16 + i * 24; h.writeBigUInt64LE(e[0], p); h.writeUInt32LE(e[1], p + 8); h.writeUInt32LE(e[2], p + 12); h.writeUInt32LE(e[3], p + 16); h.writeUInt32LE(e[4], p + 20); });
  const fd = fs.openSync(out, "w"); fs.writeSync(fd, h); for (const r of res) { const s = fs.openSync(r.part, "r"), b = Buffer.alloc(8 << 20); let n; while ((n = fs.readSync(s, b)) > 0) fs.writeSync(fd, b, 0, n); fs.closeSync(s); fs.unlinkSync(r.part); } fs.closeSync(fd);
  console.log(`${total} files, ${(base / 1048576).toFixed(0)} MB, ${res.reduce((a, r) => a + r.lossy, 0)} images reduced to 256 colours`); const e = res.flatMap(r => r.errs); console.log(e.length, "errors", e.slice(0, 15));
}
