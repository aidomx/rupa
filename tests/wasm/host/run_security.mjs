// Verifikasi sanitasi DOM bridge generated terhadap input berbahaya.
// Usage: node tests/wasm/host/run_security.mjs
import { execFileSync } from "node:child_process";
import { readFileSync, mkdtempSync, rmSync } from "node:fs";
import { tmpdir } from "node:os";
import { dirname, join, resolve } from "node:path";
import { fileURLToPath } from "node:url";

const here = dirname(fileURLToPath(import.meta.url));
const root = resolve(here, "../../..");
const src = join(here, "bridge_security.rp");
const dir = mkdtempSync(join(tmpdir(), "rupa-security-"));
const wasmPath = join(dir, "app.wasm");

class FakeNode {
  constructor(tag, text) {
    this.tag = tag;
    this.textContent = text ?? "";
    this.parentNode = null;
    this.children = [];
    this.attrs = {};
  }
  appendChild(child) {
    child.parentNode = this;
    this.children.push(child);
    return child;
  }
  setAttribute(name, value) {
    this.attrs[name] = String(value);
  }
  removeAttribute(name) {
    delete this.attrs[name];
  }
}

try {
  execFileSync(join(root, "bin/rupa"), [src, "--target", "wasm32", "-o", wasmPath], {
    stdio: "inherit",
  });
  const created = [];
  const appRoot = new FakeNode("div");
  const out = new FakeNode("pre");
  const doc = {
    readyState: "loading",
    addEventListener() {},
    removeEventListener() {},
    createElement(tag) {
      created.push(tag);
      return new FakeNode(tag);
    },
    createTextNode(text) {
      return new FakeNode("#text", text);
    },
    querySelector(selector) {
      return selector === "#app" ? appRoot : null;
    },
    getElementById(id) {
      return id === "out" ? out : null;
    },
  };
  globalThis.document = doc;
  globalThis.localStorage = { getItem: () => null, setItem() {} };
  globalThis.location = { pathname: "/", search: "", hash: "", reload() {} };
  globalThis.history = { pushState() {}, replaceState() {} };

  const template = readFileSync(join(root, "runtime/web/host.js.template"), "utf8");
  const mod = await import(
    "data:text/javascript;base64," + Buffer.from(template).toString("base64")
  );
  const bytes = readFileSync(wasmPath);
  const instance = await mod.instantiate(bytes);
  await new Promise((done) => setTimeout(done, 20));

  const text = out.textContent;
  for (const line of ["script=1", "iframe=1"]) {
    if (!text.includes(line)) throw new Error("output hilang: " + line + "\n" + text);
  }
  for (const tag of ["script", "iframe"]) {
    if (created.includes(tag)) throw new Error("tag berbahaya dibuat: " + tag);
  }
  if ("onclick" in appRoot.attrs) throw new Error("atribut onclick lolos");
  if ("style" in appRoot.attrs) throw new Error("atribut style lolos");
  if (appRoot.attrs["data-ok"] !== "yes") throw new Error("atribut aman hilang");
  if (appRoot.innerHTML !== undefined) throw new Error("properti innerHTML lolos");
  if (appRoot.textContent !== "aman") throw new Error("textContent aman gagal");

  const link = appRoot.children.find((n) => n.tag === "a");
  if (!link) throw new Error("link tidak ditemukan");
  if (link.attrs.href !== "https://example.test/ok")
    throw new Error("href aman/sanitasi salah: " + link.attrs.href);

  const img = appRoot.children.find((n) => n.tag === "img");
  if (!img) throw new Error("img tidak ditemukan");
  const expectedSrc = "data:image/png;base64,iVBORw0KGgo=";
  if (img.attrs.src !== expectedSrc)
    throw new Error("src image data aman/sanitasi salah: " + img.attrs.src);

  const safe = appRoot.children.find((n) => n.tag === "div");
  if (!safe) throw new Error("div aman tidak ditemukan");
  if (safe.textContent !== "<img src=x onerror=alert(4)>")
    throw new Error("textContent tidak dipakai untuk teks: " + safe.textContent);
  if (safe.children.length !== 0) throw new Error("teks berubah menjadi elemen");
  if (!text.includes("unsafe DOM tag: script"))
    throw new Error("error sanitasi tag tidak dilaporkan\n" + text);
  if (!text.includes("unsafe DOM URL: href"))
    throw new Error("error sanitasi URL tidak dilaporkan\n" + text);
  if (!instance.exports.memory) throw new Error("instance tidak valid");
  console.log("security OK (tag/attr/prop/URL berbahaya ditolak)");
} finally {
  rmSync(dir, { recursive: true, force: true });
}
