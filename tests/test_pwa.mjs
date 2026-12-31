// SPDX-License-Identifier: GPL-3.0-only
// YAFX Editor as an installable app: the manifest, its icons, the service worker's file list and the page's links to them.
import { readFileSync, existsSync, statSync } from "node:fs";
import { fileURLToPath } from "node:url";
import { join } from "node:path";
const DOCS = join(fileURLToPath(new URL("..", import.meta.url)), "docs");
let failed = 0;
const ok = (c, what) => { console.log(`${what.padEnd(78)} ${c ? "ok" : "FAIL"}`); if (!c) failed++; };
const m = JSON.parse(readFileSync(join(DOCS, "editor.webmanifest"), "utf8"));
const html = readFileSync(join(DOCS, "editor.html"), "utf8");
const sw = readFileSync(join(DOCS, "sw.js"), "utf8");
ok(m.name && m.short_name && m.display === "standalone" && m.start_url.startsWith("editor.html") && m.scope === "./", "manifest: name, standalone, start_url in scope");
ok(/^#[0-9a-f]{6}$/i.test(m.theme_color) && m.theme_color === html.match(/name="theme-color" content="([^"]+)"/)[1], "manifest theme colour matches the page's");
const png = (f) => { const b = readFileSync(join(DOCS, f)); return b.length > 24 && b.toString("latin1", 1, 4) === "PNG" ? [b.readUInt32BE(16), b.readUInt32BE(20)] : null; };
for (const i of m.icons) {
  if (i.type !== "image/png") { ok(existsSync(join(DOCS, i.src)), `icon ${i.src} exists`); continue; }
  const d = png(i.src), want = i.sizes.split("x").map(Number);
  ok(d && d[0] === want[0] && d[1] === want[1], `icon ${i.src} is a ${i.sizes} PNG`);
}
ok(m.icons.some((i) => i.sizes === "192x192") && m.icons.some((i) => i.sizes === "512x512") && m.icons.some((i) => i.purpose === "maskable"), "icons: 192, 512 and a maskable one");
ok(/rel="manifest" href="editor\.webmanifest"/.test(html) && /rel="apple-touch-icon"/.test(html) && existsSync(join(DOCS, "apple-touch-icon.png")), "the page links the manifest and an Apple touch icon");
const shell = JSON.parse(sw.match(/const SHELL = (\[[^\]]*\])/)[1]);
ok(shell.every((f) => existsSync(join(DOCS, f))), "service worker: every file it caches exists");
const imports = [...new Set([...["editor.js", ...shell.filter((f) => /^(ed|px).*\.js$/.test(f))].flatMap((f) => [...readFileSync(join(DOCS, f), "utf8").matchAll(/from "\.\/([a-z0-9]+\.js)"/g)].map((x) => x[1]))])];
ok(imports.every((f) => shell.includes(f)), `service worker: every module the editor imports is cached (${imports.filter((f) => !shell.includes(f)).join(", ") || "none missing"})`);
ok(shell.includes("editor.html") && shell.includes("editor.css") && shell.includes("editor.js") && shell.includes("editor.webmanifest"), "service worker: the page, its style and its script");
const onUse = JSON.parse(sw.match(/const ON_USE = (\[[^\]]*\])/)[1]);
const data = [...new Set(shell.filter((f) => /^(ed|px).*\.js$/.test(f)).flatMap((f) => [...readFileSync(join(DOCS, f), "utf8").matchAll(/"([\w-]+\.(?:wasm|wav))"/g)].map((x) => x[1])))];
ok(data.length >= 3 && [...data, ...onUse].every((f) => existsSync(join(DOCS, f)) && (shell.includes(f) || onUse.includes(f))), `service worker: the data files the editor fetches are kept too (${data.join(", ")})`);
ok(!/firmware\//.test(sw.replace(/\/\/.*$/gm, "")), "service worker leaves the firmware packages and manifest alone");
const ver = readFileSync(join(DOCS, "..", "firmware", "openpocket.c"), "utf8").match(/OP_VERSION_NUM "([^"]+)"/)[1];
ok(sw.includes(`yafx-editor-${ver}`), `service worker cache name carries the firmware version (${ver})`);
ok(statSync(join(DOCS, "icon-512.png")).size < 60000, "icons are small");
process.exit(failed ? 1 : 0);
