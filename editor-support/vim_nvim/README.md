# Rupa syntax support for Vim and Neovim

The archive contains `ftdetect/`, `syntax/`, and `indent/` runtime files for
`.rp` source and `.rpx` HTML templates. Extract the archive into the Vim
configuration directory (`~/.config/vim/` or `~/.config/nvim/`).

The optional `langs/rupa.vim` contains the existing local settings and
format-on-save hook. Source it from the editor's main configuration if
desired; formatting requires `rupa` on `PATH`.
