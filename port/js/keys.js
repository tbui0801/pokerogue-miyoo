// The game's prompts show keyboard keys; on the Miyoo they show the button that sends that key (see plat_miyoo.c).
import Frame from "@ph/textures/Frame.js";
const G = { A: "010101111101101", B: "110101110101110", X: "101101010101101", Y: "101101010010010", L: "100100100100111", R: "110101110101101", S: "011100010001110", E: "111100110100111", T: "111010010010010", 1: "010110010010111", 2: "110001010100111" };
const MAP = { F: "L1", R: "R1", G: "L2", E: "R2", N: "Y", V: "X", C: "SE", ESC: "ST", M: "ST", SPACE: "A", Z: "A", BACK: "B", BACKSPACE: "B", X: "B" };
export function miyooKeys(tex) {
  const N = globalThis.N, ink = [248, 248, 248, 255], edge = [24, 24, 40, 255], body = [72, 72, 112, 255];
  for (const [key, label] of Object.entries(MAP)) {
    const name = key + ".png"; if (!tex.has(name)) continue;
    const w = label.length > 1 ? 13 : 12, h = 11, px = new Uint8Array(w * h * 4), set = (x, y, c) => px.set(c, (y * w + x) * 4);
    for (let y = 0; y < h; y++) for (let x = 0; x < w; x++) { const ex = x === 0 || x === w - 1, ey = y === 0 || y === h - 1; if (ex && ey) continue; set(x, y, ex || ey || y === h - 2 ? edge : body); }
    const tw = label.length * 4 - 1; let x0 = (w - tw) >> 1; for (const ch of label) { for (let i = 0; i < 15; i++) if (G[ch][i] === "1") set(x0 + (i % 3), 2 + ((i / 3) | 0), ink); x0 += 4; }
    const image = N.texBlank(w, h); N.texPut(image, 0, 0, w, h, px.buffer); tex.get(name); const f = new Frame(tex, name, 0, 0, 0, w, h); f.source = { image, width: w, height: h, resolution: 1 }; tex.frames[name] = f;
  }
}
