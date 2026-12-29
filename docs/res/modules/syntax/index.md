# Modules

Dokumentasi modul bawaan Rupa. Semua modul diakses melalui import:

```rupa
import math from rupa
import os from rupa
import join, base from rupa.sys
```

Modul yang bisa ditulis dengan bahasa Rupa tinggal di `modules/`
(mis. `math`, `sys`, `view`); yang butuh akses sistem ditulis sebagai
modul native C di `bade/src/` (mis. `os`, `io`, `thread`). Keduanya
diekspos lewat `import … from rupa`.

## Daftar modul

| Modul                   | Import                                         | Fungsi utama                                                          |
| ----------------------- | ---------------------------------------------- | --------------------------------------------------------------------- |
| [math](math.md)         | `import math from rupa`                        | abs, min, max, floor, ceil, round, sqrt, pow                         |
| [collections](collections.md) | `import collections from rupa`           | map, filter, reduce, find, some, every, sum, unique, sort, chunk      |
| [os](os.md)             | `import os from rupa`                          | exec, getcwd, getenv, chdir, mkdir, listdir, info                     |
| [io](io.md)             | `import io from rupa`                          | input, toNumber                                                       |
| [keyboard](keyboard.md) | `import keyboard from rupa`                    | key, readLine (raw terminal); global `ctrl`, `SIGINT`, `input`        |
| [json](json.md)         | `import json from rupa`                        | stringify, parse                                                      |
| [string](string.md)     | `import strings from rupa`                     | length, charCount, split, join, trim, replace, replaceAll, dsb.       |
| [html](html.md)         | `import html from rupa`                        | escape (untuk menyisipkan teks ke markup)                             |
| [thread](thread.md)     | `import thread from rupa`                      | create, join, sleep                                                   |
| [http](http.md)         | `import http from rupa`                        | request, server (listen, route)                                       |
| [datetime](datetime.md) | `import datetime from rupa`                    | now, format, timestamp                                                |
| [regex](regex.md)       | `import regex from rupa`                       | match, test, replace, groups                                          |
| [crypto](crypto.md)     | `import crypto from rupa`                      | hash (sha256, md5), hmac, base64                                      |
| [net](net.md)           | `import net from rupa`                         | TCP client/server                                                     |
| [sys](sys.md)           | `import sys from rupa`                         | env, cwd, platform, arch, path utilities                              |
| [process](process.md)   | `import process from rupa`                     | version, platform, arch, pid, args, cwd, env, memoryUsage, uptime, exit |
| [perf](perf.md)         | `import perf from rupa`                        | now, elapsed (pengukuran waktu monotonic)                             |
| [fs](fs.md)             | `import fs from rupa`                          | read, write, append, mkdir, exists, isDir, open/openMode + handle (`f.read()`), readLine |
| [database](database.md) | `import database from rupa`                    | penyedia koneksi driver (nosql, mariadb, psql, mysql, sqlite)         |
| sqlite (native)         | `import sqlite from rupa`                      | backend SQLite: connect, exec, query, ping (dipakai `database`)       |
| psql (native)           | `import psql from rupa`                        | backend PostgreSQL: connect, exec, query, ping (dipakai `database`)   |
| mariadb (native)        | `import mariadb from rupa`                     | backend MariaDB/MySQL: connect, exec, query, ping (dipakai `database`) |
| [markdown](markdown.md) | `import markdown from rupa`                    | render, inline, escape (heading, list, tabel GFM, dsb.)               |
| [view](view.md)         | `import resources as r, render from rupa.view` | view engine: marker `id="@name"` dari `res/`, halaman `.md` (`view.engine`) |
| [dom](dom.md)           | `import dom from rupa.dom`                     | binding DOM + hydration: query, text, attr, event, class, bindText, dispatch |
| [reactive](reactive.md) | `import signal, computed, effect from rupa.reactive` | signal, computed, effect, batch, scope, untrack, resource             |
| [app](app.md)           | — (pola runtime server)                        | `http.createServer`, halaman `app/*.rp`, hydration `dom`                |
| [session](session.md)   | `import session from rupa`                     | signed cookie: createSession, readSession, cookieValue, setCookieHeader |
| [moment](moment.md)     | `import moment from rupa.moment`               | waktu: class Moment, timeAgo, delta, countdown, expired, schedule |
| [paint](paint.md)       | `import paint from rupa`                       | image, fill, pixel, line, rect, frame, circle, ring, savePng, saveBmp, save, free |

Sintaks import/export lengkap: [Syntax — Import](../../syntax/import.md),
[Syntax — Export](../../syntax/export.md). Grammar implementasi:
[Grammar — Module](../../grammar/module.md).
