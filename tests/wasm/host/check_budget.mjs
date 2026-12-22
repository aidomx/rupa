// Periksa budget artefak web WASM hasil `rupa go build` di proyek web.
// Usage: node tests/wasm/host/check_budget.mjs [project-dir]
// Default proyek: experiment/webwasm.
import { existsSync, readFileSync, readdirSync, statSync } from "node:fs";
import { dirname, join, resolve } from "node:path";
import { fileURLToPath } from "node:url";
import { gzipSync } from "node:zlib";

const here = dirname(fileURLToPath(import.meta.url));
const root = resolve(here, "../../..");
const project = resolve(root, process.argv[2] || "experiment/webwasm");
const dist = join(project, "dist");

const MAX_BRIDGE_GZIP = 8 * 1024;
const MAX_APP_GZIP = 150 * 1024;

function fail(message) {
  console.error("budget FAIL: " + message);
  process.exitCode = 1;
}

function fnv1aHex(buf) {
  let h = 1469598103934665603n;
  for (const byte of buf) {
    h ^= BigInt(byte);
    h = (h * 1099511628211n) & 0xffffffffffffffffn;
  }
  return h.toString(16).padStart(16, "0");
}

function checkAssets(distDir, manifest, indexHtml) {
  if (!Array.isArray(manifest.assets)) {
    fail("manifest.assets bukan array");
    return;
  }
  if (manifest.assets.length === 0) {
    fail("manifest.assets kosong; asset pipeline tidak menghasilkan file");
    return;
  }
  for (const asset of manifest.assets) {
    const rel = asset && asset.path;
    if (typeof rel !== "string" || !rel.startsWith("assets/") || rel.includes("..")) {
      fail("path asset tidak valid: " + String(rel));
      continue;
    }
    const full = join(distDir, rel);
    if (!existsSync(full)) {
      fail("asset tidak ada di dist: " + rel);
      continue;
    }
    const data = readFileSync(full);
    if (asset.bytes !== data.length)
      fail("bytes asset " + rel + " tidak cocok (" + data.length + ")");
    const hash = fnv1aHex(data);
    if (asset.hash !== hash)
      fail("hash asset " + rel + " tidak cocok (" + hash + ")");
  }
  const css = manifest.assets.find((a) => a && a.path === "assets/style.css");
  if (css) {
    const link =
      '<link rel="stylesheet" href="./assets/style.css?v=' + css.hash + '">';
    if (!indexHtml.includes(link)) fail("index.html tidak menautkan assets/style.css dengan hash");
  }
}

function walkSourceJs(dir, out) {
  for (const name of readdirSync(dir)) {
    if (name === "dist" || name === ".git" || name === "node_modules") continue;
    const path = join(dir, name);
    const st = statSync(path);
    if (st.isDirectory()) walkSourceJs(path, out);
    else if (/\.(js|mjs|cjs)$/.test(name)) out.push(path);
  }
}

const manifestPath = join(dist, "manifest.json");
if (!existsSync(manifestPath)) {
  fail("dist/manifest.json belum ada; jalankan `rupa go build` dulu");
} else {
  const manifest = JSON.parse(readFileSync(manifestPath, "utf8"));
  const wasm = readFileSync(join(dist, manifest.wasm || "app.wasm"));
  const bridge = readFileSync(join(dist, manifest.bridge || "rupa-host.js"));
  const indexHtml = readFileSync(join(dist, manifest.index || "index.html"), "utf8");
  const wasmGzip = gzipSync(wasm).length;
  const bridgeGzip = gzipSync(bridge).length;
  const bridgeText = bridge.toString("utf8");

  if (manifest.format !== "rupa-web-wasm-v1") fail("format manifest tidak dikenal");
  if (manifest.source_js !== 0) fail("manifest source_js=" + manifest.source_js + ", harus 0");
  if (manifest.generated_js !== 1) fail("manifest generated_js=" + manifest.generated_js + ", harus 1");
  if (manifest.dev !== false || manifest.reload !== false)
    fail("manifest build statis harus dev=false dan reload=false");
  if (manifest.wasm_bytes !== wasm.length)
    fail("wasm_bytes manifest tidak cocok dengan file (" + wasm.length + ")");
  if (manifest.bridge_bytes !== bridge.length)
    fail("bridge_bytes manifest tidak cocok dengan file (" + bridge.length + ")");
  if (bridgeGzip >= MAX_BRIDGE_GZIP)
    fail("bridge " + bridgeGzip + " B gzip >= budget " + MAX_BRIDGE_GZIP + " B");
  if (wasmGzip >= MAX_APP_GZIP)
    fail("app.wasm " + wasmGzip + " B gzip >= budget " + MAX_APP_GZIP + " B");
  if (bridgeText.includes("eval("))
    fail("bridge memuat eval(");
  if (bridgeText.includes("Function("))
    fail("bridge memuat Function(");
  if (!bridgeText.includes("WebAssembly.instantiate"))
    fail("bridge tidak meng-instansiasi WASM");
  if (!indexHtml.includes('type="module"'))
    fail("index.html tidak memuat module script");
  if (/<script(?![^>]*src=)/i.test(indexHtml))
    fail("index.html memuat inline script");
  const cspMatch = indexHtml.match(
    /<meta[^>]+http-equiv="Content-Security-Policy"[^>]+content="([^"]+)"/i
  );
  if (!cspMatch) {
    fail("index.html tidak memuat meta Content-Security-Policy");
  } else {
    const csp = cspMatch[1];
    for (const token of [
      "default-src 'self'",
      "script-src 'self' 'wasm-unsafe-eval'",
      "style-src 'self'",
      "object-src 'none'",
      "base-uri 'none'",
    ]) {
      if (!csp.includes(token)) fail("CSP tidak memuat direktif: " + token);
    }
    if (/(^|[\s;])'unsafe-eval'/.test(csp))
      fail("CSP memuat 'unsafe-eval' (JS eval diizinkan)");
  }
  checkAssets(dist, manifest, indexHtml);
  if (!Array.isArray(manifest.capabilities) || manifest.capabilities.length === 0) {
    fail("manifest.capabilities kosong atau bukan array");
  } else {
    let sawWasi = false;
    for (const cap of manifest.capabilities) {
      if (typeof cap !== "string" || !/^(wasi_snapshot_preview1\.(fd_write|proc_exit)|rupa_host\.[a-z_]+)$/.test(cap))
        fail("capability tidak dikenal: " + String(cap));
      if (cap === "wasi_snapshot_preview1.fd_write") sawWasi = true;
    }
    if (!sawWasi) fail("manifest.capabilities tidak mencatat WASI fd_write");
  }

  const sourceJs = [];
  walkSourceJs(project, sourceJs);
  if (sourceJs.length > 0)
    fail("source proyek memuat file JS: " + sourceJs.map((p) => p.slice(root.length + 1)).join(", "));

  if (!process.exitCode) {
    console.log(
      "budget OK: app.wasm " +
        wasm.length +
        " B / " +
        wasmGzip +
        " B gzip (< " +
        MAX_APP_GZIP +
        "), bridge " +
        bridge.length +
        " B / " +
        bridgeGzip +
        " B gzip (< " +
        MAX_BRIDGE_GZIP +
        "), source_js=0, generated_js=1, CSP-safe, capabilities=" +
        (Array.isArray(manifest.capabilities) ? manifest.capabilities.length : 0)
    );
  }
}
