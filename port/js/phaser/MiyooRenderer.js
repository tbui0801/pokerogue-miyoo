// Walks the display list and hands draw commands to the C renderer (640x360: a third of the game's 1920x1080).
var N = globalThis.N, S = 1 / 3;
function Nodes() { this.map = {}; }
Nodes.prototype = { addNode: function (n, v) { this.map[n] = v; }, getNode: function (n) { return this.map[n] || null; }, hasNode: function (n) { return !!this.map[n]; } };
function MiyooRenderer(game) { this.game = game; this.renderNodes = new Nodes(); this.type = 2; this.gl = null; this.width = 1920; this.height = 1080; this.maxTextures = 1; this.contextLost = false; this.count = 0; this.fieldEnv = null; this.drew = false; }
var fieldName = 'FieldSpriteSubmitter', spriteName = 'SpriteSubmitter';
function tintOf(o) { return o.tintTopLeft === undefined ? (o.tint === undefined ? 0xffffff : o.tint) : o.tintTopLeft; }
function lerp3(a, b, t) { return [a[0] + (b[0] - a[0]) * t, a[1] + (b[1] - a[1]) * t, a[2] + (b[2] - a[2]) * t]; }
MiyooRenderer.prototype = { constructor: MiyooRenderer,
  boot: function () {}, resize: function () {}, getMaxTextureSize: function () { return 4096; }, deleteTexture: function () { return null; }, on: function () { return this; }, off: function () { return this; }, once: function () { return this; }, destroy: function () {}, snapshot: function () {}, setBlendMode: function () {},
  preRender: function () { this.count = 0; N.begin(0); this.env(); },
  postRender: function () { this.drew = N.end(); },
  env: function () { // the shaders' day/night tint, once per frame
    var h = this.renderNodes.map.FieldSpriteBatchHandler, u = {}; if (!h || !globalThis.__scene || !globalThis.__scene.arena) return; h.programManager.setUniform = function (k, v) { u[k] = v; }; h.setupUniforms(null);
    var t = u.time, d = u.dayTint, k = u.duskTint, n = u.nightTint, o = u.overrideTint, r;
    if (o[0] > 0 || o[1] > 0 || o[2] > 0) r = o; else if (t < .25) r = d; else if (!u.isOutside && t < .5) r = lerp3(d, n, (t - .25) / .25); else if (t < .375) r = lerp3(d, k, (t - .25) / .125); else if (t < .5) r = lerp3(k, n, (t - .375) / .125);
    else if (t < .75) r = n; else if (!u.isOutside) r = lerp3(n, d, (t - .75) / .25); else if (t < .875) r = lerp3(n, k, (t - .75) / .125); else r = lerp3(k, d, (t - .875) / .125);
    var c = u.terrainColor; N.env(r[0], r[1], r[2], c[0], c[1], c[2]); },
  render: function (scene, children, camera) {
    var ox = -camera.scrollX, oy = -camera.scrollY, sh = camera.shakeEffect; if (sh && sh.isRunning) { ox += sh._offsetX; oy += sh._offsetY; } var z = camera.zoom * S, w = camera.width / 2, h = camera.height / 2, ex = (w + (ox - w) * camera.zoom) * S, ey = (h + (oy - h) * camera.zoom) * S;
    for (var i = 0; i < children.length; i++) this.draw(children[i], z, 0, 0, z, ex, ey, camera.alpha, 0);
    var f = camera.fadeEffect, l = camera.flashEffect; if (f && (f.isRunning || f.isComplete) && f.alpha > 0) N.rect(0, 0, 640, 360, 1, 0, 0, 1, 0, 0, (f.red << 16) | (f.green << 8) | f.blue, f.alpha, 0); if (l && l.isRunning && l.alpha > 0) N.rect(0, 0, 640, 360, 1, 0, 0, 1, 0, 0, (l.red << 16) | (l.green << 8) | l.blue, l.alpha, 0);
    var a = camera.filters.external.list; for (var j = 0; j < a.length; j++) if (a[j].active && a[j].invertScreen) N.invert(); },
  world: function (o) { var m = o.getWorldTransformMatrix(); return [m.a * S, m.b * S, m.c * S, m.d * S, m.e * S, m.f * S]; },
  mask: function (o) { // returns 1 clip, 2 mask, 0 none
    var l = o.filters.external.list, m = null; for (var i = 0; i < l.length; i++) if (l[i].active && l[i].maskGameObject) m = l[i].maskGameObject; if (!m || !m.scene) return 0; var w = this.world(m);
    if (m.commandBuffer) { var b = m.commandBuffer, x0 = 1e9, y0 = 1e9, x1 = -1e9, y1 = -1e9; for (var k = 0; k < b.length; k++) { if (b[k] === 0 || b[k] === 21) k += b[k] ? 8 : 0; else if (b[k] === FILL_RECT) { x0 = Math.min(x0, b[k + 1]); y0 = Math.min(y0, b[k + 2]); x1 = Math.max(x1, b[k + 1] + b[k + 3]); y1 = Math.max(y1, b[k + 2] + b[k + 4]); k += 4; } else if (b[k] === FILL_STYLE) k += 2; else if (b[k] === LINE_STYLE) k += 3; }
      if (x1 < x0) return 0; var X = Math.round(w[0] * x0 + w[4]), Y = Math.round(w[3] * y0 + w[5]); N.clip(X, Y, Math.round(w[0] * x1 + w[4]) - X, Math.round(w[3] * y1 + w[5]) - Y); return 1; }
    if (m.frame && m.frame.source && m.frame.source.image) { var f = m.frame, fx = m.flipX ? -1 : 1, x = -m.displayOriginX + f.x, y = -m.displayOriginY + f.y; if (m.flipX) x += m.displayOriginX * 2 - f.realWidth; N.mask(f.source.image, f.cutX, f.cutY, f.cutWidth, f.cutHeight, w[0] * fx, w[1] * fx, w[2], w[3], w[0] * fx * x + w[2] * y + w[4], w[1] * fx * x + w[3] * y + w[5]); return 2; } return 0; },
  draw: function (o, pa, pb, pc, pd, pe, pf, pal, pbl) {
    if (o.renderFlags !== 15) return; // Phaser's own "visible, alpha > 0, scale != 0, has a texture"
    var al = pal * (o._alpha === undefined ? 1 : o._alpha); if (al < .004) return;
    var sx = o._scaleX === undefined ? 1 : o._scaleX, sy = o._scaleY === undefined ? 1 : o._scaleY, x = o.x || 0, y = o.y || 0, r = o._rotation || 0, a, b, c, d, bl = o._blendMode > 0 ? o._blendMode : pbl;
    if (r === 0) { a = pa * sx; b = pb * sx; c = pc * sy; d = pd * sy; } else { var q = Math.cos(r), s = Math.sin(r); a = (pa * q + pc * s) * sx; b = (pb * q + pd * s) * sx; c = (pc * q - pa * s) * sy; d = (pd * q - pb * s) * sy; }
    var e = pa * x + pc * y + pe, f = pb * x + pd * y + pf, mk = o.filters ? this.mask(o) : 0, fn = o.__draw;
    if (fn) fn.call(o, this, a, b, c, d, e, f, al, bl); if (mk === 1) N.clip(); else if (mk === 2) N.mask(); },
  quad: function (o, fr, sx, sy, sw, sh, x, y, a, b, c, d, e, f, al, bl) { if (sw <= 0 || sh <= 0) return; this.count++; var t = tintOf(o), fx = (t & 0xffffff) !== 0xffffff || o.tintMode === FILL ? 1 : 0; if (fx) N.fx(t, o.tintMode === FILL ? 1 : 0, 0, 0); N.quad(fr.source.image, sx, sy, sw, sh, a, b, c, d, a * x + c * y + e, b * x + d * y + f, al, bl, fx); }
};
var CMD = require('../gameobjects/graphics/Commands'), FILL_RECT = CMD.FILL_RECT, FILL_STYLE = CMD.FILL_STYLE, LINE_STYLE = CMD.LINE_STYLE, FILL = require('../renderer/TintModes').FILL;
// ---- how each kind of object draws itself
function drawImage(R, a, b, c, d, e, f, al, bl) {
  var fr = this.frame; if (!fr || !fr.source || !fr.source.image) return; var img = fr.source.image, fx = this.flipX, fy = this.flipY, x, y, sx, sy, sw, sh;
  if (this.isCropped) { var k = this._crop; if (k.flipX !== fx || k.flipY !== fy) fr.updateCropUVs(k, fx, fy); sx = k.cx; sy = k.cy; sw = k.cw; sh = k.ch; x = k.x; y = k.y; } else { sx = fr.cutX; sy = fr.cutY; sw = fr.cutWidth; sh = fr.cutHeight; x = fr.x; y = fr.y; }
  if (sw <= 0 || sh <= 0) return; x -= this.displayOriginX; y -= this.displayOriginY;
  if (fx) { x += this.displayOriginX * 2 - fr.realWidth; a = -a; b = -b; } if (fy) { y += this.displayOriginY * 2 - fr.realHeight; c = -c; d = -d; }
  var sub = this.customRenderNodes && this.customRenderNodes.Submitter, use = 0, t = tintOf(this) & 0xffffff, fill = this.tintMode === FILL ? 1 : 0, dat; R.count++;
  if (sub && (dat = this.renderNodeData[sub.name])) { use = 1;
    if (sub.name === spriteName) { sub.setRenderOptions(this); var o = sub.out; N.fx(t, fill, o.ignoreTimeTint ? 0 : 1, 0); N.fx2(o.tone, o.teraColor, Math.floor(performance.now() / 66) * 66 % 500000 / 500000, o.baseVariantColors[3] ? o.baseVariantColors : null, o.variantColors, o.spriteColors[3] ? o.spriteColors : null, o.fusionSpriteColors); }
    else N.fx(t, fill, dat.ignoreTimeTint ? 0 : 1, dat.terrainColorRatio || 0); }
  else if (t !== 0xffffff || fill) { use = 1; N.fx(t, fill, 0, 0); }
  N.quad(img, sx, sy, sw, sh, a, b, c, d, a * x + c * y + e, b * x + d * y + f, al, bl, use); }
function drawContainer(R, a, b, c, d, e, f, al, bl) { var l = this.list; for (var i = 0; i < l.length; i++) R.draw(l[i], a, b, c, d, e, f, al, bl); }
function drawRect(R, a, b, c, d, e, f, al, bl) { var x = -this.displayOriginX, y = -this.displayOriginY, w = this.width, h = this.height; if (this.isFilled) N.rect(x, y, w, h, a, b, c, d, e, f, this.fillColor, al * this.fillAlpha, bl); if (this.isStroked && this.lineWidth > 0) { var l = this.lineWidth, k = this.strokeColor, z = al * this.strokeAlpha; N.rect(x - l / 2, y - l / 2, w + l, l, a, b, c, d, e, f, k, z, bl); N.rect(x - l / 2, y + h - l / 2, w + l, l, a, b, c, d, e, f, k, z, bl); N.rect(x - l / 2, y + l / 2, l, h - l, a, b, c, d, e, f, k, z, bl); N.rect(x + w - l / 2, y + l / 2, l, h - l, a, b, c, d, e, f, k, z, bl); } }
function line(x0, y0, x1, y1, w, a, b, c, d, e, f, k, al) { var dx = x1 - x0, dy = y1 - y0, l = Math.sqrt(dx * dx + dy * dy); if (!l) return; dx /= l; dy /= l; N.rect(0, -w / 2, l, w, a * dx + c * dy, b * dx + d * dy, -a * dy + c * dx, -b * dy + d * dx, a * x0 + c * y0 + e, b * x0 + d * y0 + f, k, al, 0); }
function drawPoly(R, a, b, c, d, e, f, al) { var p = this.pathData, ix = this.pathIndexes, ox = -this._displayOriginX, oy = -this._displayOriginY; if (!p) return; if (this.isFilled && ix) for (var i = 0; i < ix.length; i += 3) { var v = []; for (var j = 0; j < 3; j++) { var X = p[ix[i + j] * 2] + ox, Y = p[ix[i + j] * 2 + 1] + oy; v.push(a * X + c * Y + e, b * X + d * Y + f); } N.tri(v[0], v[1], v[2], v[3], v[4], v[5], this.fillColor, al * this.fillAlpha); }
  if (this.isStroked) for (var q = 0; q + 3 < p.length; q += 2) line(p[q] + ox, p[q + 1] + oy, p[q + 2] + ox, p[q + 3] + oy, this.lineWidth, a, b, c, d, e, f, this.strokeColor, al * this.strokeAlpha); }
function drawLine(R, a, b, c, d, e, f, al) { var g = this.geom, x = -this._displayOriginX, y = -this._displayOriginY; if (this.isStroked) line(g.x1 + x, g.y1 + y, g.x2 + x, g.y2 + y, this.lineWidth, a, b, c, d, e, f, this.strokeColor, al * this.strokeAlpha); }
function drawNine(R, a, b, c, d, e, f, al, bl) { var fr = this.frame; if (!fr || !fr.source || !fr.source.image) return; var w = this.width, h = this.height, l = this.leftWidth, r = this.rightWidth, t = this.topHeight, m = this.bottomHeight, x = -w * this.originX, y = -h * this.originY, fw = fr.cutWidth, fh = fr.cutHeight; if (this.is3Slice) { t = h; m = 0; }
  var xs = [0, l, w - r], ws = [l, w - l - r, r], us = [0, l, fw - r], uw = [l, fw - l - r, r], ys = [0, t, h - m], hs = [t, h - t - m, m], vs = [0, this.is3Slice ? fh : t, fh - m], vh = [this.is3Slice ? fh : t, this.is3Slice ? 0 : fh - t - m, m];
  for (var j = 0; j < 3; j++) for (var i = 0; i < 3; i++) if (ws[i] > 0 && hs[j] > 0 && uw[i] > 0 && vh[j] > 0) { var kx = ws[i] / uw[i], ky = hs[j] / vh[j]; R.quad(this, fr, fr.cutX + us[i], fr.cutY + vs[j], uw[i], vh[j], (x + xs[i]) / kx, (y + ys[j]) / ky, a * kx, b * kx, c * ky, d * ky, e, f, al, bl); } }
function drawTile(R, a, b, c, d, e, f, al, bl) { var fr = this.displayFrame || this.frame; if (!fr || !fr.source || !fr.source.image) return; var tx = this.tileScaleX || 1, ty = this.tileScaleY || 1, fw = fr.cutWidth, fh = fr.cutHeight, x0 = -this.displayOriginX, y0 = -this.displayOriginY, w = this.width, h = this.height, px = ((this.tilePositionX % fw) + fw) % fw, py = ((this.tilePositionY % fh) + fh) % fh; a *= tx; b *= tx; c *= ty; d *= ty; x0 /= tx; y0 /= ty; w /= tx; h /= ty; if ((w / fw) * (h / fh) > 600) return;
  for (var y = -py; y < h; y += fh) for (var x = -px; x < w; x += fw) { var u = Math.max(0, -x), v = Math.max(0, -y); R.quad(this, fr, fr.cutX + u, fr.cutY + v, Math.min(fw, w - x) - u, Math.min(fh, h - y) - v, x0 + x + u, y0 + y + v, a, b, c, d, e, f, al, bl); } }
function drawText(R, a, b, c, d, e, f, al) { if (this._dirty) { this._dirty = false; var r = this._runs; this._nt = r.length ? N.mkText.apply(N, [this._font, this._px].concat(r)) : null; } if (!this._nt) return; R.count++; if (this._bg !== undefined && this._bg !== null) N.rect(-this.displayOriginX, -this.displayOriginY, this.width, this.height, a, b, c, d, e, f, this._bg, al, 0); var x = -this.displayOriginX, y = -this.displayOriginY; N.drawText(this._nt, a, b, c, d, a * x + c * y + e, b * x + d * y + f, al, tintOf(this) & 0xffffff); }
function drawBitmap(R, a, b, c, d, e, f, al, bl) { var D = this.fontData, fr = this.frame; if (!D || !fr.source || !fr.source.image) return; var k = this._fontSize / D.size, x = 0, y = 0, s = String(this._text), t = this._bounds || this.getTextBounds().local, ox = -this.displayOriginX, oy = -this.displayOriginY; void t;
  for (var i = 0; i < s.length; i++) { if (s[i] === '\n') { x = 0; y += D.lineHeight; continue; } var g = D.chars[s.charCodeAt(i)]; if (!g) continue; R.quad(this, fr, fr.cutX + g.x, fr.cutY + g.y, g.width, g.height, ox / k + x + g.xOffset, oy / k + y + g.yOffset, a * k, b * k, c * k, d * k, e, f, al, bl); x += g.xAdvance + (this._letterSpacing || 0); } }
function drawGraphics(R, a, b, c, d, e, f, al, bl) { var B = this.commandBuffer, col = 0, ca = 1, lw = 1, lc = 0, la = 1, P = [], i = 0; for (; i < B.length; i++) switch (B[i]) {
  case CMD.FILL_STYLE: col = B[++i]; ca = B[++i]; break; case CMD.LINE_STYLE: lw = B[++i]; lc = B[++i]; la = B[++i]; break;
  case CMD.FILL_RECT: N.rect(B[i + 1], B[i + 2], B[i + 3], B[i + 4], a, b, c, d, e, f, col, al * ca, bl); i += 4; break;
  case CMD.BEGIN_PATH: P = []; break; case CMD.CLOSE_PATH: if (P.length) P.push(P[0], P[1]); break; case CMD.MOVE_TO: case CMD.LINE_TO: P.push(B[++i], B[++i]); break;
  case CMD.ARC: { var x = B[i + 1], y = B[i + 2], r = B[i + 3], s = B[i + 4], E = B[i + 5]; for (var q = 0; q <= 16; q++) P.push(x + Math.cos(s + (E - s) * q / 16) * r, y + Math.sin(s + (E - s) * q / 16) * r); i += 7; break; }
  case CMD.FILL_PATH: for (var j = 2; j + 3 < P.length; j += 2) N.tri(a * P[0] + c * P[1] + e, b * P[0] + d * P[1] + f, a * P[j] + c * P[j + 1] + e, b * P[j] + d * P[j + 1] + f, a * P[j + 2] + c * P[j + 3] + e, b * P[j + 2] + d * P[j + 3] + f, col, al * ca); break;
  case CMD.STROKE_PATH: for (var k = 0; k + 3 < P.length; k += 2) line(P[k], P[k + 1], P[k + 2], P[k + 3], lw, a, b, c, d, e, f, lc, al * la); break;
  case CMD.FILL_TRIANGLE: N.tri(a * B[i + 1] + c * B[i + 2] + e, b * B[i + 1] + d * B[i + 2] + f, a * B[i + 3] + c * B[i + 4] + e, b * B[i + 3] + d * B[i + 4] + f, a * B[i + 5] + c * B[i + 6] + e, b * B[i + 5] + d * B[i + 6] + f, col, al * ca); i += 6; break; case CMD.STROKE_TRIANGLE: i += 6; break; default: break; } }
MiyooRenderer.draws = { drawImage: drawImage, drawContainer: drawContainer, drawRect: drawRect, drawPoly: drawPoly, drawLine: drawLine, drawNine: drawNine, drawTile: drawTile, drawText: drawText, drawBitmap: drawBitmap, drawGraphics: drawGraphics };
module.exports = MiyooRenderer;
