// Baseline Node.js untuk view engine Rupa (sintaks .rpx).
//
// Tujuan: pembanding "berapa cepat runtime lain mengerjakan pekerjaan
// yang SAMA" — bukan mock. Parser di bawah memindai HTML sungguhan dan
// mengenali semua direktif yang dipakai engine Rupa:
//
//   {{path}}         teks, auto-escape
//   {{{path}}}       HTML mentah
//   repeat="slot"    elemen digandakan per item (scope item + @index)
//   if="path"        elemen dibuang bila falsy; if="!path" negasi
//   \{{              literal
//
// Implementasinya idiomatik (satu pass parse, array parts + join, scope
// lewat prototype chain) — angka di sini adalah target yang wajar untuk
// runtime JavaScript, bukan hasil micro-optimisasi khusus benchmark.
//
// Pakai:
//   node node_bench.js [n] [template.rpx]
//   RUPA_TPL=/path/tpl.rpx node node_bench.js 5000
//   node node_bench.js 2000 --dump     (tulis HTML hasil ke samping script)

import fs from 'node:fs';
import path from 'node:path';
import crypto from 'node:crypto';
import { fileURLToPath } from 'node:url';
import { performance } from 'node:perf_hooks';

const HERE = path.dirname(fileURLToPath(import.meta.url));
const argv = process.argv.slice(2);
const DUMP = argv.includes('--dump');
const positional = argv.filter((a) => a !== '--dump');
const N = Number(positional[0] || process.env.RUPA_N || 2000);
const TPL_PATH =
  positional[1] ||
  process.env.RUPA_TPL ||
  '/home/aidomx/rupa/examples/web/res/pages/landing.rpx';

if (!Number.isFinite(N) || N <= 0) {
  console.error(`n tidak valid: ${positional[0]}`);
  process.exit(2);
}

const TEMPLATE = fs.readFileSync(TPL_PATH, 'utf8');

// ============================ parse ============================
// Satu pass: bangun pohon elemen dari offset sumber (tanpa menyalin body
// per elemen, supaya parse murni O(n)).
function parse(src) {
  const root = {
    tag: 'div',
    tagLower: 'div',
    open: '<div>',
    name: '',
    children: [],
    parent: null,
    lt: -1,
    cs: 0,
    ce: src.length,
    htmlEnd: src.length,
    html: '',
    baseOpen: null,
  };
  const stack = [root];
  let pos = 0;

  while (pos < src.length) {
    const lt = src.indexOf('<', pos);
    if (lt < 0) break;

    if (src.startsWith('<!--', lt)) {
      const end = src.indexOf('-->', lt);
      if (end < 0) break;
      pos = end + 3;
      continue;
    }

    const gt = src.indexOf('>', lt);
    if (gt < 0) break;

    const raw = src.slice(lt, gt + 1);

    if (raw[1] === '/') {
      const name = raw.slice(2, -1).trim().toLowerCase().split(/\s+/)[0];
      for (let i = stack.length - 1; i > 0; i--) {
        if (stack[i].tagLower === name) {
          const el = stack[i];
          el.ce = lt;
          el.htmlEnd = gt + 1;
          el.html = src.slice(el.lt, gt + 1);
          stack.length = i;
          break;
        }
      }
      pos = gt + 1;
      continue;
    }

    const nameMatch = /^<([A-Za-z][^\s/>]*)/.exec(raw);
    if (!nameMatch) {
      pos = gt + 1;
      continue;
    }

    const tag = nameMatch[1];
    const idMatch = /\sid="@([^"]*)"/.exec(raw);
    const el = {
      tag,
      tagLower: tag.toLowerCase(),
      open: raw,
      name: idMatch ? idMatch[1] : '',
      children: [],
      parent: stack[stack.length - 1],
      lt,
      cs: gt + 1,
      ce: gt + 1,
      htmlEnd: gt + 1,
      html: '',
      baseOpen: null,
    };
    el.parent.children.push(el);

    if (raw.endsWith('/>')) {
      el.html = raw;
    } else {
      stack.push(el);
    }
    pos = gt + 1;
  }

  // Tag yang tidak pernah ditutup: body sampai akhir dokumen.
  for (let i = 1; i < stack.length; i++) {
    const el = stack[i];
    el.ce = src.length;
    el.htmlEnd = src.length;
    el.html = src.slice(el.lt, src.length);
  }

  return root;
}

// ============================ helpers ============================
function attrValue(tag, name) {
  const needle = `${name}="`;
  let k = tag.indexOf(' ' + needle);
  if (k < 0) k = tag.indexOf('\n' + needle);
  if (k < 0) return '';
  const start = tag.indexOf(needle, k) + needle.length;
  const q = tag.indexOf('"', start);
  return q < 0 ? '' : tag.slice(start, q);
}

// Tag void: tidak punya body dan tidak boleh ditutup.
const VOID_TAGS = new Set([
  'area', 'base', 'br', 'col', 'embed', 'hr', 'img', 'input', 'link',
  'meta', 'param', 'source', 'track', 'wbr',
]);

function stripAttr(tag, name) {
  const re = new RegExp(`\\s${name}="[^"]*"`);
  return tag.replace(re, '');
}

function escapeHtml(s) {
  return s
    .replace(/&/g, '&amp;')
    .replace(/</g, '&lt;')
    .replace(/>/g, '&gt;')
    .replace(/"/g, '&quot;')
    .replace(/'/g, '&#39;');
}

function scalar(v) {
  if (v === null || v === undefined) return '';
  const t = typeof v;
  if (t === 'string') return v;
  if (t === 'number' || t === 'boolean') return String(v);
  return '';
}

function truthy(v) {
  if (v === null || v === undefined) return false;
  if (typeof v === 'boolean') return v;
  if (typeof v === 'string') return v.length > 0;
  if (typeof v === 'number') return v !== 0;
  if (Array.isArray(v)) return v.length > 0;
  return true;
}

// path bertitik; jatuh ke scope induk (prototype chain) bila tidak ada.
function resolve(scope, p) {
  if (!scope) return null;
  const parts = p.split('.');
  let cur = scope;
  for (const key of parts) {
    if (cur === null || cur === undefined) return null;
    if (typeof cur !== 'object') return null;
    if (!(key in cur)) return null;
    cur = cur[key];
  }
  return cur === undefined ? null : cur;
}

function childScope(item, index, total, parent) {
  const scope = Object.create(parent || null);
  if (item !== null && typeof item === 'object' && !Array.isArray(item)) {
    Object.assign(scope, item);
  } else {
    scope.item = item;
  }
  scope['@value'] = item;
  scope['@index'] = index;
  scope['@first'] = index === 0;
  scope['@last'] = index === total - 1;
  return scope;
}

// ============================ render ============================
const parts = [];

function bind(text, scope) {
  let pos = 0;
  const n = text.length;

  while (pos < n) {
    const k = text.indexOf('{{', pos);
    if (k < 0) {
      parts.push(text.slice(pos));
      return;
    }

    if (k > 0 && text.startsWith('\\{{', k - 1)) {
      parts.push(text.slice(pos, k - 1), '{{');
      pos = k + 2;
      continue;
    }

    parts.push(text.slice(pos, k));

    const isRaw = text.startsWith('{{{', k);
    const openLen = isRaw ? 3 : 2;
    const close = isRaw ? '}}}' : '}}';
    const end = text.indexOf(close, k + openLen);
    if (end < 0) {
      parts.push(text.slice(k));
      return;
    }

    const p = text.slice(k + openLen, end).trim();
    let value = scalar(resolve(scope, p));
    if (!isRaw) value = escapeHtml(value);
    parts.push(value);
    pos = end + close.length;
  }
}

function bindBody(el, scope) {
  let pos = el.cs;
  for (const child of el.children) {
    if (child.lt < el.cs || child.lt >= el.ce) continue;
    if (child.lt > pos) bind(TEMPLATE.slice(pos, child.lt), scope);
    renderNode(child, scope);
    pos = child.htmlEnd;
  }
  if (el.ce > pos) bind(TEMPLATE.slice(pos, el.ce), scope);
}

function renderOnce(el, scope) {
  if (el.baseOpen === null) {
    el.baseOpen = stripAttr(stripAttr(el.open, 'repeat'), 'if');
  }
  bind(el.baseOpen, scope);

  if (el.open.endsWith('/>') || VOID_TAGS.has(el.tagLower)) return;

  const slot = resolve(scope, el.name);
  if (typeof slot === 'string') {
    parts.push(slot);
  } else {
    bindBody(el, scope);
  }
  parts.push(`</${el.tag}>`);
}

function renderNode(el, scope) {
  const ifValue = attrValue(el.open, 'if');
  if (ifValue !== '') {
    let p = ifValue;
    let negate = false;
    if (p.startsWith('!')) {
      negate = true;
      p = p.slice(1).trim();
    }
    const ok = truthy(resolve(scope, p));
    if (negate ? ok : !ok) return;
  }

  const repeat = attrValue(el.open, 'repeat');
  if (repeat !== '') {
    const items = resolve(scope, repeat);
    if (!Array.isArray(items)) return;
    const total = items.length;
    for (let i = 0; i < total; i++) {
      renderOnce(el, childScope(items[i], i, total, scope));
    }
    return;
  }

  renderOnce(el, scope);
}

function renderAll(root, slots) {
  parts.length = 0;
  // root adalah wadah sintetis tanpa tag sendiri: render isinya saja.
  bindBody(root, slots);
  return parts.join('');
}

function renderHtml(source, slots) {
  return renderAll(parse(source), slots);
}

// ============================ data ============================
const features = [
  { no: '01', title: 'Sintaks ringkas', body: 'Assignment, kondisi, dan loop terbaca seperti pseudocode. Tanpa boilerplate untuk memulai.' },
  { no: '02', title: 'Modul bawaan', body: 'fs, os, strings, json, http, net, crypto, datetime, regex, collections — cukup import dari rupa.' },
  { no: '03', title: 'Web tanpa framework', body: 'http.createServer() dipadu view engine marker id=@name. Route _ langsung memakai app/main.rp.' },
  { no: '04', title: 'Class dan objek', body: 'Bungkus state dan perilaku dalam class dengan construct(), lalu pakai dari halaman mana pun.' },
  { no: '05', title: 'Build dengan satria', body: 'Satu Buildfile mengurus kompilasi, link, dan embed stdlib ke dalam binary.' },
  { no: '06', title: 'Dev server hot reload', body: 'rupa go dev memantau app/ dan serve.rp. Simpan file, request berikutnya memakai versi baru.' },
];

const steps = [
  { no: '1', title: 'Pasang satria', body: 'Build tool yang membaca Buildfile dan memilih compiler yang tersedia.', cmd: 'curl -fsSL https://raw.githubusercontent.com/aidomx/satria/main/install.sh | sh' },
  { no: '2', title: 'Tulis program pertama', body: 'Simpan sebagai hello.rp, lalu jalankan dengan binary rupa.', cmd: './bin/rupa hello.rp' },
  { no: '3', title: 'Jalankan proyek web', body: 'Dari folder contoh: route, halaman, dan CSS langsung dilayani dev server.', cmd: 'rupa go dev' },
];

const slots = { features, steps, codeSample: '// hello.rp\nprint("Halo, Rupa!")\n' };

// ============================ benchmark ============================
function measure(label, fn, reps = 5) {
  const runs = [];
  for (let r = 0; r < reps; r++) {
    const t0 = performance.now();
    fn();
    runs.push(performance.now() - t0);
  }
  runs.sort((a, b) => a - b);
  const best = runs[0];
  const median = runs[Math.floor(runs.length / 2)];
  return {
    label,
    best,
    median,
    perIterUs: (best * 1000) / N,
  };
}

function heapMB() {
  if (typeof global.gc === 'function') global.gc();
  return process.memoryUsage().heapUsed / (1024 * 1024);
}

// --- sanity: hasil render harus bersih (tidak ada {{ tersisa) ---
const out = renderHtml(TEMPLATE, slots);
const leftover = out.indexOf('{{');
const digest = crypto.createHash('sha256').update(out).digest('hex').slice(0, 16);

console.log(`template : ${TPL_PATH}`);
console.log(`bytes    : ${TEMPLATE.length} -> ${out.length}`);
console.log(`sha256   : ${digest}`);
console.log(`braces   : ${leftover === -1 ? 'clean' : `TERSISA di ${leftover}`}`);
console.log(`node     : ${process.version}  n=${N}`);

if (leftover !== -1) {
  console.error('\nRender tidak bersih — baseline tidak valid untuk dibandingkan.');
  process.exit(1);
}

if (DUMP) {
  const dumpPath = path.join(HERE, 'landing.node.html');
  const slotsPath = path.join(HERE, 'landing.slots.json');
  fs.writeFileSync(dumpPath, out);
  fs.writeFileSync(slotsPath, JSON.stringify(slots, null, 2));
  console.log(`dump     : ${dumpPath}`);
  console.log(`slots    : ${slotsPath}`);
}

// Warmup: biarkan JIT memanaskan semua jalur sebelum diukur.
for (let i = 0; i < 50; i++) renderHtml(TEMPLATE, slots);

const root = parse(TEMPLATE);
const heapStart = heapMB();
// ============================ cache ============================
// Engine Rupa (per benchmark Rupa) meng-cache parse di dalam
// renderHtml, sehingga renderHtml berulang dengan template sama
// tidak parse ulang. Jalur Node di bawah menyediakan padanannya
// supaya perbandingan setara — cache di-key per string source.
const parseCache = new Map();

function getParsed(source) {
  let root = parseCache.get(source);
  if (!root) {
    root = parse(source);
    parseCache.set(source, root);
  }
  return root;
}

function renderHtmlCached(source, slots) {
  return renderAll(getParsed(source), slots);
}

const results = [
  measure('parse-only', () => {
    for (let i = 0; i < N; i++) parse(TEMPLATE);
  }),
  measure('render-only', () => {
    for (let i = 0; i < N; i++) renderAll(root, slots);
  }),
  measure('renderHtml', () => {
    for (let i = 0; i < N; i++) renderHtml(TEMPLATE, slots);
  }),
  measure('renderHtml-cache', () => {
    for (let i = 0; i < N; i++) renderHtmlCached(TEMPLATE, slots);
  }),
];

const heapEnd = heapMB();

console.log('\nHASIL (terbaik dari 5 run)');
console.log('-'.repeat(58));
for (const r of results) {
  console.log(
    `${r.label.padEnd(12)}: ${r.best.toFixed(1).padStart(8)} ms / ${N} = ${r.perIterUs.toFixed(2)} us/render  (median ${r.median.toFixed(1)} ms)`
  );
}
const full = results[2];
console.log(`full rate   : ${((N * 1000) / full.best).toFixed(1)} renders/sec`);
console.log(`heap        : ${heapStart.toFixed(1)} -> ${heapEnd.toFixed(1)} MB`);
console.log('-'.repeat(58));
