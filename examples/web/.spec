root: .
name: web
author: -
version: "1.0"

target: web
arch: unknown
debug: true
release: false
settings: { host: "127.0.0.1", port: 8000 }

hot.reload: true
hot.list: [
  "app",
  "serve.rp",
]

alias_paths: {
  "@app": "{root}/app",
  "@components": "{root}/app/components"
  "@lib": "{root}/app/lib"
}

