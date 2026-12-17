// SPDX-License-Identifier: GPL-3.0-only
// YAFX: the pedal's screen and the web editor look alike: one colour per effect (firmware/ui_colors.h, docs/edicons.js), and the same
// sentence-case names (firmware/ui_text.h ft_pretty, checked by tests/uisim.c with the table read here; docs/edicons.js pretty).
//   node tests/test_look.mjs
import assert from "node:assert/strict";
import { readFileSync } from "node:fs";
import { COLORS, ICONS, SHORT, pretty, dress } from "../docs/edicons.js";

const read = (f) => readFileSync(new URL("../" + f, import.meta.url), "utf8");
const table = /BLK_COL\[PX_NBLK\] = \{([\s\S]*?)\};/.exec(read("firmware/ui_colors.h"))[1].replace(/\/\*[\s\S]*?\*\//g, "");
const pedal = table.match(/0x[0-9A-Fa-f]{4}/g).map(Number);
const to565 = (hex) => { const n = parseInt(hex.slice(1), 16), q = (v, top) => Math.round((v & 255) * top / 255); return q(n >> 16, 31) << 11 | q(n >> 8, 63) << 5 | q(n, 31); };
assert.equal(pedal.length, COLORS.length, "a colour for each effect");
assert.equal(ICONS.length, COLORS.length); assert.equal(SHORT.length, COLORS.length);
COLORS.forEach((c, b) => assert.equal(to565(c).toString(16), pedal[b].toString(16), `${SHORT[b]}: the editor's ${c} is not the pedal's colour`));

const names = [.../\*const N\[\]\[2\] = \{([\s\S]*?)\};/.exec(read("tests/uisim.c"))[1].matchAll(/\{"([^"]*)",\s*"([^"]*)"\}/g)];
assert.ok(names.length >= 6, "the names of tests/uisim.c");
for (const [, raw, shown] of names) assert.equal(pretty(raw), shown);

const cat = dress({ blocks: [{ label: "DRV", name: "DRIVE", types: [{ name: "FUZZ FACE", params: [{ name: "GAIN" }] }] }] });
assert.deepEqual([cat.blocks[0].title, cat.blocks[0].color, cat.blocks[0].types[0].title, cat.blocks[0].types[0].params[0].title, cat.blocks[0].types[0].name], ["Drive", COLORS[7], "Fuzz face", "Gain", "FUZZ FACE"]);
console.log(`the pedal and the editor look alike: ${COLORS.length} colours, ${names.length} names: ok`);
