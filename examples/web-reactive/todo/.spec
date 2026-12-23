root: .
name: todo
author: -
version: "1.0"

target: web
wasm: true
arch: unknown
debug: true
release: false
settings: { host: "127.0.0.1", port: 8081, protocol: http }

hot.reload: true
hot.list: [
  "app",
  "res",
  "serve.rp",
]
