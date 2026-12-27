// Loads by reference: a texture is a header until it is drawn, a sound is a path until it is played.
var Class = require('../utils/Class'), EventEmitter = require('eventemitter3'), Events = require('./events'), PluginCache = require('../plugins/PluginCache'), N = globalThis.N;
var strip = function (u) { return String(u).replace(/\?.*$/, '').replace(/^\.?\//, '').replace(/\/\/+/g, '/'); };
var scratch = new Float64Array(8);
function bmfont(xml) { var A = function (s) { var o = {}; s.replace(/(\w+)="([^"]*)"/g, function (_, k, v) { o[k] = v; }); return o; }, i = A(/<info[^>]*>/.exec(xml)[0]), c = A(/<common[^>]*>/.exec(xml)[0]), d = { font: i.face, size: +i.size, lineHeight: +c.lineHeight, retroFont: false, chars: {} };
  (xml.match(/<char\s[^>]*>/g) || []).forEach(function (s) { var g = A(s), w = +g.width, h = +g.height; d.chars[g.id] = { x: +g.x, y: +g.y, width: w, height: h, centerX: Math.floor(w / 2), centerY: Math.floor(h / 2), xOffset: +g.xoffset, yOffset: +g.yoffset, xAdvance: +g.xadvance, data: {}, kerning: {}, u0: 0, v0: 0, u1: 0, v1: 0 }; }); return d; }
var L = new Class({ Extends: EventEmitter,
  initialize: function LoaderPlugin(scene) { EventEmitter.call(this); this.scene = scene; this.systems = scene.sys; this.textureManager = scene.sys.textures; this.cacheManager = scene.sys.cache; this.list = new Set(); this.active = false; this.totalToLoad = 0; this.progress = 0; this.path = ''; this.baseURL = ''; scene.sys.events.once('boot', this.pluginStart, this); scene.sys.events.on('start', this.pluginStart, this); },
  pluginStart: function () { var e = this.systems.events; e.off('update', this.update, this); e.on('update', this.update, this); }, setBaseURL: function () { return this; }, setPath: function () { return this; }, setPrefix: function () { return this; }, setCORS: function () { return this; }, isLoading: function () { return this.active; }, isReady: function () { return !this.active; }, reset: function () { this.list.clear(); this.active = false; },
  addFile: function (f) { (Array.isArray(f) ? f : [f]).forEach(function (x) { this.list.add(x); this.totalToLoad++; this.emit('addfile', x.key, x.type, this, x); }, this); return this; },
  q: function (type, key, url, extra) { this.addFile({ type: type, key: key, url: strip(url), src: url, x: extra, data: null, loader: this }); return this; },
  image: function (k, u) { return this.q('image', k, u); }, atlas: function (k, t, a) { return this.q('atlasjson', k, t, strip(a)); }, spritesheet: function (k, u, c) { return this.q('spritesheet', k, u, c); }, audio: function (k, u) { return this.q('audio', k, Array.isArray(u) ? u[0] : u); }, binary: function (k, u) { return this.q('binary', k, u); }, json: function (k, u) { return this.q('json', k, u); }, bitmapFont: function (k, t, f) { return this.q('bitmapfont', k, t, strip(f)); }, video: function (k, u) { return this.q('video', k, u); }, text: function (k, u) { return this.q('text', k, u); },
  addPack: function (p) { var n = 0, self = this; Object.keys(p.payload || p).forEach(function (k) { ((p.payload || p)[k].files || []).forEach(function (f) { if (self[f.type]) { self[f.type](f.key, f.url); n++; } }); }); return n > 0; },
  start: function () { if (this.active) return; this.active = true; this.progress = 0; this.totalToLoad = this.list.size; this.done = 0; this.emit(Events.START, this); if (!this.list.size) this.finish(); },
  update: function () { if (!this.active) return; var t = N.now(), it = this.list.values(), n; while (!(n = it.next()).done) { this.one(n.value); if (N.now() - t > 12) break; } if (!this.list.size) this.finish(); },
  one: function (f) { this.list.delete(f); var ok = false; try { ok = this.load(f); } catch (e) { console.error('load', f.key, e); } this.done++; this.progress = this.done / Math.max(this.totalToLoad, 1); if (!ok) { this.emit(Events.FILE_LOAD_ERROR, f); this.emit(Events.PROGRESS, this.progress); return; } this.emit(Events.FILE_LOAD, f); this.emit(Events.PROGRESS, this.progress); this.emit(Events.FILE_COMPLETE, f.key, f.type, f.data); this.emit('filecomplete-' + f.type + '-' + f.key, f.key, f.type, f.data); },
  finish: function () { this.active = false; this.emit(Events.POST_PROCESS, this); this.emit(Events.COMPLETE, this, this.done, 0); },
  load: function (f) { f.url = strip(f.url); var T = this.textureManager, C = this.cacheManager, i, t;
    switch (f.type) {
      case 'image': case 'atlasjson': case 'spritesheet': case 'bitmapfont': if (T.exists(f.key)) return true; i = N.tex(f.url); if (!i) return false; f.data = i; t = T.create(f.key, i, i.width, i.height); if (!t) return false; t.add('__BASE', 0, 0, 0, i.width, i.height);
        if (f.type === 'atlasjson') { t.atlas = N.atlas(f.x); if (!t.atlas) { T.remove(f.key); return false; } t.frameTotal = t.atlas.count + 1; t.firstFrame = N.atlasName(t.atlas, 0); t.get(t.firstFrame); }
        else if (f.type === 'spritesheet') { var w = f.x.frameWidth, h = f.x.frameHeight || w, k = 0; for (var y = 0; y + h <= i.height; y += h) for (var x = 0; x + w <= i.width; x += w) t.add(k++, 0, x, y, w, h); }
        else if (f.type === 'bitmapfont') { var d = bmfont(N.text(f.x)); t.firstFrame = '__BASE'; C.bitmapFont.add(f.key, { data: d, texture: f.key, frame: null }); }
        T.emit('addtexture', f.key, t); T.emit('addtexture-' + f.key, t); return true;
      case 'audio': if (!N.has(f.url)) return false; C.audio.add(f.key, { path: f.url }); return true;
      case 'json': f.data = N.json(f.url); if (f.data === undefined) return false; C.json.add(f.key, f.data); return true;
      case 'text': f.data = N.text(f.url); C.text.add(f.key, f.data); return f.data !== null; case 'video': C.video.add(f.key, {}); return true; default: return false; } },
  removeAllListenersOnly: function () {}, shutdown: function () { this.reset(); }, destroy: function () { this.reset(); this.removeAllListeners(); } });
L.patchTexture = function (Texture) { // atlas frames are made when first asked for
  var P = Texture.prototype, has = P.has, get = P.get, names = P.getFrameNames, des = P.destroy;
  P.has = function (n) { return has.call(this, n) || (!!this.atlas && n !== undefined && n !== null && N.atlasFind(this.atlas, String(n)) >= 0); };
  P.get = function (n) { if (this.atlas) { if (!n) n = this.firstFrame; if (!this.frames[n]) { var i = N.atlasFind(this.atlas, String(n), scratch); if (i >= 0) { var s = scratch, x = s[0], y = s[1], w = s[2], h = s[3], a = s[4], b = s[5], c = s[6], d = s[7], c0 = this.frameTotal, ff = this.firstFrame; P.addRaw.call(this, n, x, y, w, h, a, b, c, d); this.frameTotal = c0; this.firstFrame = ff; } } } return get.call(this, n); };
  P.addRaw = function (n, x, y, w, h, a, b, c, d) { var f = new Frame(this, n, 0, x, y, w, h); if (a || b || c !== w || d !== h) f.setTrim(c, d, a, b, w, h); this.frames[n] = f; };
  P.getFrameNames = function (b) { if (!this.atlas) return names.call(this, b); var o = b ? ['__BASE'] : []; for (var i = 0; i < this.atlas.count; i++) o.push(N.atlasName(this.atlas, i)); return o; };
  P.destroy = function () { this.atlas = null; des.call(this); }; };
var Frame = require('../textures/Frame');
PluginCache.register('Loader', L, 'load'); module.exports = L;
