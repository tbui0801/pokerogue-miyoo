import "./browser.js";
import "./shim.js";
import "@game/polyfills";
import "@game/init/init-manifest";
import "@game/i18n";
import Phaser from "phaser";
import "./phaser/rex.js";
import { initSettingsManager } from "@game/globals/global-settings-manager";
import { initGlobalAudioManager } from "@game/globals/global-audio-manager";
import { initGlobalAssetManager } from "@game/globals/global-asset-manager";
import { globalScene } from "@game/globals/global-scene";
import { LoadingScene } from "@game/loading-scene";
import { BattleScene } from "@game/battle-scene";
import "./test.js"; import pkg from "../../upstream/pokerogue/package.json"; import { miyooKeys } from "./keys.js"; import { settings } from "@game/globals/global-settings-manager"; Object.defineProperty(globalThis, "__settings", { get: () => settings });
N.mem("modules loaded");
await initSettingsManager();
const audio = await initGlobalAudioManager();
const game = new Phaser.Game({ type: Phaser.WEBGL, parent: null, customEnvironment: true, banner: false, audio: { noAudio: !audio.isAudioEnabled }, scale: { width: 1920, height: 1080, mode: 0 }, images: { default: null, missing: null, white: null }, input: { mouse: false, touch: false, keyboard: true, gamepad: false }, dom: { createContainer: false }, antialias: false, disableContextMenu: false, scene: [LoadingScene, BattleScene], version: pkg.version,
  callbacks: { preBoot(g) { g.device.audio.mp3 = true; g.device.audio.ogg = true; g.device.audio.wav = true; for (const k of ["__DEFAULT", "__MISSING", "__WHITE"]) { const i = N.texBlank(k === "__WHITE" ? 4 : 32, k === "__WHITE" ? 4 : 32); if (k === "__WHITE") N.texPut(i, 0, 0, 4, 4, new Uint8Array(64).fill(255).buffer); g.textures.create(k, i, i.width, i.height).add("__BASE", 0, 0, 0, i.width, i.height); } setTimeout(() => g.textures.emit("ready"), 0); } } });
initGlobalAssetManager(game); globalThis.__game = game; globalThis.__drew = () => game.renderer?.drew; globalThis.__drew.scene = 0;
Object.defineProperty(globalThis, "__scene", { get: () => globalScene });
// keys arrive as browser key codes from the platform layer
const down = new Set();
globalThis.__key = (code, isDown) => { if (isDown ? down.has(code) : !down.has(code)) return; isDown ? down.add(code) : down.delete(code); globalScene?.input?.keyboard?.emit(isDown ? "keydown" : "keyup", { keyCode: code, key: "", preventDefault() {}, stopPropagation() {} }); };

globalThis.__drew = () => { if (!globalThis.__keysDone && game.textures.exists('keyboard')) { globalThis.__keysDone = true; miyooKeys(game.textures.get('keyboard')); } return game.renderer?.drew; };
// quiet moments for the garbage collector: a new wave being set up, the reward shop opening, a return to the title
const calm = new Set(["NewBattlePhase", "SelectModifierPhase", "NewBiomeEncounterPhase", "TitlePhase", "SwitchBiomePhase", "SelectStarterPhase"]);
let lastPhase; const pump = globalThis.__frame; globalThis.__frame = t => { const r = pump(t), p = globalScene?.phaseManager?.getCurrentPhase?.()?.phaseName; if (p !== lastPhase) { lastPhase = p; if (calm.has(p)) N.gc(3); } return r; };
