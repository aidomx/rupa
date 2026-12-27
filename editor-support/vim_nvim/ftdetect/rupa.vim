" Filetype detection for rupa
" .rp  = kode rupa
" .rpx = template HTML rupa (marker id="@name" + interpolasi {{path}})

augroup rupa_ftdetect
    autocmd!
    autocmd BufRead,BufNewFile *.rp,*.rpx setfiletype rupa
augroup END
