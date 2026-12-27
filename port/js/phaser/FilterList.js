function F(o) { this.active = true; this.colorMatrix = { negative: function () {}, set: function () {}, reset: function () {} }; Object.assign(this, o); }
F.prototype.setActive = function (v) { this.active = v; return this; }; F.prototype.destroy = function () { this.active = false; this.mask = null; };
function FilterList(camera) { this.camera = camera; this.list = []; }
FilterList.prototype = { constructor: FilterList, clear: function () { this.list.length = 0; return this; }, add: function (f) { this.list.push(f); return f; }, remove: function (f) { var i = this.list.indexOf(f); if (i >= 0) this.list.splice(i, 1); return this; }, getActive: function () { return this.list.filter(function (f) { return f.active; }); },
  addMask: function (m, invert) { return this.add(new F({ mask: m, maskGameObject: m, invert: !!invert, needsUpdate: false, autoUpdate: false })); }, addColorMatrix: function () { return this.add(new F({ invertScreen: true })); }, destroy: function () { this.clear(); } };
module.exports = FilterList;
