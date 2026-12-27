// The small part of a browser the game touches outside Phaser.
const g = globalThis;
g.window = g; g.self = g;
// i18next's own path costs 0.3 ms (4 ms on the device) for each text, and thousands are read at start. Direct route for
// "namespace:a.b" keys whose text is plain, or has only {{name}} variables given as strings or numbers; the rest goes to i18next
const special = new Set(["count", "context", "ordinal", "lng", "lngs", "ns", "fallbackLng", "defaultValue", "returnObjects", "returnDetails", "joinArrays", "postProcess", "interpolation", "replace", "keySeparator", "nsSeparator", "capitalize", "nest", "skipInterpolation", "ignoreJSONStructure"]);
g.__fastT = i => { const t = i.t.bind(i); if (g.__TEST) g.__i18n = [i, t]; return (k, o, ...r) => {
  if (r.length === 0 && typeof k === "string" && (o === undefined || (typeof o === "object" && o))) { const c = k.indexOf(":"); if (c > 0) { let v = i.store?.data?.[i.resolvedLanguage]?.[k.slice(0, c)]; const p = k.slice(c + 1);
    if (v && p) { if (p.indexOf(".") < 0) v = Object.hasOwn(v, p) ? v[p] : undefined; else for (const x of p.split(".")) { v = v && typeof v === "object" && Object.hasOwn(v, x) ? v[x] : undefined; if (v === undefined) break; }
      if (typeof v === "string" && v && v.indexOf("$t(") < 0) { const open = v.indexOf("{{") >= 0; if (!open && o === undefined) return v; let ok = i.resolvedLanguage === "en";
        if (ok) for (const n in o) { const x = o[n], y = typeof x; if (special.has(n) || n.startsWith("defaultValue") || !(y === "number" || (y === "string" && x.indexOf("{{") < 0 && x.indexOf("$") < 0))) { ok = false; break; } }
        // "{{name}}'s" is left to the game's grammar step
        if (ok && !/['’]s/i.test(v)) { if (!open) return v; const s = v.replace(/\{\{(\w+)\}\}/g, (m, n) => (o && Object.hasOwn(o, n) ? o[n] : m)); if (s.indexOf("{{") < 0) return s; } } } } }
  return t(k, o, ...r); }; };
// JSON.parse with a reviver calls it for each of the save's 60 000 values; the game's one only acts on these keys
g.__parseSave = (s, f) => { const walk = o => { if (Array.isArray(o)) { for (const x of o) if (x && typeof x === "object") walk(x); return; } for (const k in o) { const v = o[k]; if (v && typeof v === "object") walk(v); if (k === "gameStats" || k === "eggs" || k === "ribbons" || k.endsWith("Attr")) o[k] = f(k, v); } }; const r = JSON.parse(s); walk(r); return r; };
// the same without a callback for every value of the save: only big integers need one
g.__saveJson = (d, max) => { const P = BigInt.prototype; Object.defineProperty(P, "toJSON", { configurable: true, value() { const v = P.valueOf.call(this); return v <= max ? Number(v) : v.toString(); } }); try { return JSON.stringify(d); } finally { delete P.toJSON; } };
g.location = { href: "http://localhost/", search: "", hostname: "localhost", origin: "http://localhost", protocol: "http:", reload() { N.quit(3); } /* starts the program again */ };
const store = new Map();
g.localStorage ??= {
  getItem: k => store.get(String(k)) ?? null, setItem: (k, v) => void store.set(String(k), String(v)),
  removeItem: k => void store.delete(String(k)), clear: () => store.clear(), key: i => [...store.keys()][i] ?? null,
  get length() { return store.size; },
};
g.navigator = { language: "en", languages: ["en"], userAgent: "miyoo", getGamepads: () => [], onLine: false };
const el = () => ({ style: {}, classList: { add() {}, remove() {}, toggle() {}, contains: () => false }, dataset: {}, children: [],
  appendChild() {}, removeChild() {}, remove() {}, setAttribute() {}, getAttribute: () => null, addEventListener() {}, removeEventListener() {},
  querySelector: () => null, querySelectorAll: () => [], getContext: () => null, focus() {}, blur() {}, click() {} });
g.document ??= { ...el(), createElement: el, getElementById: () => null, getElementsByTagName: () => [], body: el(), documentElement: el(), head: el(),
  cookie: "", title: "", hidden: false, visibilityState: "visible", fonts: { add() {}, load: async () => [] } };
g.addEventListener ??= () => {}; g.removeEventListener ??= () => {}; g.dispatchEvent ??= () => true;
g.matchMedia = () => ({ matches: false, addEventListener() {}, removeEventListener() {} });
g.FontFace = class { constructor() {} async load() { return this; } };
g.Event ??= class Event { constructor(type, i) { this.type = type; Object.assign(this, i); } };
g.CustomEvent ??= class extends g.Event {};
g.EventTarget ??= class EventTarget {
  #l = new Map();
  addEventListener(t, f) { let s = this.#l.get(t); if (!s) this.#l.set(t, (s = new Set())); s.add(f); }
  removeEventListener(t, f) { this.#l.get(t)?.delete(f); }
  dispatchEvent(e) { e.target = this; for (const f of [...(this.#l.get(e.type) ?? [])]) (f.handleEvent ? f.handleEvent(e) : f(e)); return true; }
};
class Hdr { constructor(i) { this.m = new Map(Object.entries(i ?? {})); } get(k) { return this.m.get(k) ?? null; } set(k, v) { this.m.set(k, v); } }
g.Headers ??= Hdr;
g.AbortController ??= class { signal = { addEventListener() {}, aborted: false }; abort() {} };
g.URLSearchParams ??= class { constructor() {} get() { return null; } has() { return false; } toString() { return ""; } };
g.__readFile ??= p => N.text(p);
g.fetch = async url => {
  const p = String(url).replace(/^https?:\/\/localhost/, "").replace(/\?.*$/, "").replace(/^\.?\//, "");
  const t = g.__readFile(p);
  return { ok: t != null, status: t != null ? 200 : 404, headers: new Hdr(), text: async () => t ?? "", json: async () => { const j = JSON.parse(t); if (p.startsWith("battle-anims/")) [].concat(j).forEach((c, i) => Object.defineProperty(c, "__src", { value: Array.isArray(j) ? [p, i] : [p] })); return j; } };
};
// English-only Intl: what i18next, the game's number formatting and its grammar helpers need.
const group = s => s.replace(/\B(?=(\d{3})+(?!\d))/g, ",");
function fmtNum(v, o = {}) {
  v = Number(v); let suf = "";
  if (o.notation === "compact") for (const [n, s] of [[1e12, "T"], [1e9, "B"], [1e6, "M"], [1e3, "K"]]) if (Math.abs(v) >= n) { v /= n; suf = s; break; }
  if (o.style === "percent") { v *= 100; suf = "%"; }
  const max = o.maximumFractionDigits ?? Math.max(o.minimumFractionDigits ?? 0, suf ? 0 : 3), min = o.minimumFractionDigits ?? 0;
  let [i, f = ""] = Math.abs(v).toFixed(max).split(".");
  while (f.length > min && f.endsWith("0")) f = f.slice(0, -1);
  return (v < 0 ? "-" : "") + (o.useGrouping === false ? i : group(i)) + (f ? "." + f : "") + suf;
}
class NumberFormat { constructor(l, o) { this.o = o; } format = v => fmtNum(v, this.o); resolvedOptions() { return { locale: "en" }; } static supportedLocalesOf() { return ["en"]; } }
class PluralRules { constructor(l, o) { this.ord = o?.type === "ordinal"; }
  select(n) { if (!this.ord) return n === 1 ? "one" : "other"; const a = n % 10, b = n % 100;
    return a === 1 && b !== 11 ? "one" : a === 2 && b !== 12 ? "two" : a === 3 && b !== 13 ? "few" : "other"; }
  resolvedOptions() { return { locale: "en", pluralCategories: this.ord ? ["one", "two", "few", "other"] : ["one", "other"] }; } }
class DateTimeFormat { constructor(l, o) { this.o = o; } format = d => { d = new Date(d ?? Date.now()); return `${d.getMonth() + 1}/${d.getDate()}/${d.getFullYear()}`; }; resolvedOptions() { return { locale: "en", timeZone: "UTC" }; } }
class ListFormat { constructor(l, o) { this.w = o?.type === "disjunction" ? "or" : "and"; }
  format(x) { const a = [...x]; return a.length < 2 ? a.join("") : a.length === 2 ? a.join(` ${this.w} `) : a.slice(0, -1).join(", ") + `, ${this.w} ` + a.at(-1); } }
class Collator { compare = (a, b) => (a < b ? -1 : a > b ? 1 : 0); }
class RelativeTimeFormat { format(v, u) { return v + " " + u; } }
class Locale { constructor(t) { this.baseName = t; this.language = String(t).split("-")[0]; } toString() { return this.baseName; } }
g.Intl ??= { NumberFormat, PluralRules, DateTimeFormat, ListFormat, Collator, RelativeTimeFormat, Locale, getCanonicalLocales: l => [].concat(l ?? []) };
Number.prototype.toLocaleString = function (l, o) { return fmtNum(this, o); };

// decoded battle animations are big (hundreds of objects a move): keep the last few, read the others again when used
const lru = new Map();
g.__lazyFrames = (o, source, frames, convert) => {
  const src = source.__src; if (!src) { o.frames = convert(frames); return; }
  Object.defineProperty(o, "frames", { configurable: true, enumerable: true, set(v) { Object.defineProperty(o, "frames", { value: v, writable: true, configurable: true, enumerable: true }); },
    get() { let f = lru.get(o); if (f) { if (g.__lastAnim !== o) { lru.delete(o); lru.set(o, f); g.__lastAnim = o; } return f; } let j = N.json(src[0]); if (src.length > 1) j = j[src[1]]; f = convert(j.frames); lru.set(o, f); g.__lastAnim = o; if (lru.size > 6) lru.delete(lru.keys().next().value); return f; } });
};
