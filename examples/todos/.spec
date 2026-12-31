root: .
name: todos
author: -
version: "1.0"

target: web
wasm: true
arch: unknown
debug: true
release: false
settings: {
  protocol: "http",
  host: "127.0.0.1",
  port: 8000,
  dbhost: "127.0.0.1",
  dbport: 5432,
  dbname: "app",
  dbuser: "admin",
  dbpass: "secret",
  secretKey: "secret"
}

hot.reload: true
hot.list: [
  "app",
  "serve.rp",
  "res",
  "styles"
]

alias_paths: {
  "@app": "{root}/app",
  "@models": "{root}/models"
}

