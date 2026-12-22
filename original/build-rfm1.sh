#!/usr/bin/env bash
set -euo pipefail
cd "$(dirname "$0")"
clang --target=wasm32 -O2 -ffreestanding -fno-builtin -nostdlib -Wl,--no-entry -Wl,--export-all -Wl,-z,stack-size=131072 -Wl,--initial-memory=4194304 -Wl,--max-memory=4194304 app/core.c web/wasm_runtime.c port/rfm1/port.c -o port/rfm1/core.wasm
python3 - <<'PY'
import json,pathlib
p=pathlib.Path('port/rfm1/core.wasm').read_bytes()
def leb(n):
 a=bytearray()
 while n>127:a.append((n&127)|128);n>>=7
 a.append(n);return bytes(a)
def sec(n,s):
 b=leb(len(n))+n.encode()+s;return b'\0'+leb(len(b))+b
m={'rfm1':1,'abi':6,'id':'morphogen','name':'MORPHOGEN','version':'0.5.1','license':'MPL-2.0','source_url':'urn:morphogen:source:0.5.1','authors':['MORPHOGEN project'],'built_by':'clang wasm32','memory_mib':4}
p+=sec('rfm1',json.dumps(m).encode())+sec('rfm1.credits',b'MORPHOGEN. ABI reference: h1 by Jake Handy (MIT).')+sec('rfm1.license.0',b'MPL-2.0\n'+pathlib.Path('LICENSE').read_bytes())
pathlib.Path('MORPHOGEN-0.5.1.rfm1').write_bytes(p)
PY
