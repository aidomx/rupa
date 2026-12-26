root: .
name: chess
author: -
version: "1.0"

target: web
wasm: true
arch: unknown
debug: true
release: false
domain: example.com
settings: { host: 127.0.0.1, port: 8082, protocol: http }

build: "{root}/dist"
hot.reload: true
hot.list: [
  "app",
  "res",
  "assets",
  "serve.rp",
]

alias_paths: {
  "@app": "{root}/app",
  "@chess": "{root}/engine"
}
