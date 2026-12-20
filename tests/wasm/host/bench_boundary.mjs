// Ukur biaya boundary WASM -> host di Node (mock rupa_host).
// Bandingkan loop kosong (bench_loop.rp) dengan loop yang memanggil
// domSetText 100000 kali (bench_boundary.rp). Selisih / 100000 = ns/call.
// Usage: node tests/wasm/host/bench_boundary.mjs
import { execFileSync } from "node:child_process";
import { readFileSync, mkdtempSync, rmSync } from "node:fs";
import { tmpdir } from "node:os";
import { dirname, join, resolve } from "node:path";
import { fileURLToPath } from "node:url";

const here = dirname(fileURLToPath(import.meta.url));
const root = resolve(here, "../../..");
const dir = mkdtempSync(join(tmpdir(), "rupa-bench-"));
const N = 100000;
const RUNS = 7;

function build(name) {
  const src = join(here, name);
  const out = join(dir, name.replace(/\.rp$/, ".wasm"));
  execFileSync(join(root, "bin/rupa"), [src, "--target", "wasm32", "-o", out], {
    stdio: "inherit",
  });
  return out;
}

function imports() {
  let calls = 0;
  const host = new Proxy(
    {},
    {
      get: () => () => {
        calls++;
        return 0;
      },
    }
  );
  return {
    imports: {
      wasi_snapshot_preview1: {
        fd_write() {
          return 0;
        },
        proc_exit() {},
      },
      rupa_host: host,
    },
    getCalls: () => calls,
  };
}

async function measure(wasmPath) {
  const bytes = readFileSync(wasmPath);
  const times = [];
  let setText = 0;
  for (let i = 0; i < RUNS; i++) {
    const { imports: imp } = imports();
    const { instance } = await WebAssembly.instantiate(bytes, imp);
    const start = process.hrtime.bigint();
    instance.exports._start();
    const end = process.hrtime.bigint();
    times.push(Number(end - start));
  }
  times.sort((a, b) => a - b);
  return { medianNs: times[Math.floor(times.length / 2)], times };
}

const loopWasm = build("bench_loop.rp");
const boundWasm = build("bench_boundary.rp");
const loop = await measure(loopWasm);
const bound = await measure(boundWasm);
const deltaNs = bound.medianNs - loop.medianNs;
const perCallNs = deltaNs / N;
console.log(
  `boundary bench: loop=${(loop.medianNs / 1e6).toFixed(2)} ms, ` +
    `with-host=${(bound.medianNs / 1e6).toFixed(2)} ms, ` +
    `delta=${(deltaNs / 1e6).toFixed(2)} ms, per-call=${perCallNs.toFixed(1)} ns`
);
rmSync(dir, { recursive: true, force: true });
