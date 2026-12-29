# Editor support packages

The tracked `editor-support/` tree is the source of truth for downloadable
VS Code and Vim/Neovim syntax-support archives. Build `vscode.zip` and
`vim_nvim.zip` with `python3 editor-support/build_archives.py`.

VS Code supports `.rp` directly and embeds Rupa syntax in `.rpx` HTML
templates. Vim/Neovim packages the existing filetype, syntax, indentation,
and optional local-settings files. Keep both archives synchronized with
their source directories.
