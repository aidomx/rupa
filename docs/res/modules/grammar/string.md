# String Module Grammar

Module function-based dapat diakses melalui import:

```rupa
import strings from rupa
strings.upper(name)
```

Member module:

```rupa
strings.length(value)
strings.charCount(value)
strings.upper(value)
strings.lower(value)
strings.trim(value)
strings.contains(value, search)
strings.startsWith(value, prefix)
strings.endsWith(value, suffix)
strings.replace(value, old, new)
strings.replaceAll(value, old, new)
strings.join(items, separator)
strings.indexOf(value, search, start?)
```

`length` menghitung byte; `charCount` menghitung code point UTF-8.
Daftar lengkap ada di [Modules — String](../syntax/string.md).

String juga mendukung member expression langsung:

```rupa
name.length
name.upper()
name.trim().lower()
```

`name.length` adalah member/property expression. `name.upper()` adalah call
expression dengan member expression sebagai callee; runtime mengikat receiver
`name` sebagai argumen native pertama.
