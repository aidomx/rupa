# Rupa editor support

Syntax-highlighting packages for Rupa source files, with source trees and
ready-to-extract archives:

- `vscode.zip` — VS Code extension for `.rp` files, plus Rupa expressions in
  HTML-based `.rpx` templates.
- `vim_nvim.zip` — Vim/Neovim filetype detection, syntax, indentation, and
  optional local settings.

The package name is `editor-support`: these integrations provide editor
language support, not a complete IDE.

## Build the archives

From this directory:

```bash
python3 build_archives.py
```

The checked-in archives are built from the corresponding source directories.
