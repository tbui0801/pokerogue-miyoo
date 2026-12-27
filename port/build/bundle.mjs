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
const swap = { "textures/Frame.js": "Frame.js", "gameobjects/components/Filters.js": "Filters.js", "gameobjects/components/FilterList.js": "FilterList.js", "core/CreateRenderer.js": "CreateRenderer.js", "core/MiyooRenderer.js": "MiyooRenderer.js", "gameobjects/text/MiyooText.js": "MiyooText.js", "loader/LoaderPlugin.js": "MiyooLoader.js" };
const code = { "sound/SoundManagerCreator.js": "module.exports = Object.assign(require('./MiyooSound'), require('./MiyooSound').Create);", "core/DebugHeader.js": "module.exports = function () {};", "dom/CreateDOMContainer.js": "module.exports = function () {};", "polyfills/requestVideoFrame.js": "" };
const phaserPlugin = { name: "phaser-miyoo", enforce: "pre",
  resolveId(id, from) { if (id.startsWith("@ph/")) { let f = path.join(real, id.slice(4)); if (!/\.js$/.test(f)) f = fs.existsSync(f + ".js") || swap[id.slice(4) + ".js"] ? f + ".js" : path.join(f, "index.js"); return f; } if (from && from.startsWith(real) && /Miyoo\w+$/.test(id)) return path.join(path.dirname(from), id + ".js"); },
  load(id) { id = id.split("?")[0]; if (!id.startsWith(real)) return; const r = path.relative(real, id); let s = r in code ? code[r] : r === "sound/MiyooSound.js" ? fs.readFileSync(path.join(J, "MiyooSound.js"), "utf8") : swap[r] ? fs.readFileSync(path.join(J, swap[r]), "utf8") : fs.readFileSync(id, "utf8"); if (r === "gameobjects/text/Text.js") s = textPatch(s);
    if (r === "gameobjects/tilesprite/TileSprite.js") s = s.replace("var isCanvas = renderer && !renderer.gl;", "var isCanvas = false;");
    if (r === "animations/AnimationManager.js") { const o = s; s = s.replace("this.emit(Events.REMOVE_ANIMATION, key, anim);", "if (anim) { this.off(Events.PAUSE_ALL, anim.pause, anim); this.off(Events.RESUME_ALL, anim.resume, anim); } this.emit(Events.REMOVE_ANIMATION, key, anim);"); if (s === o) throw new Error("AnimationManager.remove changed"); }
    if (r === "input/InputPlugin.js") { const o = s; s = s.replace("this._list = current.concat(insertList.splice(0));", "this._list = current.concat(insertList.splice(0)).filter(function (g) { return g.scene; });"); if (s === o) throw new Error("InputPlugin.preUpdate changed"); }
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
