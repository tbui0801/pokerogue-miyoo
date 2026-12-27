import Phaser from "phaser";
import MT from "@ph/gameobjects/text/MiyooText.js";
const G = Phaser.GameObjects, F = G.GameObjectFactory, C = G.GameObjectCreator;
// [color=..], [shadow=..], ... in one text
export class BBCodeText extends G.Text {
  constructor(scene, x, y, t, style) { super(scene, x, y, "", style); this.type = "rexBBCodeText"; const w = style?.wrap; if (w?.width) this.setWordWrapWidth(w.width); this.setText(t); }
  setText(v) { v = v == null ? "" : Array.isArray(v) ? v.join("\n") : String(v); if (v === this._raw) return this; this._raw = v; const cs = []; let plain = "", st = [{}]; const re = /\[(\/?)(color|shadow|size|stroke|b|i|u|align|weight|s|y|area|url|esc)(?:=([^\]]*))?\]/g; let i = 0, m;
    const put = s => { if (!s) return; const k = st[st.length - 1]; cs.push([plain.length, k]); plain += s; };
    while ((m = re.exec(v))) { put(v.slice(i, m.index)); i = re.lastIndex; if (m[1]) { for (let j = st.length - 1; j > 0; j--) if (st[j].tag === m[2]) { st.splice(j, 1); break; } } else { const p = st[st.length - 1], n = { ...p, tag: m[2] }; if (m[2] === "color") n.c = MT.color(m[3]); if (m[2] === "shadow" && m[3]) n.s = MT.color(m[3]); st.push(n); } } put(v.slice(i)); this._cs = cs; this._plain = plain; this._text = plain; this.updateText(); return this; }
  get text() { return this._raw ?? ""; } set text(v) { this.setText(v); } get plainText() { return this._text; }
  _segs(lines) { const T = this._text, cs = this._cs ?? []; let p = 0, k = 0; return lines.map(l => { const out = []; let cur = null; for (const ch of l) { while (p < T.length && T[p] !== ch[0] && /\s/.test(T[p])) p++; while (k + 1 < cs.length && cs[k + 1][0] <= p) k++; const s = cs[k]?.[1]; if (!cur || cur.k !== s) out.push((cur = { k: s, t: "", c: s?.c, s: s?.s })); cur.t += ch; p += ch.length; } return out; }); }
  setWrapWidth(w) { return this.setWordWrapWidth(w); } setWrapMode() { return this; } setStrikethrough() { return this; } setUnderline() { return this; } setHAlign(a) { return this.setAlign(a); } setVAlign() { return this; }
}
F.register("rexBBCodeText", function (x, y, t, s) { return this.displayList.add(new BBCodeText(this.scene, x, y, t, s)); });
// Text fields: shown as text; typed into with the on-screen keyboard (osk.js)
export class InputText extends G.Text {
  constructor(scene, x, y, w, h, cfg) { super(scene, x, y, "", { fontFamily: cfg?.fontFamily, fontSize: cfg?.fontSize, color: cfg?.color }); this.type = "rexInputText"; this._w = w; this.maxLength = cfg?.maxLength ?? 64; this.inputType = cfg?.type; this.node = { style: {}, addEventListener() {}, removeEventListener() {}, setAttribute() {}, focus() {}, blur() {}, select() {} }; this.readOnly = false; this.isFocused = false; }
  setText(t) { const v = t == null ? "" : String(t), c = v !== this._text; super.setText(v); if (c && this.scene) this.emit("textchange", this); return this; }
  setFocus() { this.isFocused = true; globalThis.__osk?.(this); this.emit("focus", this); return this; } setBlur() { this.isFocused = false; this.emit("blur", this); return this; } setMaxLength(n) { this.maxLength = n; return this; } setPlaceholder() { return this; } setInputType(t) { this.inputType = t; return this; } selectAll() { return this; } setElement() { return this; } setCursorPosition() { return this; }
}
F.register("rexInputText", function (x, y, w, h, c) { return this.displayList.add(new InputText(this.scene, x, y, w, h, c)); });
class Transition extends G.Image { constructor(s, c) { super(s, c.x, c.y, c.key); this.setOrigin(0).setScale(c.scale); } transit(c) { this.scene.tweens.add({ targets: this, alpha: 0, duration: c.duration, onComplete: () => this.emit("complete") }); return this; } }
C.register("rexTransitionImagePack", function (c, add) { const o = new Transition(this.scene, c); if (add) this.displayList.add(o); return o; });
const fade = (scene, snd, dur, from, to, end) => { if (typeof snd === "string") snd = scene.sound.get(snd) ?? scene.sound.add(snd); if (!snd || snd.pendingRemove) return snd; const o = { v: from ?? snd.volume }; snd.setVolume(o.v); scene.tweens.add({ targets: o, v: to, duration: dur, onUpdate: () => snd.pendingRemove || snd.setVolume(o.v), onComplete: () => end?.(snd) }); return snd; };
export class RoundRectangle extends G.Rectangle { constructor(s, x, y, w, h, r, fill, a) { super(s, x, y, w, h, fill, a); } }
const SoundFade = { fadeOut: (scene, snd, dur, destroy = true) => fade(scene, snd, dur, undefined, 0, s => (s.pendingRemove ? 0 : destroy ? s.destroy() : s.stop())), fadeIn: (scene, snd, dur, to = 1, from = 0) => { if (typeof snd === "string") snd = scene.sound.add(snd); if (!snd.isPlaying) snd.play(); return fade(scene, snd, dur, from, to); } };
export default SoundFade;
