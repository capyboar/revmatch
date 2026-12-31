#!/bin/sh
# Build the C/WebAssembly core. Requires Emscripten (emcc) on PATH.
set -e
cd "$(dirname "$0")"
python3 - <<'PY'
parts = ['revmatch.c','part2.inc','part3.inc','part4.inc','part5.inc','part6.inc','part7.inc','part8.inc','part9.inc','part10.inc','part11.inc']
hdr = open('media_strings.inc').read()
out = ''
for p in parts:
    t = open(p).read()
    if p == 'revmatch.c':
        t = t.replace('#include "dials.inc"', hdr + '#include "dials.inc"')
    out += t + '\n'
open('all.c', 'w').write(out)
PY
emcc all.c -o revmatch.js --js-library glue.js -O2 -sALLOW_MEMORY_GROWTH=1 -sENVIRONMENT=web -sEXPORTED_FUNCTIONS=_main,_malloc,_free,_rm_dbg,_rm_dbg_d,_rm_dbg_rpm,_rm_dbg_rendered
cp revmatch.js revmatch.wasm ..
ls -la revmatch.js revmatch.wasm
