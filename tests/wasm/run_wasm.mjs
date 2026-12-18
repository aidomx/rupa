// Jalankan module .wasm hasil backend WASM Rupa dengan runtime WASI.
// Usage: node tests/wasm/run_wasm.mjs <file.wasm>
import { readFileSync } from "node:fs";
import { WASI } from "node:wasi";

const wasmPath = process.argv[2];
if (!wasmPath) {
  console.error("usage: node tests/wasm/run_wasm.mjs <file.wasm>");
  process.exit(2);
}

const wasi = new WASI({
  version: "preview1",
  args: [],
  env: {},
  preopens: {},
});
const { instance } = await WebAssembly.instantiate(
  readFileSync(wasmPath),
  wasi.getImportObject()
);
process.exitCode = wasi.start(instance);
