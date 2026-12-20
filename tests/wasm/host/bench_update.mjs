// Ukur biaya pembuatan + update 10.000 baris DOM lewat Track B di Node
// dengan mock rupa_host (no-op). Waktu tiap fase diambil dari nowMs() host
// yang memakai process.hrtime.bigint(); median dari 7 run.
// Usage: node tests/wasm/host/bench_update.mjs
import { execFileSync } from "node:child_process";
import { readFileSync, mkdtempSync, rmSync } from "node:fs";
import { tmpdir } from "node:os";
import { dirname, join, resolve } from "node:path";
import { fileURLToPath } from "node:url";

const here = dirname(fileURLToPath(import.meta.url));
const root = resolve(here, "../../..");
const dir = mkdtempSync(join(tmpdir(), "rupa-bench-update-"));
const src = join(here, "bench_update.rp");
const wasm = join(dir, "bench_update.wasm");
const RUNS = 7;
const ROWS = 10000;

execFileSync(join(root, "bin/rupa"), [src, "--target", "wasm32", "-o", wasm], {
  stdio: "inherit",
});

const bytes = readFileSync(wasm);
const decoder = new TextDecoder();

function makeHost() {
  const origin = process.hrtime.bigint();
  const now = () => Number(process.hrtime.bigint() - origin) / 1e6;
  const counts = { create: 0, text: 0, append: 0, setText: 0 };
  let nextNode = 1;
  const base = {
    dom_query() {
      return 1;
    },
    dom_create() {
      counts.create++;
      return nextNode++;
    },
    dom_create_text() {
      counts.text++;
      return nextNode++;
    },
    dom_append() {
      counts.append++;
    },
    dom_set_text() {
      counts.setText++;
    },
    env_now_ms() {
      return now();
    },
  };
  const host = new Proxy(base, {
    get(target, prop) {
      if (prop in target) return target[prop];
      return () => 0;
    },
  });
  return { host, counts };
}

function median(values) {
  const sorted = [...values].sort((a, b) => a - b);
  return sorted[Math.floor(sorted.length / 2)];
}

async function measure() {
  const createMs = [];
  const updateMs = [];
  let totalCalls = 0;
  for (let run = 0; run < RUNS; run++) {
    let out = "";
    const { host, counts } = makeHost();
    const imports = {
      wasi_snapshot_preview1: {
        fd_write(fd, iovsPtr, iovsLen, nwrittenPtr) {
          const view = new DataView(memory.buffer);
          let written = 0;
          for (let i = 0; i < iovsLen; i++) {
            const base = iovsPtr + i * 8;
            const ptr = view.getUint32(base, true);
            const len = view.getUint32(base + 4, true);
            out += decoder.decode(new Uint8Array(memory.buffer, ptr, len));
            written += len;
          }
          view.setUint32(nwrittenPtr, written, true);
          return 0;
        },
        proc_exit() {},
      },
      rupa_host: host,
    };
    const { instance } = await WebAssembly.instantiate(bytes, imports);
    const memory = instance.exports.memory;
    instance.exports._start();
    const m = /create-ms=([0-9.]+)\s+update-ms=([0-9.]+)/.exec(out);
    if (!m) throw new Error("output benchmark tidak dikenali: " + out);
    if (
      counts.create !== ROWS ||
      counts.text !== ROWS ||
      counts.append !== ROWS * 2 ||
      counts.setText !== ROWS
    ) {
      throw new Error("jumlah panggilan host tidak sesuai: " + JSON.stringify(counts));
    }
    createMs.push(Number(m[1]));
    updateMs.push(Number(m[2]));
    totalCalls = counts.create + counts.text + counts.append + counts.setText;
  }
  return { create: median(createMs), update: median(updateMs), totalCalls };
}

try {
  const r = await measure();
  console.log(
    `update bench (${ROWS} baris, ${r.totalCalls} call host): ` +
      `create=${r.create.toFixed(2)} ms, update=${r.update.toFixed(2)} ms, ` +
      `total=${(r.create + r.update).toFixed(2)} ms`
  );
} finally {
  rmSync(dir, { recursive: true, force: true });
}
