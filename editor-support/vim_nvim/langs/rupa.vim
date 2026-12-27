" ---------------------------
" rupa Development
" ---------------------------

" rupa specific settings
function! s:RupaSetLocal() abort
    setlocal shiftwidth=2 tabstop=2
    if expand('%:e') ==# 'rpx'
        " template .rpx = HTML
        setlocal commentstring=<!--\ %s\ -->
    else
        setlocal commentstring=//\ %s
        " Enter di antara `{}` membuka 3 baris; `}` sejajar `{`
        " (lihat indent/rupa.vim). Mapping <CR> milik coc menimpa
        " <Plug>delimitMateCR, jadi buffer ini memakai expr map yang
        " tetap menghormati popup coc.
        let b:delimitMate_expand_cr = 1
        if exists('*delimitMate#ExpandReturn')
            inoremap <buffer> <expr> <CR> coc#pum#visible() ? coc#pum#confirm() : delimitMate#ExpandReturn()
        endif
        runtime! indent/rupa.vim
    endif
endfunction

augroup rupa_filetype
    autocmd!
    autocmd BufRead,BufNewFile *.rp,*.rpx setfiletype rupa
    autocmd FileType rupa call s:RupaSetLocal()
augroup END

" Format on save - tanpa menggeser kursor.
"
" `:%!rupa fmt -` lama memfilter buffer dan efek sampingnya kursor lompat
" ke baris pertama. Sekarang:
"   1. winsaveview() - simpan posisi kursor + scroll view
"   2. fmt -         - format buffer lewat filter
"   3. winrestview() - kembalikan kursor persis ke posisi semula
"
" Guard: kalau fmt gagal (mis. LexerError), stdout-nya kosong sehingga
" filter MENGOSONGKAN buffer dan `:w` menulis file kosong. Isi buffer
" disimpan dulu dan dipulihkan saat fmt gagal; file tetap tersimpan
" (tanpa format).
let s:rupa_fmt = 'rupa fmt -'

function! s:RupaFormatOnWrite() abort
    let l:view = winsaveview()
    let l:before = getline(1, '$')

    silent! execute '%!' . s:rupa_fmt

    if v:shell_error != 0
        " fmt gagal - pulihkan isi buffer yang dikosongkan filter
        silent! execute '%delete _'
        call setline(1, l:before)
        echohl ErrorMsg
        echom 'rupa fmt error - file disimpan tanpa format'
        echohl None
    endif

    call winrestview(l:view)
endfunction

augroup rupa_format
    autocmd!
    " Hanya kode .rp; .rpx adalah template HTML.
    autocmd BufWritePre *.rp call s:RupaFormatOnWrite()
augroup END
