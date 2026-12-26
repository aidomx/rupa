root: .
name: keyed-browser
author: -
version: "1.0"

target: web
wasm: true
arch: unknown
debug: true
release: false
settings: { host: "127.0.0.1", port: 8099, protocol: http }

hot.reload: false
hot.list: [
  "app",
]
