// SPDX-License-Identifier: GPL-3.0-only
// YAFX Editor as an app: registers the service worker (sw.js) and offers "Install app" when the browser says the page can be installed
// (Chrome and Edge, desktop and Android). Quiet: one toast the first time, then only the button in the header. Not offered once installed.
import { $, toast } from "./edcore.js";

const KEY = "yafx-install-offered";
const standalone = () => matchMedia("(display-mode: standalone)").matches || matchMedia("(display-mode: minimal-ui)").matches || navigator.standalone === true;
let deferred = null;

async function install() {
  if (!deferred) return;
  const p = deferred; deferred = null;
  $("installbtn").hidden = true;
  try { await p.prompt(); await p.userChoice; } catch (_) { }
}
export function initPwa() {
  const btn = $("installbtn");
  if ("serviceWorker" in navigator && (location.protocol === "https:" || location.hostname === "localhost" || location.hostname === "127.0.0.1")) {
    navigator.serviceWorker.register("sw.js").catch(() => { });
  }
  if (standalone()) return;
  addEventListener("beforeinstallprompt", (ev) => {
    ev.preventDefault();                               // keep the event: the button, or the one toast, uses it
    deferred = ev;
    btn.hidden = false;
    let offered = false;
    try { offered = localStorage.getItem(KEY) === "1"; } catch (_) { }
    if (!offered) {
      try { localStorage.setItem(KEY, "1"); } catch (_) { }
      toast("Install YAFX Editor as an app: it opens from your home screen, full screen, and works without a network.", { kind: "info", action: { label: "Install", run: install } });
    }
  });
  addEventListener("appinstalled", () => { deferred = null; btn.hidden = true; toast("YAFX Editor is installed.", { kind: "ok" }); });
  btn.addEventListener("click", install);
}
