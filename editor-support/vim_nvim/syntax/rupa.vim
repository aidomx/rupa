" Syntax highlighting for rupa (https://github.com/aidomx/rupa)
"
" Keyword list & operator set disinkronkan dengan lexer:
"   core/src/compiler/lexer/processor/keyword/lists.c
"   include/core/enum_token.h
" Type annotations mengikuti include/core/enum_variable.h
" (bigint, boolean, double, float, number, string) plus type lain yang
" dikenali parser (void, promise, object, ptr).
" Template .rpx memakai syntax HTML bawaan + marker/interpolasi rupa.

if exists("b:current_syntax")
  finish
endif

" ==================== Template .rpx ====================
" File .rpx adalah template HTML dengan marker `id="@name"` dan
" interpolasi `{{path}}` / `{{{path}}}`.
if expand('%:e') ==# 'rpx'
  runtime! syntax/html.vim
  unlet! b:current_syntax

  syn match rupaMarker /@\h[[:alnum:]_-]*/
  syn region rupaInterpVar  start="{{\ze.\{-}}}" end="}}" oneline contains=rupaInterpIdent
  syn region rupaInterpExpr start="{{{\ze.\{-}}}}" end="}}}" oneline contains=rupaInterpIdent
  syn match rupaInterpIdent /\h[[:alnum:]_.]*/ contained

  syn cluster htmlPreproc add=rupaMarker,rupaInterpExpr,rupaInterpVar
  syn cluster htmlArgCluster add=rupaMarker,rupaInterpExpr,rupaInterpVar

  hi def link rupaMarker      Special
  hi def link rupaInterpExpr  Special
  hi def link rupaInterpVar   Special
  hi def link rupaInterpIdent Identifier

  let b:current_syntax = "rupa"
  finish
endif

" ==================== Keywords ====================
" (dari keywordList[] di lexer)
syn keyword rupaKeyword if else while for rev return break continue
syn keyword rupaKeyword import export namespace extends
syn keyword rupaKeyword async await new enum
syn keyword rupaKeyword case default try catch yield
syn keyword rupaKeyword const pub print
" Contextual keywords / kategori parser
syn keyword rupaKeyword class this from as

" Type annotations (VariableType + parser)
syn keyword rupaType bigint boolean double float number string void object ptr promise

" Class
syn keyword rupaClass class

" Constants
syn keyword rupaConstant null
syn keyword rupaBoolean true false
syn keyword rupaConstant AWAIT SUCCESS ERROR NO_PRETTY

" Global builtins (bade/src/builtins.c, memory_builtin.c, test_helper.c)
syn keyword rupaBuiltin len type isNull toNumber toString sort range fetch input ctrl random
syn keyword rupaBuiltin println printlog snprint modhelp builtinhelp mktemp
syn keyword rupaBuiltin new del dupl compare mc mcc remc
syn keyword rupaBuiltin ccpy cmove cset
syn keyword rupaTest assertEq assertType

" ==================== Identifiers & strukturnya ====================
" General dulu; match yang lebih spesifik menyusul dan menang menurut
" aturan prioritas syn-priority.
syn match rupaIdentifier /\<\h\w*\>/
syn match rupaFunction   /\<\h\w*\>\ze\s*(/
syn match rupaStruct     /^\s*\h\w*\>\ze\s*{/
syn match rupaProperty   /\.\zs\h\w*\>/

" Import: path relatif & modul bawaan
syn match rupaImportPath /\.\.\?\/[\w./-]*/
syn match rupaImportMod  /\<\h\w*\>\ze\.\(\*\|\h\w*\)/  " modul dalam `modul.member`
syn match rupaImportWild /\.\*/

" ==================== Numbers ====================
" Integer dulu; decimal lebih spesifik dan mendefinisikan belakangan.
syn match rupaNumber  /\d\+/
syn match rupaDecimal /\d\+\.\d\+/

" ==================== Operators ====================
" Single-char dulu, multi-karakter belakangan (menang di posisi sama).
syn match rupaOp /[+\-*%&!=.,?:;^~]/
" Pembagian: `/` yang TIDAK bagian dari // atau /*
syn match rupaOp /\/\%([/*]\)\@!/

" Fallback chain: a | b | c (sebelum `||`)
syn match rupaFallback /|\%(|\)\@!/

" Multi-karakter
syn match rupaStepOp  /++\|--/
syn match rupaOp      /??\|=>\|->\|\.\.\./
syn match rupaAssign  /+=\|-=\|\*=\|\/=\|%=\|?=\|<<\|>>/
syn match rupaCompOp  /==\|!=\|>=\|<=\|&&\|||\|>\|</

" ==================== Braces ====================
syn match rupaBrace   /[{}]/
syn match rupaParen   /[()]/
syn match rupaBracket /[\[\]]/

" ==================== Annotations & pragma ====================
" Marker view/event: `@onclick:abc`, `@input`
syn match rupaMarker /^\s*@\h[[:alnum:]_]*\%(:\h[[:alnum:]_]*\)\?/

" ==================== Comments ====================
" Definisi terakhir agar `//`, `/*`, `#` menang atas operator `/`.
syn match rupaComment /#.*$/
syn match rupaComment /\/\/.*$/
syn region rupaComment start="/\*" end="\*/"
syn sync minlines=100

" ==================== Strings ====================
" String literal + escape + interpolation.
" Interpolation rupa: "{{expr}}" untuk expression, "{name}" untuk identifier.
syn region rupaString start=+"+ end=+"+ skip=+\\.+ oneline contains=rupaEscape,rupaInterpExpr,rupaInterpVar
syn region rupaString start=+'+ end=+'+ skip=+\\.+ oneline contains=rupaEscape,rupaInterpExpr,rupaInterpVar

syn match rupaEscape /\\[nrt0\\'"]/ contained

syn region rupaInterpExpr start="{{\ze.\{-}}}" end="}}" contained oneline contains=rupaInterpIdent
syn match rupaInterpIdent /\h\w*/ contained
syn match rupaInterpVar /{\h\w*}/ contained

" Literal HTML `<h1>...</h1>` pada file ber-pragma @unsafe:html.
" Hanya aktif bila file punya baris pragma di bagian atas.
if search('^\s*\%(@unsafe:html\>\|`unsafe html`\s*$\|''unsafe html''\s*$\)', 'nw') > 0
  syn match rupaHtmlTag /<\/\?\h[[:alnum:]_-]*\%(\s[^<>]*\)\?\/\?>/
endif

" Pragma @unsafe:html (tiga ejaan setara). Didefinisikan setelah string
" agar ejaan 'unsafe html' / `unsafe html` tidak tertelan sebagai string.
syn match rupaPragma /^\s*@unsafe:html\>/
syn match rupaPragma /^\s*`unsafe html`\s*$/
syn match rupaPragma /^\s*'unsafe html'\s*$/

" ==================== Highlight links ====================
" (case-sensitive: nama grup harus persis)

hi def link rupaKeyword      Keyword
hi def link rupaType         Type
hi def link rupaBoolean      Boolean
hi def link rupaConstant     Constant
hi def link rupaBuiltin      Function
hi def link rupaTest         Function

hi def link rupaComment      Comment
hi def link rupaString       String
hi def link rupaEscape       SpecialChar
hi def link rupaInterpExpr   Special
hi def link rupaInterpIdent  Identifier
hi def link rupaInterpVar    Special
hi def link rupaHtmlTag      Statement

hi def link rupaDecimal      Float
hi def link rupaNumber       Number

hi def link rupaOp           Operator
hi def link rupaAssign       Operator
hi def link rupaCompOp       Special
hi def link rupaStepOp       Operator
hi def link rupaFallback     Operator

hi def link rupaBrace        Delimiter
hi def link rupaParen        Delimiter
hi def link rupaBracket      Delimiter

hi def link rupaIdentifier   Normal
hi def link rupaFunction     Function
hi def link rupaStruct       Structure
hi def link rupaProperty     Identifier

hi def link rupaImportKW     Include
hi def link rupaImportPath   String
hi def link rupaImportMod    Identifier
hi def link rupaImportWild   Operator

hi def link rupaClass        Special
hi def link rupaMarker       PreProc
hi def link rupaPragma       PreProc

let b:current_syntax = "rupa"
