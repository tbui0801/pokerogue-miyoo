// Phaser.Textures.Frame, small: a sprite sheet here is hundreds of these per Pokemon.
var Class = require('../utils/Class'), Clamp = require('../math/Clamp');
var Frame = new Class({
  initialize: function Frame(texture, name, sourceIndex, x, y, width, height) {
    this.texture = texture; this.name = name; this.sourceIndex = sourceIndex; this.source = texture.source[sourceIndex];
    this.x = 0; this.y = 0; this.trimmed = false; this.scale9 = null; this.setSize(width, height, x, y);
  },
  setSize: function (w, h, x, y) { this.cutX = x || 0; this.cutY = y || 0; this.cutWidth = w; this.cutHeight = h; this.width = w; this.height = h; this.realWidth = w; this.realHeight = h; return this; },
  setCutPosition: function (x, y) { this.cutX = x || 0; this.cutY = y || 0; return this; },
  setCutSize: function (w, h) { this.cutWidth = w; this.cutHeight = h; return this; },
  setTrim: function (aw, ah, dx, dy, dw, dh) { this.trimmed = true; this.realWidth = aw; this.realHeight = ah; this.x = dx; this.y = dy; this.width = dw; this.height = dh; return this; },
  setScale9: function (x, y, w, h) { this.scale9 = { x: x, y: y, w: w, h: h }; return this; },
  setCropUVs: function (crop, x, y, width, height, flipX, flipY) {
    var cx = this.cutX, cy = this.cutY, cw = this.cutWidth, ch = this.cutHeight;
    x = Clamp(x, 0, this.realWidth); y = Clamp(y, 0, this.realHeight); width = Clamp(width, 0, this.realWidth - x); height = Clamp(height, 0, this.realHeight - y);
    var ox = cx + x, oy = cy + y, ow = width, oh = height;
    if (this.trimmed) {
      var sx = this.x, sy = this.y, sr = sx + this.width, sb = sy + this.height, r = x + width, b = y + height;
      if (!(sr < x || sb < y || sx > r || sy > b)) {
        var ix = Math.max(sx, x), iy = Math.max(sy, y), iw = Math.min(sr, r) - ix, ih = Math.min(sb, b) - iy; ow = iw; oh = ih;
        ox = flipX ? cx + (cw - (ix - sx) - iw) : cx + (ix - sx); oy = flipY ? cy + (ch - (iy - sy) - ih) : cy + (iy - sy); x = ix; y = iy; width = iw; height = ih;
      } else { ox = oy = ow = oh = 0; }
    } else { if (flipX) ox = cx + (cw - x - width); if (flipY) oy = cy + (ch - y - height); }
    crop.x = x; crop.y = y; crop.cx = ox; crop.cy = oy; crop.cw = ow; crop.ch = oh; crop.width = width; crop.height = height; crop.flipX = flipX; crop.flipY = flipY; return crop;
  },
  updateCropUVs: function (c, fx, fy) { return this.setCropUVs(c, c.x, c.y, c.width, c.height, fx, fy); },
  setUVs: function () { return this; }, updateUVs: function () { return this; }, updateUVsInverted: function () { return this; },
  clone: function () { var f = Object.create(Frame.prototype); return Object.assign(f, this); },
  destroy: function () { this.texture = null; this.source = null; },
  halfWidth: { get: function () { return this.trimmed ? this.width / 2 : Math.floor(this.width / 2); } }, halfHeight: { get: function () { return this.trimmed ? this.height / 2 : Math.floor(this.height / 2); } },
  centerX: { get: function () { return Math.floor(this.width / 2); } }, centerY: { get: function () { return Math.floor(this.height / 2); } },
  customPivot: { get: function () { return false; } }, pivotX: { get: function () { return 0; } }, pivotY: { get: function () { return 0; } }, rotated: { get: function () { return false; } },
  autoRound: { get: function () { return -1; } }, glTexture: { get: function () { return null; } }, is3Slice: { get: function () { return !!this.scale9 && this.scale9.y === 0 && this.scale9.h === this.height; } },
  radius: { get: function () { return 0.5 * Math.sqrt(this.cutWidth * this.cutWidth + this.cutHeight * this.cutHeight); } },
  customData: { get: function () { return {}; } }, canvasData: { get: function () { return { x: this.cutX, y: this.cutY, width: this.cutWidth, height: this.cutHeight }; } },
  data: { get: function () { return { trim: this.trimmed, cut: { x: this.cutX, y: this.cutY, w: this.cutWidth, h: this.cutHeight, r: this.cutX + this.cutWidth, b: this.cutY + this.cutHeight }, sourceSize: { w: this.realWidth, h: this.realHeight }, spriteSourceSize: { x: this.x, y: this.y, w: this.width, h: this.height }, scale9Borders: this.scale9 }; } }
});
module.exports = Frame;
