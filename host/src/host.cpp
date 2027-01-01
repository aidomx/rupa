// host/src/host.cpp
//
// Generator runtime/web/host.js.template (bridge host Rupa WASM).
//
// Sumber kebenaran bridge JS ada di kSource (raw string di bawah). File
// runtime/web/host.js.template DIHASILKAN dari sini; jangan diedit manual.
// Ubah bridge di kSource, lalu jalankan generator.
//
// Build:
// Build (lewat satria, proyek `host`):
//   satria -w
// Pakai:
//   bin/host runtime/web/host.js.template
//   bin/host runtime/web/host.js.template --minify
//   bin/host runtime/web/host.js.template --no-minify
//   bin/host runtime/web/host.js.template --check include/runtime/wasm/host.h
//
// Default menghasilkan bridge ter-minify (--minify). --no-minify menulis
// kSource apa adanya. --check memastikan setiap import rupa_host yang
// didokumentasikan di host.h punya implementasi (metode dengan nama yang sama)
// di bridge. Exit 1 bila ada yang hilang.

#include <cctype>
#include <cstdio>
#include <fstream>
#include <regex>
#include <set>
#include <sstream>
#include <string>
#include <vector>

// Bridge JS. Dipertahankan apa adanya (termasuk komentar); minifikasi dilakukan
// saat generate, bukan di sini.
static const char* kSource = R"JS(
function writeOutput(text, isError) {
  let shown = false;
  if (typeof document !== "undefined") {
    const out = document.getElementById("out");
    if (out) {
      out.textContent += text;
      shown = true;
    }
    if (isError) showError(text);
  }
  if (!shown && typeof console !== "undefined") {
    if (isError && console.error) console.error(text.trimEnd());
    else if (console.log) console.log(text);
  }
}

// Overlay error minimal (dev): kotak merah di atas halaman untuk error runtime
// atau gagal instantiate. Error tetap masuk #out/console.
function showError(text) {
  if (typeof document === "undefined" || !document.body) return;
  let box = document.getElementById("rupa-error");
  if (!box) {
    box = document.createElement("pre");
    box.id = "rupa-error";
    box.style.cssText =
      "position:fixed;left:0;right:0;bottom:0;z-index:9999;margin:0;" +
      "padding:12px;max-height:40vh;overflow:auto;background:#2b0b0b;" +
      "color:#ffd7d7;font:12px/1.4 monospace;white-space:pre-wrap;";
    document.body.appendChild(box);
  }
  box.textContent = text.trimEnd();
  box.style.display = "block";
}

export async function instantiate(source, options = {}) {
  const bytes =
    source instanceof ArrayBuffer || ArrayBuffer.isView(source)
      ? source
      : await (
          await fetch(source, { cache: options.cache || "default" })
        ).arrayBuffer();

  const decoder = new TextDecoder();
  const encoder = new TextEncoder();
  let memory = null;
  let instance = null;
  let exitCode = 0;

  // Handle node DOM: integer -> elemen. id 0 = null. Node yang sama
  // memakai handle sama; handle node hidup selama sesi (belum ada release).
  const nodes = [null];
  const nodeIds = new WeakMap();
  const nodeAt = (id) => nodes[id] || null;
  const nodeId = (node) => {
    if (!node) return 0;
    if (typeof node === "object" || typeof node === "function") {
      const known = nodeIds.get(node);
      if (known) return known;
    }
    const id = nodes.length;
    nodes.push(node);
    if (typeof node === "object" || typeof node === "function")
      nodeIds.set(node, id);
    return id;
  };
  // Handle event: integer -> { event, target }. id 0 = tidak ada event.
  // Handle hanya hidup selama satu dispatch; setelah rupa_dispatch selesai
  // (termasuk saat handler error) slot dikembalikan ke free-list.
  const events = [null];
  const eventFree = [];
  const eventId = (event, target) => {
    const rec = { event, target: target || (event && event.target) || null };
    if (eventFree.length) {
      const id = eventFree.pop();
      events[id] = rec;
      return id;
    }
    events.push(rec);
    return events.length - 1;
  };
  const eventAt = (id) => (id && events[id]) || null;
  const eventRelease = (id) => {
    if (!id || !events[id]) return;
    events[id] = null;
    eventFree.push(id);
  };
  const str = (ptr, len) =>
    decoder.decode(new Uint8Array(memory.buffer, ptr, len));
  const writeBuf = (text, outPtr, outCap) => {
    const data = encoder.encode(text);
    const n = Math.min(data.length, Math.max(0, outCap | 0));
    if (n > 0) new Uint8Array(memory.buffer, outPtr, n).set(data.subarray(0, n));
    return n;
  };

  let batch = null;
  const run = (fn) => {
    if (batch) batch.push(fn);
    else fn();
  };

  // Sanitasi batas DOM: tolak tag yang bisa menjalankan/menyematkan kode,
  // atribut/properti event & HTML mentah, serta URL skema berbahaya.
  const unsafeTags = new Set([
    "script",
    "iframe",
    "frame",
    "frameset",
    "object",
    "embed",
    "applet",
    "base",
    "meta",
    "link",
    "style",
    "portal",
  ]);
  const urlNames = new Set([
    "href",
    "src",
    "action",
    "formaction",
    "poster",
    "cite",
    "background",
    "xlink:href",
    "xlinkhref",
  ]);
  const safeDataUrl = /^data:image\/(?:png|jpeg|jpg|gif|webp|avif);base64,/i;
  const rejectUnsafe = (kind, detail) => {
    writeOutput("Error: unsafe DOM " + kind + ": " + detail + "\n", true);
  };
  const unsafeAttrName = (name) => {
    const key = String(name || "").toLowerCase();
    return (
      !key ||
      key.startsWith("on") ||
      key === "srcdoc" ||
      key === "style" ||
      key === "http-equiv"
    );
  };
  const unsafePropName = (name) => {
    const key = String(name || "").toLowerCase();
    return (
      !key ||
      key.startsWith("on") ||
      key === "innerhtml" ||
      key === "outerhtml" ||
      key === "srcdoc" ||
      key === "style" ||
      key === "__proto__" ||
      key === "constructor" ||
      key === "prototype"
    );
  };
  const unsafeUrl = (name, value) => {
    const key = String(name || "").toLowerCase();
    if (!urlNames.has(key)) return false;
    const compact = String(value ?? "")
      .replace(/[\u0000-\u0020\u007f]+/g, "")
      .toLowerCase();
    if (compact.startsWith("javascript:") || compact.startsWith("vbscript:"))
      return true;
    if (compact.startsWith("data:")) return !safeDataUrl.test(compact);
    return false;
  };
  const report = (err) =>
    writeOutput(
      "Error handler event: " +
        (err && err.message ? err.message : String(err)) +
        "\n",
      true
    );
  const dispatch = (handlerId, evId = 0) => {
    try {
      if (!instance) return;
      instance.exports.rupa_dispatch(handlerId, evId | 0);
    } catch (err) {
      report(err);
    } finally {
      if (evId) eventRelease(evId);
    }
  };

  // Event delegation: satu listener per jenis event di document, bukan
  // listener per node. Event dicocokkan dengan node handle terdaftar lalu
  // memanggil rupa_dispatch(handlerId).
  const delegated = new Map();
  const delegationWrappers = new Map();
  const delegationWrapper = (name) => {
    let fn = delegationWrappers.get(name);
    if (fn) return fn;
    fn = (event) => {
      if (!event || !event.target) return;
      const entries = delegated.get(name);
      if (!entries) return;
      let target = event.target;
      while (target) {
        for (const entry of entries) {
          if (entry.el === target)
            dispatch(entry.handlerId, eventId(event, entry.el));
        }
        target = target.parentNode || null;
      }
    };
    delegationWrappers.set(name, fn);
    return fn;
  };

  let nextTimer = 1;
  let nextRequest = 1;
  const timers = new Map();
  const requests = new Map();
  const sounds = new Map();
  let bgm = null;
  const reportEvent = (prefix, err) =>
    writeOutput(
      prefix + (err && err.message ? err.message : String(err)) + "\n",
      true
    );

  const host = {
    event_type(id, outPtr, outCap) {
      const rec = eventAt(id);
      if (!rec) return -1;
      const ev = rec.event;
      return writeBuf(String((ev && ev.type) || ""), outPtr, outCap);
    },
    event_id(id, outPtr, outCap) {
      const rec = eventAt(id);
      if (!rec) return -1;
      const target = rec.target || null;
      const value = target && target.id !== undefined && target.id !== null
        ? target.id
        : (rec.event && rec.event.id !== undefined ? rec.event.id : "");
      return writeBuf(String(value), outPtr, outCap);
    },
    event_value(id, outPtr, outCap) {
      const rec = eventAt(id);
      if (!rec) return -1;
      const ev = rec.event;
      const target = rec.target || null;
      let value;
      if (target && "value" in target) value = target.value;
      else if (ev && ev.value !== undefined) value = ev.value;
      if (value === undefined || value === null) return -1;
      return writeBuf(String(value), outPtr, outCap);
    },
    event_checked(id) {
      const rec = eventAt(id);
      if (!rec) return -1;
      const ev = rec.event;
      const target = rec.target || null;
      let value;
      if (target && "checked" in target) value = target.checked;
      else if (ev && ev.checked !== undefined) value = ev.checked;
      if (value === undefined || value === null) return -1;
      return value ? 1 : 0;
    },
    dom_query(ptr, len) {
      if (typeof document === "undefined") return 0;
      let selector = str(ptr, len);
      // Marker SSR `@nama` = id="@nama" (sejajar rupa.dom.toSelector).
      if (selector.startsWith("@")) {
        selector = '[id="' + selector.replace(/["\\]/g, "\\$&") + '"]';
      }
      return nodeId(document.querySelector(selector));
    },
    dom_create(ptr, len) {
      if (typeof document === "undefined") return 0;
      const tag = str(ptr, len);
      if (unsafeTags.has(String(tag).toLowerCase())) {
        rejectUnsafe("tag", tag);
        return 0;
      }
      return nodeId(document.createElement(tag));
    },
    dom_create_text(ptr, len) {
      if (typeof document === "undefined") return 0;
      return nodeId(document.createTextNode(str(ptr, len)));
    },
    dom_set_text(node, ptr, len) {
      const el = nodeAt(node);
      const value = str(ptr, len);
      if (el) run(() => (el.textContent = value));
    },
    dom_set_attr(node, nptr, nlen, pairPtr) {
      const el = nodeAt(node);
      if (!el || !el.setAttribute) return;
      const view = new DataView(memory.buffer);
      const vptr = view.getUint32(pairPtr, true);
      const vlen = view.getUint32(pairPtr + 4, true);
      const name = str(nptr, nlen);
      const value = str(vptr, vlen);
      if (unsafeAttrName(name)) {
        rejectUnsafe("attribute", name);
        return;
      }
      if (unsafeUrl(name, value)) {
        rejectUnsafe("URL", name);
        return;
      }
      run(() => el.setAttribute(name, value));
    },
    dom_remove_attr(node, nptr, nlen) {
      const el = nodeAt(node);
      if (!el || !el.removeAttribute) return;
      const name = str(nptr, nlen);
      run(() => el.removeAttribute(name));
    },
    dom_set_prop(node, nptr, nlen, pairPtr) {
      const el = nodeAt(node);
      if (!el) return;
      const view = new DataView(memory.buffer);
      const vptr = view.getUint32(pairPtr, true);
      const vlen = view.getUint32(pairPtr + 4, true);
      const name = str(nptr, nlen);
      const value = str(vptr, vlen);
      if (unsafePropName(name)) {
        rejectUnsafe("property", name);
        return;
      }
      if (unsafeUrl(name, value)) {
        rejectUnsafe("URL", name);
        return;
      }
      run(() => {
        const cur = el[name];
        if (typeof cur === "boolean") el[name] = value === "true";
        else if (typeof cur === "number") el[name] = Number(value) || 0;
        else el[name] = value;
      });
    },
    dom_get_value(node, outPtr, outCap) {
      const el = nodeAt(node);
      if (!el || el.value === undefined || el.value === null) return -1;
      return writeBuf(String(el.value), outPtr, outCap);
    },
    dom_get_checked(node) {
      const el = nodeAt(node);
      if (!el || el.checked === undefined || el.checked === null) return -1;
      return el.checked ? 1 : 0;
    },
    dom_toggle_class(node, nptr, nlen, on) {
      const el = nodeAt(node);
      if (!el || !el.classList) return;
      const name = str(nptr, nlen);
      if (!/^[A-Za-z0-9_-]+$/.test(name)) {
        rejectUnsafe("class", name);
        return;
      }
      run(() => el.classList.toggle(name, !!on));
    },
    dom_append(parent, child) {
      const p = nodeAt(parent);
      const c = nodeAt(child);
      if (p && c && p.appendChild) run(() => p.appendChild(c));
    },
    dom_insert_before(parent, child, ref) {
      const p = nodeAt(parent);
      const c = nodeAt(child);
      const r = nodeAt(ref);
      if (!p || !c) return;
      run(() => {
        if (r && p.insertBefore) p.insertBefore(c, r);
        else if (p.appendChild) p.appendChild(c);
      });
    },
    dom_remove(node) {
      const el = nodeAt(node);
      if (!el) return;
      run(() => {
        if (el.parentNode && el.parentNode.removeChild)
          el.parentNode.removeChild(el);
        else if (el.remove) el.remove();
      });
    },
    dom_move(parent, node, ref) {
      const p = nodeAt(parent);
      const c = nodeAt(node);
      const r = nodeAt(ref);
      if (!p || !c) return;
      run(() => {
        if (r && p.insertBefore) p.insertBefore(c, r);
        else if (p.appendChild) p.appendChild(c);
      });
    },
    dom_add_event(node, eptr, elen, handlerId) {
      const el = nodeAt(node);
      if (!el || typeof document === "undefined" || !document.addEventListener)
        return;
      const name = str(eptr, elen);
      let entries = delegated.get(name);
      if (!entries) {
        entries = [];
        delegated.set(name, entries);
        run(() => document.addEventListener(name, delegationWrapper(name)));
      }
      entries.push({ el, handlerId });
    },
    dom_remove_event(node, eptr, elen) {
      const el = nodeAt(node);
      if (!el) return;
      const name = str(eptr, elen);
      const entries = delegated.get(name);
      if (!entries) return;
      const kept = entries.filter((entry) => entry.el !== el);
      if (kept.length === entries.length) return;
      if (kept.length === 0) {
        delegated.delete(name);
        if (typeof document !== "undefined" && document.removeEventListener)
          run(() => document.removeEventListener(name, delegationWrapper(name)));
      } else {
        delegated.set(name, kept);
      }
    },
    dom_focus(node) {
      const el = nodeAt(node);
      if (el && el.focus) run(() => el.focus());
    },
    dom_scroll_into_view(node) {
      const el = nodeAt(node);
      if (el && el.scrollIntoView) run(() => el.scrollIntoView());
    },
    dom_batch_begin() {
      if (!batch) batch = [];
    },
    dom_batch_end() {
      if (!batch) return;
      const queue = batch;
      batch = null;
      for (const fn of queue) fn();
    },
    log_write(level, ptr, len) {
      const text = str(ptr, len);
      const key =
        level >= 3 ? "error" : level == 2 ? "warn" : level == 1 ? "info" : "log";
      if (typeof console !== "undefined" && console[key])
        console[key](text.trimEnd());
      else writeOutput(text, level >= 2);
    },
    storage_get(kptr, klen, outPtr, outCap) {
      try {
        if (typeof localStorage === "undefined") return -1;
        const value = localStorage.getItem(str(kptr, klen));
        if (value === null) return -1;
        return writeBuf(value, outPtr, outCap);
      } catch (err) {
        return -1;
      }
    },
    storage_set(kptr, klen, vptr, vlen) {
      try {
        if (typeof localStorage === "undefined") return;
        localStorage.setItem(str(kptr, klen), str(vptr, vlen));
      } catch (err) {
        /* storage tidak tersedia/ditolak: abaikan */
      }
    },
    nav_push(ptr, len) {
      try {
        if (typeof history !== "undefined" && history.pushState)
          history.pushState(null, "", str(ptr, len));
      } catch (err) {
        /* history tidak tersedia: abaikan */
      }
    },
    nav_replace(ptr, len) {
      try {
        if (typeof history !== "undefined" && history.replaceState)
          history.replaceState(null, "", str(ptr, len));
      } catch (err) {
        /* history tidak tersedia: abaikan */
      }
    },
    nav_current(outPtr, outCap) {
      try {
        if (typeof location === "undefined") return -1;
        const path =
          (location.pathname || "") +
          (location.search || "") +
          (location.hash || "");
        return writeBuf(path, outPtr, outCap);
      } catch (err) {
        return -1;
      }
    },
    env_now_ms() {
      return Date.now();
    },
    env_random() {
      return Math.random();
    },
    timer_set(delay, handlerId) {
      const id = nextTimer++;
      const fire = () => {
        timers.delete(id);
        dispatch(handlerId);
      };
      if (typeof setTimeout === "function") timers.set(id, setTimeout(fire, delay | 0));
      return id;
    },
    timer_clear(id) {
      const handle = timers.get(id);
      if (handle === undefined) return;
      if (typeof clearTimeout === "function") clearTimeout(handle);
      timers.delete(id);
    },
    queue_microtask(handlerId) {
      const fire = () => dispatch(handlerId);
      if (typeof queueMicrotask === "function") queueMicrotask(fire);
      else Promise.resolve().then(fire);
    },
    net_fetch(urlPtr, urlLen, handlerId) {
      const id = nextRequest++;
      const url = str(urlPtr, urlLen);
      const req = {
        controller:
          typeof AbortController === "function" ? new AbortController() : null,
        cancelled: false,
      };
      requests.set(id, req);
      const finish = (status, text) => {
        requests.delete(id);
        if (req.cancelled || !instance) return;
        const data = encoder.encode(text || "");
        const ptr = instance.exports.rupa_alloc(data.length || 1);
        if (data.length)
          new Uint8Array(memory.buffer, ptr, data.length).set(data);
        try {
          instance.exports.rupa_resume(handlerId, status | 0, ptr, data.length);
        } catch (err) {
          reportEvent("Error handler fetch: ", err);
        }
      };
      if (typeof fetch !== "function") {
        if (typeof setTimeout === "function") setTimeout(() => finish(0, ""), 0);
        else finish(0, "");
        return id;
      }
      try {
        const init = req.controller ? { signal: req.controller.signal } : undefined;
        fetch(url, init)
          .then((res) =>
            res.text().then((text) => finish(res.status | 0, text))
          )
          .catch(() => {
            if (!req.cancelled) finish(0, "");
          });
      } catch (err) {
        if (typeof setTimeout === "function") setTimeout(() => finish(0, ""), 0);
        else finish(0, "");
      }
      return id;
    },
    net_abort(requestId) {
      const req = requests.get(requestId | 0);
      if (!req) return;
      req.cancelled = true;
      requests.delete(requestId | 0);
      if (req.controller) {
        try {
          req.controller.abort();
        } catch (_err) {
          // AbortController bisa sudah selesai; abaikan.
        }
      }
    },
    // Putar efek suara. `path` disimpan sebagai cache elemen Audio; tiap
    // panggilan memakai clone supaya suara pendek boleh tumpang tindih.
    // Autoplay browser hanya mengizinkan ini setelah gestur pengguna.
    audio_play(ptr, len) {
      const path = str(ptr, len);
      if (!path || typeof Audio === "undefined") return;
      let clip = sounds.get(path);
      if (!clip) {
        try {
          clip = new Audio(path);
        } catch (_err) {
          return;
        }
        clip.preload = "auto";
        sounds.set(path, clip);
      }
      try {
        const voice = clip.cloneNode ? clip.cloneNode() : clip;
        const playing = voice.play();
        if (playing && playing.catch) playing.catch(() => {});
      } catch (_err) {
        // Browser bisa menolak play() tanpa gestur; jangan ganggu game.
      }
    },
    // Musik latar: satu loop aktif. Path baru menghentikan loop lama.
    audio_loop(ptr, len) {
      const path = str(ptr, len);
      if (!path || typeof Audio === "undefined") return;
      if (bgm) {
        try {
          bgm.pause();
        } catch (_err) {
          // Abaikan; elemen mungkin sudah dibuang.
        }
        bgm = null;
      }
      try {
        bgm = new Audio(path);
      } catch (_err) {
        bgm = null;
        return;
      }
      bgm.loop = true;
      bgm.volume = 0.35;
      bgm.preload = "auto";
      try {
        const playing = bgm.play();
        if (playing && playing.catch) playing.catch(() => {});
      } catch (_err) {
        // Autoplay ditolak sebelum gestur pengguna; biarkan senyap.
      }
    },
    audio_stop_loop() {
      if (!bgm) return;
      try {
        bgm.pause();
      } catch (_err) {
        // Abaikan; elemen mungkin sudah dibuang.
      }
      bgm = null;
    },
  };

  const imports = {
    wasi_snapshot_preview1: {
      // Shim minimal: cukup fd_write (stdout/stderr) + proc_exit.
      fd_write(fd, iovsPtr, iovsLen, nwrittenPtr) {
        const view = new DataView(memory.buffer);
        let written = 0;
        for (let i = 0; i < iovsLen; i++) {
          const base = iovsPtr + i * 8;
          const ptr = view.getUint32(base, true);
          const len = view.getUint32(base + 4, true);
          const text = decoder.decode(new Uint8Array(memory.buffer, ptr, len));
          writeOutput(text, fd === 2);
          written += len;
        }
        view.setUint32(nwrittenPtr, written, true);
        return 0;
      },
      proc_exit(code) {
        exitCode = code | 0;
      },
    },
    rupa_host: host,
  };

  const result = await WebAssembly.instantiate(bytes, imports);
  instance = result.instance;
  memory = instance.exports.memory;
  const start = instance.exports._start;
  if (start) start();
  Object.defineProperty(instance, "exitCode", { value: exitCode });
  return instance;
}

// URL aset relatif terhadap lokasi bridge (import.meta.url): shell
// `./rupa-host.js` memakai direktori yang sama, halaman SSR yang memuat
// `/__rupa/rupa-host.js` memuat manifest/wasm dari `/__rupa/`.
function assetUrl(name) {
  try {
    if (import.meta && import.meta.url) return new URL(name, import.meta.url).href;
  } catch (_err) {}
  return "./" + name;
}

// Build id aktif. `rupa go dev` menulis ulang manifest.json tiap rebuild;
// bridge membandingkan id lalu reload halaman (cache-bust app.wasm).
let liveBuild = null;
let reloading = false;

async function readManifest() {
  if (typeof fetch !== "function") return null;
  try {
    const res = await fetch(assetUrl("manifest.json") + "?t=" + Date.now(), {
      cache: "no-store",
    });
    if (!res.ok) return null;
    return await res.json();
  } catch (err) {
    return null;
  }
}

async function pollReload() {
  const info = await readManifest();
  if (!info || info.reload !== true) return;
  if (liveBuild === null) {
    liveBuild = info.build || null;
    return;
  }
  if (info.build && liveBuild && info.build !== liveBuild && !reloading) {
    reloading = true;
    location.reload();
  }
}

async function boot() {
  const out = document.getElementById("out");
  if (out) out.textContent = "";
  const supported =
    typeof WebAssembly === "object" &&
    typeof WebAssembly.instantiate === "function";
  if (!supported) {
    writeOutput("Browser ini tidak mendukung WebAssembly.\n", true);
    return;
  }
  const info = await readManifest();
  if (info && info.build) liveBuild = info.build;
  const source = info && info.build ? assetUrl("app.wasm") + "?v=" + info.build : assetUrl("app.wasm");
  try {
    await instantiate(source);
  } catch (err) {
    writeOutput("Gagal menjalankan app.wasm: " + (err && err.message ? err.message : String(err)) + "\n", true);
  }
  if (info && info.reload === true)
    setInterval(pollReload, 1000);
}

if (typeof document !== "undefined") {
  if (document.readyState === "loading")
    document.addEventListener("DOMContentLoaded", boot);
  else boot();
}
)JS";

// Minifier token-aware untuk bridge ini:
//  - buang komentar // dan /* ... */ tanpa menyentuh string, regex, atau
//    template literal,
//  - rapatkan spasi/operator di dalam baris,
//  - baris baru hanya dipertahankan bila diperlukan aturan ASI (mis. setelah
//    return/throw/break/continue/yield, atau batas dua token yang bisa
//    memulai statement baru). Baris baru jelas aman (setelah ; { , operator,
//    atau sebelum operator lanjutan . ? ( [ dll.) dihapus.
enum class TokKind { Word, Number, String, Regex, Template, Punct };

struct Tok {
  TokKind kind;
  std::string text;
  bool newlineBefore = false;
};

static bool isIdentStart(unsigned char c) {
  return std::isalpha(c) || c == '_' || c == '$' || c >= 0x80;
}

static bool isIdentPart(unsigned char c) {
  return std::isalnum(c) || c == '_' || c == '$' || c >= 0x80;
}

static size_t scanQuoted(const std::string& s, size_t i, char quote) {
  size_t n = s.size();
  i++;
  while (i < n) {
    if (s[i] == '\\') {
      i += 2;
      continue;
    }
    if (s[i] == quote) return i + 1;
    i++;
  }
  return n;
}

static size_t scanTemplate(const std::string& s, size_t i);

static size_t scanTemplateExpr(const std::string& s, size_t i) {
  size_t n = s.size();
  int depth = 1;
  while (i < n && depth > 0) {
    char c = s[i];
    if (c == '\\') {
      i += 2;
      continue;
    }
    if (c == '`') {
      i = scanTemplate(s, i);
      continue;
    }
    if (c == '"' || c == '\'') {
      i = scanQuoted(s, i, c);
      continue;
    }
    if (c == '/' && i + 1 < n && s[i + 1] == '/') {
      i += 2;
      while (i < n && s[i] != '\n' && s[i] != '\r') i++;
      continue;
    }
    if (c == '/' && i + 1 < n && s[i + 1] == '*') {
      i += 2;
      while (i + 1 < n && !(s[i] == '*' && s[i + 1] == '/')) i++;
      if (i + 1 < n) i += 2;
      continue;
    }
    if (c == '{') depth++;
    else if (c == '}') depth--;
    i++;
  }
  return i;
}

static size_t scanTemplate(const std::string& s, size_t i) {
  size_t n = s.size();
  i++;
  while (i < n) {
    char c = s[i];
    if (c == '\\') {
      i += 2;
      continue;
    }
    if (c == '`') return i + 1;
    if (c == '$' && i + 1 < n && s[i + 1] == '{') {
      i = scanTemplateExpr(s, i + 2);
      continue;
    }
    i++;
  }
  return n;
}

static size_t scanRegex(const std::string& s, size_t i) {
  size_t n = s.size();
  bool inClass = false;
  i++;
  while (i < n) {
    char c = s[i];
    if (c == '\\') {
      i += 2;
      continue;
    }
    if (c == '[') inClass = true;
    else if (c == ']') inClass = false;
    else if (c == '/' && !inClass) {
      i++;
      while (i < n && std::isalpha((unsigned char)s[i])) i++;
      return i;
    } else if (c == '\n' || c == '\r') {
      break;
    }
    i++;
  }
  return i;
}

static const char* const kPuncts[] = {
    ">>>=", "===", "!==", "**=", "<<=", ">>=", ">>>", "&&=", "||=", "?" "?=",
    "...",  "=>",  "==",  "!=",  "<=",  ">=",  "++",  "--",  "&&",  "||",
    "??",   "+=",  "-=",  "*=",  "/=",  "%=",  "&=",  "|=",  "^=",  "**",
    "<<",   ">>",  "?.",
};

static size_t matchPunct(const std::string& s, size_t i) {
  for (const char* op : kPuncts) {
    size_t len = std::char_traits<char>::length(op);
    if (s.compare(i, len, op) == 0) return len;
  }
  return 1;
}

static bool isRegexKeyword(const std::string& w) {
  static const std::set<std::string> kws = {
      "return", "throw", "case",   "delete", "void", "typeof", "new",
      "in",     "of",    "instanceof", "yield", "await", "else",   "do",
  };
  return kws.count(w) != 0;
}

static std::vector<Tok> tokenizeJs(const std::string& src) {
  std::vector<Tok> toks;
  size_t i = 0, n = src.size();
  bool newline = false;
  bool regexAllowed = true;
  while (i < n) {
    unsigned char c = (unsigned char)src[i];
    if (c == '\n' || c == '\r') {
      newline = true;
      if (c == '\r' && i + 1 < n && src[i + 1] == '\n') i++;
      i++;
      continue;
    }
    if (c == ' ' || c == '\t' || c == '\f' || c == '\v') {
      i++;
      continue;
    }
    if (c == 0xE2 && i + 2 < n && (unsigned char)src[i + 1] == 0x80 &&
        ((unsigned char)src[i + 2] == 0xA8 ||
         (unsigned char)src[i + 2] == 0xA9)) {
      newline = true;
      i += 3;
      continue;
    }
    if (c == '/' && i + 1 < n && src[i + 1] == '/') {
      i += 2;
      while (i < n && src[i] != '\n' && src[i] != '\r') i++;
      continue;
    }
    if (c == '/' && i + 1 < n && src[i + 1] == '*') {
      i += 2;
      while (i + 1 < n && !(src[i] == '*' && src[i + 1] == '/')) {
        if (src[i] == '\n' || src[i] == '\r') newline = true;
        i++;
      }
      i = (i + 1 < n) ? i + 2 : n;
      continue;
    }

    Tok t;
    t.newlineBefore = newline;
    size_t start = i;
    if (isIdentStart(c)) {
      i++;
      while (i < n && isIdentPart((unsigned char)src[i])) i++;
      t.kind = TokKind::Word;
    } else if (std::isdigit(c) ||
               (c == '.' && i + 1 < n &&
                std::isdigit((unsigned char)src[i + 1]))) {
      t.kind = TokKind::Number;
      if (c == '0' && i + 1 < n &&
          (src[i + 1] == 'x' || src[i + 1] == 'X' ||
           src[i + 1] == 'b' || src[i + 1] == 'B' ||
           src[i + 1] == 'o' || src[i + 1] == 'O')) {
        i += 2;
        while (i < n && (std::isxdigit((unsigned char)src[i]) || src[i] == '_'))
          i++;
      } else {
        while (i < n &&
               (std::isdigit((unsigned char)src[i]) || src[i] == '_'))
          i++;
        if (i < n && src[i] == '.') {
          i++;
          while (i < n &&
                 (std::isdigit((unsigned char)src[i]) || src[i] == '_'))
            i++;
        }
        if (i < n && (src[i] == 'e' || src[i] == 'E')) {
          i++;
          if (i < n && (src[i] == '+' || src[i] == '-')) i++;
          while (i < n &&
                 (std::isdigit((unsigned char)src[i]) || src[i] == '_'))
            i++;
        }
      }
      if (i < n && src[i] == 'n') i++;
    } else if (c == '"' || c == '\'') {
      i = scanQuoted(src, i, (char)c);
      t.kind = TokKind::String;
    } else if (c == '`') {
      i = scanTemplate(src, i);
      t.kind = TokKind::Template;
    } else if (c == '/' && regexAllowed) {
      i = scanRegex(src, i);
      t.kind = TokKind::Regex;
    } else {
      i += matchPunct(src, i);
      t.kind = TokKind::Punct;
    }
    t.text = src.substr(start, i - start);

    if (t.kind == TokKind::Punct) {
      regexAllowed = !(t.text == ")" || t.text == "]" || t.text == "++" ||
                       t.text == "--");
    } else if (t.kind == TokKind::Word) {
      regexAllowed = isRegexKeyword(t.text);
    } else {
      regexAllowed = false;
    }
    toks.push_back(std::move(t));
    newline = false;
  }
  return toks;
}

static bool isRestrictedKeyword(const std::string& w) {
  return w == "return" || w == "throw" || w == "break" || w == "continue" ||
         w == "yield" || w == "await" || w == "async";
}

static bool canEndStatement(const Tok& t) {
  if (t.kind == TokKind::Punct) {
    return t.text == ")" || t.text == "]" || t.text == "}" ||
           t.text == "++" || t.text == "--";
  }
  return true;
}

static bool isContinuationPunct(const Tok& t) {
  if (t.kind != TokKind::Punct) return false;
  static const std::set<std::string> cont = {
      ".",    "?.",  "(",    "[",    "?",    ":",    ",",    ";",    ")",
      "+",    "-",   "*",    "/",    "%",    "**",   "==",   "!=",   "===",
      "!==",  "<",   ">",    "<=",   ">=",   "&&",   "||",   "??",   "&",
      "|",    "^",   "<<",   ">>",   ">>>",  "=",    "+=",   "-=",   "*=",
      "/=",   "%=",  "**=",  "<<=",  ">>=",  ">>>=", "&=",   "|=",   "^=",
      "&&=",  "||=", "?" "?=",  "=>",
  };
  return cont.count(t.text) != 0;
}

static bool needsSpace(const Tok& prev, const Tok& cur) {
  if (prev.text.empty() || cur.text.empty()) return false;
  bool prevWordish =
      prev.kind == TokKind::Word || prev.kind == TokKind::Number;
  bool curWordish = cur.kind == TokKind::Word || cur.kind == TokKind::Number;
  if (prevWordish && curWordish) return true;
  if (prev.kind == TokKind::Number && cur.text[0] == '.') return true;
  if (prev.kind == TokKind::Regex && cur.kind == TokKind::Word) return true;
  char a = prev.text.back(), b = cur.text.front();
  static const char* const pairs[] = {
      "++", "--", "+=", "-=", "*=", "/=", "%=", "**", "==", "!=",
      "<=", ">=", "&&", "||", "??", "=>", "?.", "<<", ">>", "&=",
      "|=", "^=", "//", "/*",
  };
  for (const char* p : pairs)
    if (a == p[0] && b == p[1]) return true;
  return false;
}

static std::string minifyJs(const std::string& src) {
  std::vector<Tok> toks = tokenizeJs(src);
  std::string out;
  out.reserve(src.size());
  const Tok* prev = nullptr;
  for (const Tok& t : toks) {
    bool emitNewline = false;
    if (prev && t.newlineBefore) {
      bool restricted =
          prev->kind == TokKind::Word && isRestrictedKeyword(prev->text);
      if (restricted)
        emitNewline = true;
      else if (canEndStatement(*prev) && !isContinuationPunct(t))
        emitNewline = true;
    }
    if (emitNewline)
      out.push_back('\n');
    else if (prev && needsSpace(*prev, t))
      out.push_back(' ');
    out += t.text;
    prev = &t;
  }
  if (!out.empty() && out.back() != '\n') out.push_back('\n');
  return out;
}

// Cek import rupa_host dari host.h terhadap bridge. Mengembalikan jumlah yang hilang.
static int checkImports(const std::string& hostH, const std::string& js) {
  std::istringstream in(hostH);
  std::string line;
  bool inRupaHostImport = false;
  std::regex sig(R"(^ \* ([a-z_]+)\()");
  std::set<std::string> documented;
  while (std::getline(in, line)) {
    if (line.rfind("/* ----", 0) == 0)
      inRupaHostImport = line.rfind("/* ---- Import rupa_host", 0) == 0;
    std::smatch m;
    if (inRupaHostImport && std::regex_search(line, m, sig)) documented.insert(m[1]);
  }
  int missing = 0;
  for (const std::string& name : documented) {
    std::regex impl("\\b" + name + "\\s*\\(");
    if (!std::regex_search(js, impl)) {
      std::fprintf(stderr, "MISSING: import rupa_host '%s' tidak ada di bridge\n", name.c_str());
      missing++;
    }
  }
  std::printf("check: %zu import rupa_host terdokumentasi, %d hilang\n", documented.size(), missing);
  return missing;
}

static std::string readFile(const char* path) {
  std::ifstream f(path, std::ios::binary);
  std::stringstream ss;
  ss << f.rdbuf();
  return ss.str();
}

int main(int argc, char** argv) {
  const char* outPath = nullptr;
  const char* checkPath = nullptr;
  bool minify = true;
  for (int i = 1; i < argc; i++) {
    std::string a = argv[i];
    if (a == "--minify") {
      minify = true;
    } else if (a == "--no-minify" || a == "--pretty") {
      minify = false;
    } else if (a == "--check") {
      if (i + 1 >= argc) {
        std::fprintf(stderr, "usage: %s <out.js> [--minify|--no-minify] [--check <host.h>]\n", argv[0]);
        return 2;
      }
      checkPath = argv[++i];
    } else if (!a.empty() && a[0] == '-') {
      std::fprintf(stderr, "opsi tidak dikenal: %s\n", a.c_str());
      std::fprintf(stderr, "usage: %s <out.js> [--minify|--no-minify] [--check <host.h>]\n", argv[0]);
      return 2;
    } else if (!outPath) {
      outPath = argv[i];
    } else {
      std::fprintf(stderr, "usage: %s <out.js> [--minify|--no-minify] [--check <host.h>]\n", argv[0]);
      return 2;
    }
  }
  if (!outPath) {
    std::fprintf(stderr, "usage: %s <out.js> [--minify|--no-minify] [--check <host.h>]\n", argv[0]);
    return 2;
  }

  std::string body = minify ? minifyJs(kSource) : std::string(kSource);
  std::string generated =
      "// GENERATED: jangan diedit. Sumber: host/src/host.cpp (kSource).\n"
      "// Bridge host Rupa WASM (Level A: 0% JS aplikasi). Dibangkitkan " +
      std::string(minify ? "minified." : "tanpa minify.") + "\n" + body;

  std::ofstream out(outPath, std::ios::binary);
  if (!out) {
    std::fprintf(stderr, "tidak bisa menulis %s\n", outPath);
    return 2;
  }
  out << generated;
  out.close();
  std::printf("wrote %s (%zu bytes)\n", outPath, generated.size());

  if (checkPath) {
    std::string checkJs = minify ? body : minifyJs(kSource);
    if (checkImports(readFile(checkPath), checkJs) != 0) return 1;
  }
  return 0;
}
