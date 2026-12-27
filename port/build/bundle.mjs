// Bundles PokeRogue + our Phaser replacement into one script for QuickJS.
// usage: node bundle.mjs <entry> <out> [stub|lite]
import { createRequire } from "node:module";
import path from "node:path";
import { pathToFileURL, fileURLToPath } from "node:url";
const here = path.dirname(fileURLToPath(import.meta.url));
const root = path.resolve(here, "../..");
const game = path.join(root, "upstream/pokerogue");
const req = createRequire(path.join(game, "package.json"));
process.chdir(game);
const vite = await import(pathToFileURL(path.join(game, "node_modules/vite/dist/node/index.js")).href);
const { default: inlineEnum } = await import(pathToFileURL(req.resolve("unplugin-inline-enum/vite")).href);
const { LocaleNamespace } = await import(pathToFileURL(path.join(game, "plugins/vite/namespaces-i18n-plugin.ts")).href);
const [entry, out, kind = "stub"] = process.argv.slice(2);
const lite = kind === "lite", phs = path.join(game, "node_modules/phaser/src"), J = path.join(root, "port/js/phaser");
const fs = await import("node:fs"); const { default: textPatch } = await import(pathToFileURL(path.join(J, "textpatch.mjs")).href);
const real = fs.realpathSync(phs);
const swap = { "gameobjects/UpdateList.js": "UpdateList.js", "textures/Frame.js": "Frame.js", "gameobjects/components/Filters.js": "Filters.js", "gameobjects/components/FilterList.js": "FilterList.js", "core/CreateRenderer.js": "CreateRenderer.js", "core/MiyooRenderer.js": "MiyooRenderer.js", "gameobjects/text/MiyooText.js": "MiyooText.js", "loader/LoaderPlugin.js": "MiyooLoader.js" };
const code = { "sound/SoundManagerCreator.js": "module.exports = Object.assign(require('./MiyooSound'), require('./MiyooSound').Create);", "core/DebugHeader.js": "module.exports = function () {};", "dom/CreateDOMContainer.js": "module.exports = function () {};", "polyfills/requestVideoFrame.js": "" };
const phaserPlugin = { name: "phaser-miyoo", enforce: "pre",
  resolveId(id, from) { if (id.startsWith("@ph/")) { let f = path.join(real, id.slice(4)); if (!/\.js$/.test(f)) f = fs.existsSync(f + ".js") || swap[id.slice(4) + ".js"] ? f + ".js" : path.join(f, "index.js"); return f; } if (from && from.startsWith(real) && /Miyoo\w+$/.test(id)) return path.join(path.dirname(from), id + ".js"); },
  load(id) { id = id.split("?")[0]; if (!id.startsWith(real)) return; const r = path.relative(real, id); let s = r in code ? code[r] : r === "sound/MiyooSound.js" ? fs.readFileSync(path.join(J, "MiyooSound.js"), "utf8") : swap[r] ? fs.readFileSync(path.join(J, swap[r]), "utf8") : fs.readFileSync(id, "utf8"); if (r === "gameobjects/text/Text.js") s = textPatch(s);
    if (r === "gameobjects/tilesprite/TileSprite.js") s = s.replace("var isCanvas = renderer && !renderer.gl;", "var isCanvas = false;");
    if (r === "animations/AnimationManager.js") { const o = s; s = s.replace("this.emit(Events.REMOVE_ANIMATION, key, anim);", "if (anim) { this.off(Events.PAUSE_ALL, anim.pause, anim); this.off(Events.RESUME_ALL, anim.resume, anim); } this.emit(Events.REMOVE_ANIMATION, key, anim);"); if (s === o) throw new Error("AnimationManager.remove changed"); }
    if (r === "input/InputPlugin.js") { const o = s; s = s.replace("this._list = current.concat(insertList.splice(0));", "this._list = current.concat(insertList.splice(0)).filter(function (g) { return g.scene; });"); if (s === o) throw new Error("InputPlugin.preUpdate changed"); }
    if (r === "gameobjects/text/TextStyle.js") { const o = s, a = s.indexOf("        for (var key in propertyMap)\n        {\n            var value = (setDefaults)"), b = s.indexOf("        //  Allow for 'font' override"); if (a < 0 || b < a) throw new Error("TextStyle.setStyle changed");
      // only the settings that were given are looked up, not all 26
      s = s.slice(0, a) + `        if (setDefaults) { for (var d = 0; d < KEYS.length; d++) { this[KEYS[d]] = DEFAULTS[d]; } }
        for (var given in style) { var L = GIVEN[given]; if (!L || !style.hasOwnProperty(given)) { continue; }
            for (var q = 0; q < L.length; q++) { var key = L[q], value = this[key];
                if (key === 'wordWrapCallback' || key === 'wordWrapCallbackScope') { this[key] = GetValue(style, propertyMap[key][0], value); }
                else if (key === 'fontSize' && typeof style.fontSize === 'number') { this[key] = style.fontSize.toString() + 'px'; }
                else { this[key] = GetAdvancedValue(style, propertyMap[key][0], value); } } }

` + s.slice(b); s = s.replace("var TextStyle = new Class({", `var KEYS = Object.keys(propertyMap), DEFAULTS = KEYS.map(function (k) { return propertyMap[k][1]; }), GIVEN = {};
KEYS.forEach(function (k) { var n = propertyMap[k][0], r = n.split('.')[0]; (GIVEN[r] = GIVEN[r] || []).push(k); if (r !== n) { GIVEN[n] = [k]; } });
var TextStyle = new Class({`); if (!s.includes("var KEYS")) throw new Error("TextStyle changed"); }
    if (/NineSlice/.test(r)) s = s.replace(/typeof WEBGL_RENDERER/g, "true");
    return { code: s.replace(/typeof (WEBGL_RENDERER|CANVAS_RENDERER|WEBGL_DEBUG|EXPERIMENTAL|PLUGIN_\w+)/g, "false").replace(/typeof FEATURE_SOUND/g, "true"), map: null }; } };
// the enum pass costs 16 s a build and depends only on the file's text (upstream is not edited): keep its results
const { createHash } = await import("node:crypto"); const cdir = path.join(root, "port/out/enum-cache"); fs.mkdirSync(cdir, { recursive: true });
const cached = p => [p].flat().map(q => { const t = q.transform; if (!t) return q; const fn = t.handler ?? t; const h = function (code, id, o) { const f = path.join(cdir, createHash("sha1").update(q.name + "\0" + id + "\0" + code).digest("hex")); if (fs.existsSync(f)) { const c = fs.readFileSync(f, "utf8"); return c ? { code: c, map: null } : null; }
  const done = r => { fs.writeFileSync(f, r == null ? "" : typeof r === "string" ? r : String(r.code ?? r)); return r == null ? r : { code: typeof r === "string" ? r : String(r.code ?? r), map: null }; }; const r = fn.call(this, code, id, o); return r?.then ? r.then(done) : done(r); }; return { ...q, transform: t.handler ? { ...t, handler: h } : h }; });
// small edits to the game's own files (upstream stays untouched); a missing anchor stops the build
const gamePatches = {
  // no DOM here: this line stopped the way back to the title
  "src/battle-scene.ts": [["          this.game.domContainer.innerHTML = \"\";\n", ""]],
  "src/i18n.ts": [["// #region Event Proxy\n", "i18next.t = (globalThis as any).__fastT(i18next);\n"]],
  // the filters: each dropdown option that was reset filtered and drew every species again, and each species read each dropdown again
  "src/ui/containers/filter-bar.ts": [["  getVals(col: DropDownColumn): any[] {\n    return this.getFilter(col).getVals();\n", "  /** answers already given, while a list is being filtered */\n  public kept: any[] | null = null;\n  getVals(col: DropDownColumn): any[] {\n    if (this.kept) return (this.kept[col] ??= this.getFilter(col).getVals());\n    return this.getFilter(col).getVals();\n"]],
  "src/ui/handlers/starter-select-ui-handler.ts": [
    ["  public resetFilters(): void {\n    this.filterBar.setValsToDefault();\n    this.resetCaughtDropdown();\n", "  private holdFilters = false;\n  public resetFilters(): void {\n    this.holdFilters = true;\n    this.filterBar.setValsToDefault();\n    this.resetCaughtDropdown();\n    this.holdFilters = false;\n"],
    ["  protected updateStarters(): void {\n", "  protected updateStarters(): void {\n    if (this.holdFilters) return;\n"],
    ["    for (let i = 0; i < 81; i++) {\n      const pos = calcStarterContainerPosition(i);\n      const starterContainer = new StarterContainer(speciesDataRegistry.getAllStarters()[i])", "    const starterIds = speciesDataRegistry.getAllStarters();\n    for (let i = 0; i < 81; i++) {\n      const pos = calcStarterContainerPosition(i);\n      const starterContainer = new StarterContainer(starterIds[i])"],
    ["    this.filterStarters();\n", "    this.filterBar.kept = [];\n    this.filterStarters();\n    this.filterBar.kept = null;\n"]],
  "src/ui/handlers/pokedex-ui-handler.ts": [
    ["  resetFilters(): void {\n    this.filterBar.setValsToDefault();\n    this.filterText.setValsToDefault();\n", "  private holdFilters = false;\n  resetFilters(): void {\n    this.holdFilters = true;\n    this.filterBar.setValsToDefault();\n    this.filterText.setValsToDefault();\n    this.holdFilters = false;\n"],
    ["  updateStarters = () => {\n", "  updateStarters = () => {\n    if (this.holdFilters) return;\n    this.filterBar.kept = [];\n"],
    ["    this.starterSelectScrollBar.setTotalRows(Math.max(Math.ceil(this.filteredPokemonData.length / 9), 1));\n    this.starterSelectScrollBar.setScrollCursor(0);\n", "    this.filterBar.kept = null;\n    this.starterSelectScrollBar.setTotalRows(Math.max(Math.ceil(this.filteredPokemonData.length / 9), 1));\n    this.starterSelectScrollBar.setScrollCursor(0);\n"]],
  "src/utils/data.ts": [["    return btoa(encodeURIComponent(data));\n", "    return (globalThis as any).N.saveEnc(data);\n"]],
  "src/system/game-data.ts": [["        JSON.stringify(systemData, (_k: any, v: any) =>\n          typeof v === \"bigint\" ? (v <= maxIntAttrValue ? Number(v) : v.toString()) : v,\n        ),\n", "        (globalThis as any).__saveJson(systemData, maxIntAttrValue),\n"], ["const parsedData = JSON.parse(dataStr, (k: string, v: any) => {\n      if (k === \"gameStats\") {", "const parsedData = (globalThis as any).__parseSave(dataStr, (k: string, v: any) => {\n      if (k === \"gameStats\") {"]],
  // a new text was laid out four times, once for each setting: once, at the end
  "src/ui/text.ts": [["  const ret = globalScene.add\n    .text(x, y, content, styleOptions)\n    .setScale(scale)\n    .setShadow(shadowXpos, shadowYpos, shadowColor);\n  const wordWrapWidth", "  (globalThis as any).__textHold = true;\n  const ret = globalScene.add\n    .text(x, y, content, styleOptions)\n    .setScale(scale)\n    .setShadow(shadowXpos, shadowYpos, shadowColor);\n  const wordWrapWidth"],
    ["    ret.setLineSpacing(scale * 30);\n  }\n\n  return ret;\n}\n\nexport function setTextStyle(", "    ret.setLineSpacing(scale * 30);\n  }\n  (globalThis as any).__textHold = false;\n  ret.updateText();\n\n  return ret;\n}\n\nexport function setTextStyle("]],
  // opened from Onion's Game Switcher: straight back into the last run
  "src/phases/title-phase.ts": [["  private async showOptions(lastSessionSlot: number): Promise<void> {\n", "  private async showOptions(lastSessionSlot: number): Promise<void> {\n    if ((globalThis as any).__RESUME) {\n      (globalThis as any).__RESUME = false;\n      if (lastSessionSlot > NO_SAVE_SLOT) return this.loadSaveSlot(lastSessionSlot);\n    }\n"]],
  "src/data/battle-anims.ts": [["frames.map(animFrames => {", "const convert = (frames: any[][]) => { frames.map(animFrames => {"], ["      this.frames = frames;\n", "      return frames; };\n      (globalThis as any).__lazyFrames(this, source, frames, convert);\n"]] };
const gamePlugin = { name: "game-patches", enforce: "pre", load(id) { const r = path.relative(game, id.split("?")[0]), l = gamePatches[r]; if (!l) return; let s = fs.readFileSync(path.join(game, r), "utf8"); for (const [a, b] of l) { if (s.split(a).length !== 2) throw new Error(r + ": anchor found " + (s.split(a).length - 1) + " times: " + a); s = s.replace(a, () => b); } return s; } };
const ph = path.join(root, "port/js", kind === "lite" ? "phaser" : "stub");
await vite.build({
  configFile: false, root: game, mode: "app", logLevel: "warn", publicDir: false,
  resolve: {
    tsconfigPaths: true,
    alias: [
      { find: /^@game\//, replacement: path.join(game, "src") + "/" },
      { find: /^phaser$/, replacement: path.join(ph, "phaser.js") },
      { find: /^phaser4-rex-plugins\/plugins\/roundrectangle$/, replacement: path.join(ph, kind === "lite" ? "rexround.js" : "rex.js") },
      { find: /^phaser4-rex-plugins\/.*/, replacement: path.join(ph, "rex.js") },
      { find: /^core-js\/.*/, replacement: path.join(root, "port/js/stub/empty.js") },
    ],
  },
  plugins: [...(lite ? [phaserPlugin, gamePlugin] : []), ...cached(inlineEnum({ scanDir: "src" })), LocaleNamespace()],
  build: {
    outDir: path.dirname(path.resolve(root, "port", out)), emptyOutDir: false, minify: false, target: "es2023", modulePreload: false,
    rolldownOptions: {
      input: path.resolve(root, "port", entry),
      treeshake: { manualPureFunctions: ["console.debug", "console.log"] },
      output: { format: "es", codeSplitting: false, keepNames: true, strictExecutionOrder: true, entryFileNames: path.basename(out) },
    },
  },
});
