#!/usr/bin/env bash
set -euo pipefail
cd "$(dirname "$0")"
clang --target=wasm32 -O2 -ffreestanding -fno-builtin -nostdlib -Wl,--no-entry -Wl,--export-all app/core.c web/wasm_runtime.c -o web/morphogen.wasm
python3 - <<'PY'
import base64,pathlib
p=pathlib.Path('web')
encoded=base64.b64encode((p/'morphogen.wasm').read_bytes()).decode()
(p/'wasm-data.js').write_text('const WASM_BASE64 = "'+encoded+'";\n')
s=(p/'index.html').read_text().replace('<script src="wasm-data.js"></script>', '<script>'+ (p/'wasm-data.js').read_text()+'</script>').replace('<script src="ui.js"></script>', '<script>'+ (p/'ui.js').read_text()+'</script>')
pathlib.Path('MORPHOGEN-0.5.1.html').write_text(s)
PY
