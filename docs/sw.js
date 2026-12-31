// SPDX-License-Identifier: GPL-3.0-only
// YAFX Editor: the service worker that lets the editor open from the home screen and without a network (it only talks to the pedal).
// It handles the editor's own files and the two font hosts, and nothing else: the installer, the firmware packages and
// firmware/manifest.json always go to the network. Bump CACHE with a release so old copies are dropped.
const CACHE = "yafx-editor-0.27.0";
const SHELL = ["editor.html", "editor.css", "editor.js", "edabout.js", "edcore.js", "edcost.js", "edfreeze.js", "edfwcheck.js", "edglobal.js", "edglobalsync.js",
  "edhelp.js", "edhistory.js", "edicons.js", "edir.js", "edmidi.js", "ednam.js", "edpresets.js", "edroute.js", "edscenes.js", "edslotwrite.js", "edsound.js", "edstage.js",
  "edtunerpoll.js", "edpwa.js", "pxble.js", "pxcost.js", "pxedit.js", "pxfreeze.js", "pxfreeze.wasm", "pxfreezefit.js", "pxfreezerun.js", "pxfreezeworker.js", "pxfrozen.js", "pxir.js", "pxmidi.js", "pxnam.js", "pxnamold.js", "nam_di.wav", "pxota.js", "pxpkg.js", "pxroute.js", "pxscene.js", "pxstore.js", "pxfactory.js",
  "yafx-mark.svg", "icon-192.png", "icon-512.png", "editor.webmanifest"];
// only when used, then kept: the recording for Freeze (7 MB), and the NAM models that were built in once (docs/pxnamold.js)
const ON_USE = ["freeze_di.wav", "nam/super-59.nam", "nam/shirl-cl.nam", "nam/shirley.nam", "nam/jcm2000.nam", "nam/jvm-od2.nam", "nam/pro-mod.nam", "nam/5150.nam", "nam/6505-red.nam"];
const FONTS = ["fonts.googleapis.com", "fonts.gstatic.com"];

self.addEventListener("install", (e) => {
  e.waitUntil(caches.open(CACHE).then((c) => Promise.all(SHELL.map((u) => c.add(new Request(u, { cache: "reload" })).catch(() => { })))).then(() => self.skipWaiting()));
});
self.addEventListener("activate", (e) => {
  e.waitUntil(caches.keys().then((ks) => Promise.all(ks.filter((k) => k !== CACHE).map((k) => caches.delete(k)))).then(() => self.clients.claim()));
});
const here = new URL("./", self.location).pathname;
const mine = (u) => u.origin === self.location.origin && u.pathname.startsWith(here) && [...SHELL, ...ON_USE].includes(u.pathname.slice(here.length));
self.addEventListener("fetch", (e) => {
  const r = e.request, u = new URL(r.url);
  if (r.method !== "GET") return;
  if (mine(u)) {                                        // online: the newest copy (and keep it); offline: the last one
    e.respondWith(fetch(r).then((res) => { if (res.ok) { const copy = res.clone(); caches.open(CACHE).then((c) => c.put(r, copy)); } return res; })
      .catch(() => caches.match(r, { ignoreSearch: true }).then((m) => m || Response.error())));
  } else if (FONTS.includes(u.hostname)) {              // fonts: the copy at hand, refreshed behind it
    e.respondWith(caches.open(CACHE).then((c) => c.match(r).then((m) => {
      const net = fetch(r).then((res) => { if (res.ok || res.type === "opaque") c.put(r, res.clone()); return res; }).catch(() => m || Response.error());
      return m || net;
    })));
  }
});
