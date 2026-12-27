// Edits Phaser's Text.js: no canvas per text. Lines are laid out as Phaser does and drawn by the C side.
export default function (s) {
  const rep = (a, b) => { const n = s.replace(a, b); if (n === s) throw new Error("Text.js changed: " + a); s = n; };
  rep(/this\.canvas = CanvasPool\.create\(this\);/, "this.canvas = MT.canvas;");
  rep(/this\._textureKey = UUID\(\);[\s\S]*?(?=\s*\/\/[^\n]*\n\s*this\.initRTL|\s*this\.initRTL\(\);)/, "this._textureKey = '__TEXT'; this.texture = MT.texture(scene); this.context = MT.context; this.frame = new MT.Frame(this.texture, null, 0, 0, 0, 1, 1); this._dirty = true; this._runs = []; this._nt = null;\n");
  rep(/this\.initRTL\(\);/, "");
  rep(/updateText: function \(\)\s*\{[\s\S]*?\n    \},\n/, "updateText: MT.updateText,\n");
  rep(/preDestroy: function \(\)\s*\{[\s\S]*?\n    \}\n/, "preDestroy: function () { this._nt = null; this._runs = null; this.frame = null; this.texture = null; }\n");
  return "var MT = require('./MiyooText');\n" + s;
}
