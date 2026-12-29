// Verifikasi host ABI Track B tanpa browser: mock rupa_host + WASI.
// Usage: node tests/wasm/host/run_host.mjs [file.rp]
import { execFileSync } from "node:child_process";
import { readFileSync, mkdtempSync, rmSync } from "node:fs";
import { tmpdir } from "node:os";
import { dirname, join, resolve } from "node:path";
import { fileURLToPath } from "node:url";

const here = dirname(fileURLToPath(import.meta.url));
const root = resolve(here, "../../..");
const src = resolve(here, process.argv[2] || "dom_platform.rp");
const dir = mkdtempSync(join(tmpdir(), "rupa-host-"));
const wasmPath = join(dir, "app.wasm");

try {
  execFileSync(join(root, "bin/rupa"), [src, "--target", "wasm32", "-o", wasmPath], {
    stdio: "inherit",
  });
  try {
    execFileSync("wasm-validate", [wasmPath], { stdio: "inherit" });
  } catch (err) {
    if (err && err.code === "ENOENT") console.log("skip wasm-validate (not installed)");
    else throw err;
  }

  const decoder = new TextDecoder();
  const encoder = new TextEncoder();
  let memory = null;
  let instance = null;
  let exitCode = 0;
  const output = [];
  const calls = [];
  const props = [];
  const checkStates = new Map();
  const classStates = new Map();
  const events = [];
  const storage = new Map();
  let currentPath = "/";
  let nextNode = 1;
  let nextTimer = 1;
  let nextRequest = 1;
  const timers = new Map();

  const str = (ptr, len) =>
    decoder.decode(new Uint8Array(memory.buffer, ptr, len));
  const pairStr = (ptr) => {
    const view = new DataView(memory.buffer);
    const p = view.getUint32(ptr, true);
    const n = view.getUint32(ptr + 4, true);
    return str(p, n);
  };
  const putStr = (text, ptr, cap) => {
    const data = encoder.encode(text);
    const n = Math.min(data.length, cap);
    new Uint8Array(memory.buffer, ptr, n).set(data.subarray(0, n));
    return n;
  };
  const dispatch = (hid) => instance.exports.rupa_dispatch(hid);

  const host = {
    dom_query(ptr, len) {
      calls.push("query:" + str(ptr, len));
      return 100;
    },
    dom_create(ptr, len) {
      const id = nextNode++;
      calls.push("create:" + str(ptr, len) + "=" + id);
      return id;
    },
    dom_create_text(ptr, len) {
      const id = nextNode++;
      calls.push("text:" + str(ptr, len) + "=" + id);
      return id;
    },
    dom_set_text(node, ptr, len) {
      calls.push("set_text:" + node + ":" + str(ptr, len));
    },
    dom_set_attr(node, nptr, nlen, pairPtr) {
      calls.push("set_attr:" + node + ":" + str(nptr, nlen) + "=" + pairStr(pairPtr));
    },
    dom_remove_attr(node, nptr, nlen) {
      calls.push("remove_attr:" + node + ":" + str(nptr, nlen));
    },
    dom_set_prop(node, nptr, nlen, pairPtr) {
      const name = str(nptr, nlen);
      const v = pairStr(pairPtr);
      props.push(name + "=" + v);
      if (name === "checked") checkStates.set(node, v === "true");
      calls.push("prop:" + node + ":" + name + "=" + v);
    },
    dom_get_value(node, outPtr, outCap) {
      calls.push("get_value:" + node);
      return putStr("nilai-input", outPtr, outCap);
    },
    dom_get_checked(node) {
      calls.push("get_checked:" + node);
      if (!checkStates.has(node)) return -1;
      return checkStates.get(node) ? 1 : 0;
    },
    dom_toggle_class(node, nptr, nlen, on) {
      const name = str(nptr, nlen);
      const enabled = on !== 0;
      const classes = classStates.get(node) || new Set();
      if (enabled) classes.add(name);
      else classes.delete(name);
      classStates.set(node, classes);
      calls.push("toggle_class:" + node + ":" + name + "=" + enabled);
    },
    dom_append(parent, child) {
      calls.push("append:" + parent + ":" + child);
    },
    dom_insert_before(parent, child, ref) {
      calls.push("insert_before:" + parent + ":" + child + ":" + ref);
    },
    dom_remove(node) {
      calls.push("remove:" + node);
    },
    dom_move(parent, node, ref) {
      calls.push("move:" + parent + ":" + node + ":" + ref);
    },
    dom_add_event(node, eptr, elen, hid) {
      events.push({ node, event: str(eptr, elen), hid });
    },
    dom_remove_event(node, eptr, elen) {
      const ev = str(eptr, elen);
      for (let i = events.length - 1; i >= 0; i--) {
        if (events[i].node === node && events[i].event === ev) events.splice(i, 1);
      }
    },
    dom_focus(node) {
      calls.push("focus:" + node);
    },
    dom_scroll_into_view(node) {
      calls.push("scroll:" + node);
    },
    dom_batch_begin() {
      calls.push("batch_begin");
    },
    dom_batch_end() {
      calls.push("batch_end");
    },
    log_write(level, ptr, len) {
      calls.push("log:" + level + ":" + str(ptr, len));
    },
    storage_get(kptr, klen, outPtr, outCap) {
      const key = str(kptr, klen);
      if (!storage.has(key)) return -1;
      return putStr(storage.get(key), outPtr, outCap);
    },
    storage_set(kptr, klen, vptr, vlen) {
      storage.set(str(kptr, klen), str(vptr, vlen));
    },
    nav_push(ptr, len) {
      calls.push("nav_push:" + str(ptr, len));
      currentPath = str(ptr, len);
    },
    nav_replace(ptr, len) {
      calls.push("nav_replace:" + str(ptr, len));
      currentPath = str(ptr, len);
    },
    nav_current(outPtr, outCap) {
      return putStr(currentPath, outPtr, outCap);
    },
    env_now_ms() {
      return 1700000000000;
    },
    env_random() {
      return 0.25;
    },
    timer_set(delay, hid) {
      const id = nextTimer++;
      const handle = setTimeout(() => {
        timers.delete(id);
        dispatch(hid);
      }, delay);
      timers.set(id, handle);
      return id;
    },
    timer_clear(id) {
      const handle = timers.get(id);
      if (handle !== undefined) clearTimeout(handle);
      timers.delete(id);
    },
    queue_microtask(hid) {
      queueMicrotask(() => dispatch(hid));
    },
    net_fetch(urlPtr, urlLen, hid) {
      const url = str(urlPtr, urlLen);
      const id = nextRequest++;
      setTimeout(() => {
        const data = encoder.encode("body:" + url);
        const ptr = instance.exports.rupa_alloc(data.length || 1);
        if (data.length) new Uint8Array(memory.buffer, ptr, data.length).set(data);
        instance.exports.rupa_resume(hid, 200, ptr, data.length);
      }, 0);
      return id;
    },
    net_abort(id) {
      calls.push("net_abort:" + id);
    },
  };

  const imports = {
    wasi_snapshot_preview1: {
      fd_write(fd, iovsPtr, iovsLen, nwrittenPtr) {
        const view = new DataView(memory.buffer);
        let written = 0;
        for (let i = 0; i < iovsLen; i++) {
          const base = iovsPtr + i * 8;
          const ptr = view.getUint32(base, true);
          const len = view.getUint32(base + 4, true);
          output.push(str(ptr, len));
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

  const result = await WebAssembly.instantiate(readFileSync(wasmPath), imports);
  instance = result.instance;
  memory = instance.exports.memory;
  instance.exports._start();

  const click = events.find((e) => e.event === "click");
  if (!click) throw new Error("handler click tidak terdaftar di host");
  dispatch(click.hid);
  await new Promise((done) => setTimeout(done, 30));

  const text = output.join("");
  const expected = [
    "stored=v",
    "checked=true",
    "value=nilai-input",
    "missing=1",
    "nav=/b",
    "now=1",
    "random=1",
    "click=1",
    "start-done",
    "micro",
    "timer",
    "fetch=200:body:https://host.test/a",
  ];
  for (const line of expected) {
    if (!text.includes(line)) throw new Error("output hilang: " + line + "\n" + text);
  }
  if (text.includes("bad")) throw new Error("handler terlarang dipanggil\n" + text);
  const need = [
    "query:#app",
    "create:div=1",
    "append:100:1",
    "set_attr:1:data-x=1",
    "prop:1:hidden=false",
    "prop:1:hidden=true",
    "prop:1:checked=true",
    "get_checked:1",
    "toggle_class:1:active=true",
    "toggle_class:1:ready=false",
    "toggle_class:1:ready=true",
    "create:span=3",
    "insert_before:1:2:3",
    "move:100:1:0",
    "focus:1",
    "scroll:1",
    "batch_begin",
    "batch_end",
    "set_text:2:batch",
    "set_attr:1:title=t",
    "remove:3",
    "log:2:pesan",
    "nav_push:/a",
    "nav_replace:/b",
    "get_value:1",
  ];
  for (const item of need) {
    if (!calls.includes(item)) throw new Error("call hilang: " + item + "\n" + calls.join("\n"));
  }
  if (props.join(",") !== "hidden=false,hidden=true,checked=true")
    throw new Error("prop tidak sesuai: " + props.join(","));
  const boxClasses = [...(classStates.get(1) || [])].sort().join(",");
  if (boxClasses !== "active,ready")
    throw new Error("class toggle tidak sesuai: " + boxClasses);
  console.log("host ABI OK (" + calls.length + " call, " + output.length + " write)");
  process.exitCode = exitCode;
} finally {
  rmSync(dir, { recursive: true, force: true });
}
