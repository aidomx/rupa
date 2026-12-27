// Build a temporary web project to exercise .rpx source expansion.
// Usage: node tests/wasm/host/run_rpx_codegen.mjs
import assert from "node:assert/strict";
import { spawnSync } from "node:child_process";
import { mkdtempSync, mkdirSync, readFileSync, rmSync, writeFileSync } from "node:fs";
import { tmpdir } from "node:os";
import { dirname, join, resolve } from "node:path";
import { fileURLToPath } from "node:url";

const here = dirname(fileURLToPath(import.meta.url));
const root = resolve(here, "../../..");
const rupa = join(root, "bin/rupa");

function createProject(template) {
  const dir = mkdtempSync(join(tmpdir(), "rupa-rpx-codegen-"));
  mkdirSync(join(dir, "app"), { recursive: true });
  mkdirSync(join(dir, "res/view"), { recursive: true });
  writeFileSync(
    join(dir, ".spec"),
    `root: .\nname: rpx-test\nauthor: -\nversion: "1.0"\ntarget: web\nwasm: true\narch: unknown\ndebug: true\nrelease: false\n`,
  );
  writeFileSync(
    join(dir, "app/client.rp"),
    `result = domText("unset")\nscope = { title: "Test", visible: true, kind: "ok", items: [{ id: 1, name: "one", done: true }, { id: 2, name: "two", done: true }, { id: 3, name: "three", done: false }] }\nsetDone(id) { domSetText(result, toString(id)) }\nshow() { domSetText(result, scope.title) }\nshowFlag() { domSetText(result, toString(scope.visible)) }\nroot = domCreate("div")\nrpx_page(root, scope)\n`,
  );
  writeFileSync(join(dir, "app/main.rp"), "pub main() { return null }\n");
  writeFileSync(join(dir, "res/view/page.rpx"), template);
  writeFileSync(join(dir, "res/view/badge.rpx"), `<small>{{title}}</small>`);
  return dir;
}

function buildProject(dir) {
  return spawnSync(rupa, ["go", "build"], {
    cwd: dir,
    encoding: "utf8",
    timeout: 120_000,
  });
}

const valid = createProject(
  `<main class="panel {{kind}}" class:active="visible" title="{{missing}}" if="visible"><h1>{{title}}</h1><button on:click="setDone(10)">Done</button><input bind:value="title"><input type="checkbox" bind:checked="visible"><button on:click="show()">Show</button><button on:click="showFlag()">Flag</button><ul><li repeat="items" if="item.done" key="item.id" class="row {{item.name}}" on:click="setDone(item.id)">{{item.name}} {{@index}} {{@first}} {{@last}}</li></ul><include src="badge.rpx"/></main>`,
);
const invalid = createProject(`<div>{{{raw}}}</div>`);

try {
  const good = buildProject(valid);
  assert.equal(good.status, 0, `${good.stdout}\n${good.stderr}`);
  const wasm = readFileSync(join(valid, "dist/app.wasm"));
  assert.equal(wasm.subarray(0, 4).toString("hex"), "0061736d");

  class FakeNode {
    constructor(tag, text = "") {
      this.tag = tag;
      this.textContent = text;
      this.children = [];
      this.attrs = {};
      this.parentNode = null;
      this.value = "";
      this.checked = false;
    }
    setAttribute(name, value) {
      this.attrs[name] = String(value);
    }
    removeAttribute(name) {
      delete this.attrs[name];
    }
    appendChild(child) {
      child.parentNode = this;
      this.children.push(child);
      return child;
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
  }
  const created = [];
  const listeners = new Map();
  const out = new FakeNode("pre");
  globalThis.document = {
    readyState: "loading",
    createElement(tag) {
      const node = new FakeNode(tag);
      created.push(node);
      return node;
    },
    createTextNode(text) {
      const node = new FakeNode("#text", text);
      created.push(node);
      return node;
    },
    addEventListener(name, fn) {
      listeners.set(name, fn);
    },
    getElementById(id) {
      return id === "out" ? out : null;
    },
  };
  const bridgeText = readFileSync(join(valid, "dist/rupa-host.js"), "utf8");
  const bridge = await import(
    `data:text/javascript;base64,${Buffer.from(bridgeText).toString("base64")}`
  );
  await bridge.instantiate(wasm);
  const rootNode = created.find((node) => node.tag === "div");
  assert.ok(rootNode);
  const main = rootNode.children[0];
  assert.equal(main.tag, "main");
  assert.equal(main.attrs.class, "panel ok active");
  assert.equal(Object.hasOwn(main.attrs, "title"), false);
  assert.equal(main.children[0].children[0].textContent, "Test");
  const list = main.children.find((node) => node.tag === "ul");
  assert.equal(list.children.length, 2);
  assert.equal(list.children[0].attrs.class, "row one");
  assert.equal(list.children[0].attrs["data-key"], "1");
  assert.equal(list.children[0].children[0].textContent, "one 0 true false");
  assert.equal(list.children[1].children[0].textContent, "two 1 false false");
  assert.equal(main.children.at(-1).tag, "small");
  assert.equal(main.children.at(-1).children[0].textContent, "Test");
  assert.equal(typeof listeners.get("click"), "function");
  listeners.get("click")({ target: main.children[1] });
  assert.equal(created[0].textContent, "10");
  listeners.get("click")({ target: list.children[0] });
  assert.equal(created[0].textContent, "1");
  listeners.get("click")({ target: list.children[1] });
  assert.equal(created[0].textContent, "2");

  const input = main.children.find((node) => node.tag === "input");
  const checkbox = main.children.filter((node) => node.tag === "input")[1];
  assert.equal(input.value, "Test");
  assert.equal(checkbox.checked, true);
  input.value = "Changed";
  listeners.get("input")({ target: input });
  const showBtn = main.children.find(
    (node) => node.tag === "button" && node.children[0]?.textContent === "Show"
  );
  const flagBtn = main.children.find(
    (node) => node.tag === "button" && node.children[0]?.textContent === "Flag"
  );
  listeners.get("click")({ target: showBtn });
  assert.equal(created[0].textContent, "Changed");
  checkbox.checked = false;
  listeners.get("change")({ target: checkbox });
  listeners.get("click")({ target: flagBtn });
  assert.equal(created[0].textContent, "false");
  assert.equal(out.textContent, "");

  const bad = buildProject(invalid);
  assert.notEqual(bad.status, 0, `${bad.stdout}\n${bad.stderr}`);
  assert.match(`${bad.stdout}\n${bad.stderr}`, /raw.*not supported/i);
  console.log("WASM .rpx codegen OK");
} finally {
  rmSync(valid, { recursive: true, force: true });
  rmSync(invalid, { recursive: true, force: true });
}
