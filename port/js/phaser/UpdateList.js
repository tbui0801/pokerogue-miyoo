// Phaser's UpdateList with sets beside its arrays: adding or removing an object no longer searches the whole list.
// Same order of updates, same rules (no duplicates; removing and adding again in one frame moves an object to the end).
var Class = require('../utils/Class'), EventEmitter = require('eventemitter3'), PluginCache = require('../plugins/PluginCache'), SceneEvents = require('../scene/events'), Events = require('../structs/events');
var UpdateList = new Class({ Extends: EventEmitter,
  initialize: function UpdateList(scene) { EventEmitter.call(this); this.clear(); this.checkQueue = true; this.scene = scene; this.systems = scene.sys; scene.sys.events.once(SceneEvents.BOOT, this.boot, this); scene.sys.events.on(SceneEvents.START, this.start, this); },
  clear: function () { this._active = []; this.on_ = new Set(); this.pending_ = new Set(); this.destroy_ = new Set(); },
  boot: function () { this.systems.events.once(SceneEvents.DESTROY, this.destroy, this); },
  start: function () { var e = this.systems.events; e.on(SceneEvents.PRE_UPDATE, this.update, this); e.on(SceneEvents.UPDATE, this.sceneUpdate, this); e.once(SceneEvents.SHUTDOWN, this.shutdown, this); },
  isActive: function (o) { return this.on_.has(o); }, isPending: function (o) { return this.pending_.has(o); }, isDestroying: function (o) { return this.destroy_.has(o); },
  add: function (o) { if (!(this.on_.has(o) && !this.destroy_.has(o))) this.pending_.add(o); return o; },
  remove: function (o) { if (!this.pending_.delete(o) && this.on_.has(o)) this.destroy_.add(o); return o; },
  removeAll: function () { for (var i = this._active.length; i--;) this.destroy_.add(this._active[i]); return this; },
  update: function () { var a = this._active, on = this.on_, d = this.destroy_, p = this.pending_, self = this;
    if (d.size) { var n = 0; for (var i = 0; i < a.length; i++) if (!d.has(a[i])) a[n++] = a[i]; a.length = n; this.destroy_ = new Set(); d.forEach(function (o) { if (on.delete(o)) self.emit(Events.PROCESS_QUEUE_REMOVE, o); }); }
    if (p.size) { this.pending_ = new Set(); p.forEach(function (o) { if (!on.has(o)) { on.add(o); a.push(o); self.emit(Events.PROCESS_QUEUE_ADD, o); } }); }
    return a; },
  getActive: function () { return this._active; }, length: { get: function () { return this._active.length; } },
  sceneUpdate: function (time, delta) { var l = this._active, n = l.length; for (var i = 0; i < n; i++) { var o = l[i]; if (o.active) o.preUpdate(time, delta); } },
  shutdown: function () { var a = this._active.slice().reverse().concat(Array.from(this.pending_).reverse(), Array.from(this.destroy_).reverse()); a.forEach(function (o) { if (o && typeof o.destroy === 'function') o.destroy(true); }); this.clear(); this.removeAllListeners();
    var e = this.systems.events; e.off(SceneEvents.PRE_UPDATE, this.update, this); e.off(SceneEvents.UPDATE, this.sceneUpdate, this); e.off(SceneEvents.SHUTDOWN, this.shutdown, this); },
  destroy: function () { this.shutdown(); this.systems.events.off(SceneEvents.START, this.start, this); this.scene = null; this.systems = null; } });
PluginCache.register('UpdateList', UpdateList, 'updateList'); module.exports = UpdateList;
