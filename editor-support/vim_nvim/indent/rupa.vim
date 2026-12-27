" Indent untuk rupa (https://github.com/aidomx/rupa)
"
" Aturan:
"   - baris yang dimulai `}` sejajar dengan `{` pasangannya (0 spasi
"     untuk blok paling luar), bukan sejajar indent yang sedang aktif.
"   - isi blok `{ ... }` menjorok shiftwidth (2 spasi).
"   - baris lanjutan setelah `(` atau `[` yang belum ditutup ikut
"     menjorok satu level.
"   - `{`/`}` di dalam string atau komentar diabaikan.
"
" Template .rpx tetap memakai indent HTML.

if expand('%:e') ==# 'rpx'
  finish
endif
if exists('b:did_indent')
  finish
endif
let b:did_indent = 1

" Hitung selisih kurung kurawal & kurung biasa pada satu baris.
" state.block = 1 berarti baris ini masih di dalam komentar /* ... */.
function! s:RupaScanLine(line, state) abort
  let l:braces = 0
  let l:parens = 0
  let l:i = 0
  let l:n = strlen(a:line)
  while l:i < l:n
    if a:state.block
      let l:e = stridx(a:line, '*/', l:i)
      if l:e < 0
        return [l:braces, l:parens]
      endif
      let a:state.block = 0
      let l:i = l:e + 2
      continue
    endif

    let l:c = a:line[l:i]
    if l:c ==# '"' || l:c ==# "'"
      " lewati string (escape dengan backslash)
      let l:q = l:c
      let l:i += 1
      while l:i < l:n
        if a:line[l:i] ==# '\'
          let l:i += 2
        elseif a:line[l:i] ==# l:q
          let l:i += 1
          break
        else
          let l:i += 1
        endif
      endwhile
      continue
    elseif l:c ==# '/' && l:i + 1 < l:n && a:line[l:i + 1] ==# '/'
      break
    elseif l:c ==# '/' && l:i + 1 < l:n && a:line[l:i + 1] ==# '*'
      let a:state.block = 1
      let l:i += 2
      continue
    elseif l:c ==# '{'
      let l:braces += 1
    elseif l:c ==# '}'
      let l:braces -= 1
    elseif l:c ==# '('
      let l:parens += 1
    elseif l:c ==# ')'
      let l:parens -= 1
    endif
    let l:i += 1
  endwhile
  return [l:braces, l:parens]
endfunction

function! GetRupaIndent(lnum) abort
  let l:sw = shiftwidth()
  let l:lnum = a:lnum
  if l:lnum <= 1
    return 0
  endif

  let l:state = {'block': 0}
  let l:depth = 0
  let l:pdepth = 0
  for l:l in range(1, l:lnum - 1)
    let l:line = getline(l:l)
    if l:line =~# '^\s*$'
      continue
    endif
    let [l:db, l:dp] = s:RupaScanLine(l:line, l:state)
    let l:depth += l:db
    let l:pdepth += l:dp
  endfor

  let l:text = getline(l:lnum)
  " Baris `}` turun satu level, sehingga sejajar dengan `{` pembukanya.
  let l:level = l:depth - (l:text =~# '^\s*}' ? 1 : 0)
  if l:level < 0
    let l:level = 0
  endif
  let l:ind = l:level * l:sw

  " Lanjutan argumen/array: kurung masih terbuka.
  if l:pdepth > 0 && l:text !~# '^\s*[})]'
    let l:ind += l:sw
  endif

  return l:ind
endfunction

setlocal indentexpr=GetRupaIndent(v:lnum)
setlocal indentkeys=0{,0},0),0],!^F,o,O,e
setlocal nolisp
setlocal nosmartindent
