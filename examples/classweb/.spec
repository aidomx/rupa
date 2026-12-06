root: .
name: classweb
author: -
version: "1.0"

target: web
arch: unknown
debug: true
release: false
settings: { host: "127.0.0.1", port: 8000, protocol: http }

hot.reload: true
hot.list: [
  "app",
  "res",
  "styles",
  "serve.rp"
]

alias_paths: {
  "@app": "{root}/app"
}
