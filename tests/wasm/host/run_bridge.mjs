// Verifikasi bridge generated terhadap DOM/localStorage/history palsu.
// Usage: node tests/wasm/host/run_bridge.mjs [file.rp]
import { execFileSync } from "node:child_process";
import { readFileSync, mkdtempSync, rmSync } from "node:fs";
import { tmpdir } from "node:os";
import { dirname, join, resolve } from "node:path";
import { fileURLToPath, pathToFileURL } from "node:url";

const here = dirname(fileURLToPath(import.meta.url));
const root = resolve(here, "../../..");
const src = resolve(here, process.argv[2] || "bridge_platform.rp");
const dir = mkdtempSync(join(tmpdir(), "rupa-bridge-"));
const wasmPath = join(dir, "app.wasm");

class FakeNode {
  constructor(tag, text) {
    this.tag = tag;
    this.textContent = text ?? "";
    this.isText = tag === "#text";
    this.parentNode = null;
    this.children = [];
    this.attrs = {};
    this.listeners = new Map();
    this.hidden = false;
    this.checked = false;
    this.value = "";
  }
  appendChild(child) {
    if (child.parentNode) child.parentNode.removeChild(child);
    child.parentNode = this;
    this.children.push(child);
    return child;
  }
  insertBefore(child, ref) {
    if (child.parentNode) child.parentNode.removeChild(child);
    child.parentNode = this;
    const i = this.children.indexOf(ref);
    if (i < 0) this.children.push(child);
    else this.children.splice(i, 0, child);
    return child;
  }
  removeChild(child) {
    const i = this.children.indexOf(child);
    if (i >= 0) this.children.splice(i, 1);
    child.parentNode = null;
    return child;
  }
  setAttribute(name, value) {
    this.attrs[name] = String(value);
  }
  removeAttribute(name) {
    delete this.attrs[name];
  }
  addEventListener(event, fn) {
    if (!this.listeners.has(event)) this.listeners.set(event, []);
    this.listeners.get(event).push(fn);
  }
  removeEventListener(event, fn) {
    const arr = this.listeners.get(event);
    if (!arr) return;
    const i = arr.indexOf(fn);
    if (i >= 0) arr.splice(i, 1);
  }
  focus() {
    this.focused = true;
  }
  get classList() {
    const self = this;
    return {
      toggle(name, on) {
        const parts = String(self.attrs.class || "")
          .split(/\s+/)
          .filter(Boolean)
          .filter((part) => part !== name);
        if (on) parts.push(name);
        self.attrs.class = parts.join(" ");
      },
    };
  }
  scrollIntoView() {
    this.scrolled = true;
  }
  findById(id) {
    if (this.attrs.id === id) return this;
    for (const child of this.children) {
      const hit = child.findById && child.findById(id);
      if (hit) return hit;
    }
    return null;
  }
}

try {
  execFileSync(join(root, "bin/rupa"), [src, "--target", "wasm32", "-o", wasmPath], {
    stdio: "inherit",
  });
  const appRoot = new FakeNode("div");
  appRoot.attrs.id = "app";
  const out = new FakeNode("pre");
  out.attrs.id = "out";
  const docListeners = new Map();
  const doc = {
    readyState: "loading",
    addEventListener(event, fn) {
      if (!docListeners.has(event)) docListeners.set(event, []);
      docListeners.get(event).push(fn);
    },
    removeEventListener(event, fn) {
      const arr = docListeners.get(event);
      if (!arr) return;
      const i = arr.indexOf(fn);
      if (i >= 0) arr.splice(i, 1);
    },
    dispatchEvent(event) {
      const arr = docListeners.get(event.type) || [];
      for (const fn of arr) fn(event);
    },
    createElement(tag) {
      return new FakeNode(tag);
    },
    createTextNode(text) {
      return new FakeNode("#text", text);
    },
    querySelector(selector) {
      if (selector === "#app") return appRoot;
      return null;
    },
    getElementById(id) {
      if (id === "out") return out;
      return appRoot.findById(id);
    },
  };
  const store = new Map();
  globalThis.document = doc;
  globalThis.localStorage = {
    getItem(k) {
      return store.has(k) ? store.get(k) : null;
    },
    setItem(k, v) {
      store.set(k, String(v));
    },
  };
  globalThis.fetch = async (url) => ({
    ok: true,
    status: 200,
    text: async () => "body:" + url,
  });
  globalThis.location = { pathname: "/", search: "", hash: "", reload() {} };
  globalThis.history = {
    pushState(_s, _t, p) {
      globalThis.location.pathname = p;
    },
    replaceState(_s, _t, p) {
      globalThis.location.pathname = p;
    },
  };

  const template = readFileSync(join(root, "runtime/web/host.js.template"), "utf8");
  const mod = await import(
    "data:text/javascript;base64," + Buffer.from(template).toString("base64")
  );
  const bytes = readFileSync(wasmPath);
  const instance = await mod.instantiate(bytes);
  await new Promise((done) => setTimeout(done, 30));

  const text = out.textContent;
  for (const line of [
    "stored=v",
    "missing=1",
    "nav=/b",
    "timer",
    "micro",
    "fetch=200:body:https://bridge.test/data",
    "abort-id=1",
  ]) {
    if (!text.includes(line)) throw new Error("output hilang: " + line + "\n" + text);
  }
  if (text.includes("cancelled="))
    throw new Error("netAbort tidak membatalkan handler\n" + text);
  const box = appRoot.findById("box");
  if (!box) throw new Error("node box tidak ditemukan di DOM");
  if (box.checked !== true) throw new Error("domSetProp checked tidak boolean true");
  if (!box.focused) throw new Error("domFocus tidak dipanggil");
  if (!box.scrolled) throw new Error("domScrollIntoView tidak dipanggil");
  if (appRoot.children.includes(box) === false) throw new Error("box tidak di root");
  if (box.children.some((c) => c.tag === "span"))
    throw new Error("domRemove span gagal");
  const child = box.children.find((c) => c.isText);
  if (!child || child.textContent !== "y")
    throw new Error("batch/domSetText gagal: " + (child && child.textContent));

  // Event delegation: tidak ada listener per node, satu listener di root.
  if ((box.listeners.get("click") || []).length !== 0)
    throw new Error("listener per node masih terpasang");
  const docClicks = docListeners.get("click") || [];
  if (docClicks.length !== 1)
    throw new Error("listener root click tidak tepat: " + docClicks.length);
  doc.dispatchEvent({ type: "click", target: box });
  if (child.textContent !== "clicked")
    throw new Error("event click tidak mengubah DOM: " + child.textContent);
  if (!out.textContent.includes("click=1"))
    throw new Error("output click hilang\n" + out.textContent);
  if (store.get("k") !== "v") throw new Error("storageSet/Get gagal");
  if (globalThis.location.pathname !== "/b")
    throw new Error("navReplace gagal: " + globalThis.location.pathname);

  // Binding reaktif: effect, class/attr, form, dispose, dan event DOM.
  const byId = (id) => appRoot.findById(id);
  const bindText = byId("bind-text");
  if (!bindText || bindText.textContent !== "baru")
    throw new Error("bindText/dispose salah: " + (bindText && bindText.textContent));
  const bindAttr = byId("bind-attr");
  if (!bindAttr || "data-kind" in bindAttr.attrs)
    throw new Error("bindAttr null tidak menghapus atribut");
  const bindClass = byId("bind-class");
  const classes = String((bindClass && bindClass.attrs.class) || "").split(/\s+/);
  if (!classes.includes("active") || classes.includes("gone"))
    throw new Error("bindClass salah: " + (bindClass && bindClass.attrs.class));
  const bindInput = byId("bind-input");
  const bindOutput = byId("bind-output");
  if (!bindInput || bindInput.value !== "n2")
    throw new Error("bindValue effect awal salah: " + (bindInput && bindInput.value));
  if (!bindOutput || bindOutput.textContent !== "n2")
    throw new Error("bindText signal salah: " + (bindOutput && bindOutput.textContent));
  const bindDisposed = byId("bind-disposed");
  const bindStaleOut = byId("bind-stale-output");
  if (!bindDisposed || bindDisposed.value !== "awal-stale")
    throw new Error("dispose bindValue masih mengubah value: " + (bindDisposed && bindDisposed.value));
  if (!bindStaleOut || bindStaleOut.textContent !== "b")
    throw new Error("bindText stale salah: " + (bindStaleOut && bindStaleOut.textContent));
  const bindCheck = byId("bind-check");
  const bindCheckOut = byId("bind-check-output");
  if (!bindCheck || bindCheck.checked !== true)
    throw new Error("bindChecked effect awal salah: " + (bindCheck && bindCheck.checked));
  if (!bindCheckOut || bindCheckOut.textContent !== "true")
    throw new Error("bindText boolean salah: " + (bindCheckOut && bindCheckOut.textContent));

  bindInput.value = "dari-user";
  doc.dispatchEvent({ type: "input", target: bindInput });
  if (bindOutput.textContent !== "dari-user")
    throw new Error("event input tidak memperbarui signal: " + bindOutput.textContent);
  bindCheck.checked = false;
  doc.dispatchEvent({ type: "change", target: bindCheck });
  if (bindCheck.checked !== false || bindCheckOut.textContent !== "false")
    throw new Error("event change bindChecked salah: " + bindCheckOut.textContent);
  bindDisposed.value = "hack";
  doc.dispatchEvent({ type: "input", target: bindDisposed });
  if (bindStaleOut.textContent !== "b")
    throw new Error("listener bindValue tidak dilepas: " + bindStaleOut.textContent);
  if (!instance.exports.memory) throw new Error("instance tidak valid");
  console.log("bridge OK (" + text.replace(/\n/g, " | ") + ")");
} finally {
  rmSync(dir, { recursive: true, force: true });
}
