root: .
name: webwasm
author: -
version: "1.0"

target: web
wasm: true
arch: unknown
debug: true
release: false
settings: { host: "127.0.0.1", port: 8080, protocol: http }

hot.reload: true
hot.list: [
  "app",
]
