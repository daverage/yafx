// SPDX-License-Identifier: GPL-3.0-only
// A hash of the engine's sources (engine/**, but not px_trim.h: a level table moves no cost), stamped into docs/pxcost.js when the table is measured.
// tests/test_editor.mjs fails when the engine has changed since: measure again (tools/cost_table.mjs, tools/cost_ranges.mjs, tools/cost_validate.mjs).
import { createHash } from "node:crypto";
import { readdirSync, readFileSync, statSync } from "node:fs";
import { fileURLToPath } from "node:url";
const root = fileURLToPath(new URL("../engine/", import.meta.url));
function walk(d, out = []) { for (const n of readdirSync(d).sort()) { const p = d + n; if (statSync(p).isDirectory()) walk(p + "/", out); else if (/\.(c|h)$/.test(n) && n !== "px_trim.h") out.push(p); } return out; }
export function engineHash() {
  const h = createHash("sha256");
  for (const f of walk(root)) { h.update(f.slice(root.length)); h.update(readFileSync(f)); }
  return h.digest("hex").slice(0, 16);
}
