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
    `result = domText("unset")\nscope = { title: "Test", visible: true, kind: "ok", items: [{ id: 1, name: "one", done: true }, { id: 2, name: "two", done: true }, { id: 3, name: "three", done: false }] }\nsetDone(id) { domSetText(result, toString(id)) }\nshow() { domSetText(result, scope.title) }\nshowFlag() { domSetText(result, toString(scope.visible)) }\n@onclick:priority
priorityHandler(e: Event) { domSetText(result, "marker") }
@onclick:markerOnly
markerOnlyHandler(e: Event) { domSetText(result, "marker-only") }
root = domCreate("div")\nrpx_page(root, scope)\n`,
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

const markerOnly = createProject(
  `<button id="@markerOnly">Marker only</button>`,
);
const priority = createProject(
  `<button id="@priority" on:click="setDone(20)">Priority</button>`,
);
const priorityBaseline = createProject(
  `<button id="@priority">Priority</button>`,
);
const valid = createProject(
  `<main class="panel {{kind}}" class:active="visible" title="{{missing}}" if="visible"><h1>{{title}}</h1><button on:click="setDone(10)">Done</button><button id="@priority" on:click="setDone(20)">Priority</button><button id="@markerOnly">Marker only</button><input bind:value="title"><input type="checkbox" bind:checked="visible"><button on:click="show()">Show</button><button on:click="showFlag()">Flag</button><ul><li repeat="items" if="item.done" key="item.id" class="row {{item.name}}" on:click="setDone(item.id)">{{item.name}} {{@index}} {{@first}} {{@last}}</li></ul><include src="badge.rpx"/></main>`,
);
const invalid = createProject(`<div>{{{raw}}}</div>`);

try {
  const markerBuild = buildProject(markerOnly);
  assert.equal(markerBuild.status, 0, `${markerBuild.stdout}\n${markerBuild.stderr}`);
  const markerWasm = readFileSync(join(markerOnly, "dist/app.wasm"));
  assert.equal(markerWasm.subarray(0, 4).toString("hex"), "0061736d");
  const markerImports = WebAssembly.Module.imports(
    new WebAssembly.Module(markerWasm),
  );
  assert.ok(
    markerImports.some(({ name }) => name === "dom_add_event"),
    `${markerBuild.stdout}\n${markerBuild.stderr}`,
  );

  const priorityBuild = buildProject(priority);
  assert.equal(priorityBuild.status, 0, `${priorityBuild.stdout}\n${priorityBuild.stderr}`);
  const baselineBuild = buildProject(priorityBaseline);
  assert.equal(
    baselineBuild.status,
    0,
    `${baselineBuild.stdout}\n${baselineBuild.stderr}`,
  );
  const priorityWasm = readFileSync(join(priority, "dist/app.wasm"));
  const priorityImports = WebAssembly.Module.imports(
    new WebAssembly.Module(priorityWasm),
  );
  assert.ok(
    priorityImports.some(({ name }) => name === "dom_add_event"),
    `${priorityBuild.stdout}\n${priorityBuild.stderr}`,
  );
  assert.deepEqual(
    priorityWasm,
    readFileSync(join(priorityBaseline, "dist/app.wasm")),
  );

  const good = buildProject(valid);
  assert.equal(good.status, 0, `${good.stdout}\n${good.stderr}`);
  const wasm = readFileSync(join(valid, "dist/app.wasm"));
  assert.equal(wasm.subarray(0, 4).toString("hex"), "0061736d");

  const bad = buildProject(invalid);
  assert.match(`${bad.stdout}\n${bad.stderr}`, /raw.*not supported/i);
  console.log("WASM .rpx codegen OK");
} finally {
  rmSync(valid, { recursive: true, force: true });
  rmSync(markerOnly, { recursive: true, force: true });
  rmSync(priority, { recursive: true, force: true });
  rmSync(priorityBaseline, { recursive: true, force: true });
  rmSync(invalid, { recursive: true, force: true });
}
