"""Rebuild the browser profile from the exact standalone candidate source."""
import hashlib
import json
import os
from pathlib import Path
import subprocess
import sys

sdk, source, profile_file, staging = (Path(arg).resolve() for arg in sys.argv[1:])
profile = json.loads(profile_file.read_text(encoding="utf-8"))
platform = [flag.replace("9000194", "9000262").replace("0.1.94", "0.2.62-drumlevelv01")
            for flag in profile["platform_flags"]]
flags = [*profile["native_flags"], "-DX0X_SONG_TEMPLATE_TEST=1", "-DX0X_PITCH_LFO_TEST=1", "-DX0X_LONG_PATTERN_TEST=1"]
assert not any(feature in flag for flag in flags + platform for feature in
               ("X0X_FIRST_REJECT_DETAIL", "X0X_RX_TIMESTAMP_INTEGRATION", "X0X_NONBLOCKING_RUNTIME_REPLY"))
inputs = [source / "web/emu/x0x_web.c",
          *(source / "firmware/src" / f"{unit}.c" for unit in profile["units"])]
assert all(path.is_file() for path in inputs)
staging.mkdir(exist_ok=False)
output = staging / "fm1-262-drumlevelv01.wasm"
environment = dict(os.environ, EM_CONFIG=str(sdk / ".emscripten"), BINARYEN_CORES="1")
command = [sys.executable, str(sdk / "upstream/emscripten/emcc.py"),
           "-O2", "-ffp-contract=off", "-std=gnu99", "-w", *platform, *flags,
           *("-I" + str(source / part) for part in ("firmware/src", "firmware/src/dsp", "build/gen")),
           "--no-entry", "-sSTANDALONE_WASM", "-sSTACK_SIZE=1048576",
           "-sINITIAL_MEMORY=33554432", "-sFILESYSTEM=0", "-o", str(output),
           *map(str, inputs)]
log_file = staging / "WASM_BUILD.log"
with log_file.open("w", encoding="utf-8") as log:
    result = subprocess.run(command, cwd=source, env=environment, stdout=log, stderr=subprocess.STDOUT)
if result.returncode:
    raise RuntimeError(log_file.read_text(encoding="utf-8", errors="replace")[-6000:])
receipt = {"status": "BROWSER_BUILD_COMPLETE", "firmware_identity": 9000262,
           "candidate": "0.2.62-drumlevelv01", "compiler": "Emscripten 4.0.23 (Windows)",
           "browser_profile": "WebAssembly with simulated timing and the default 909 render optimization",
           "wasm_bytes": output.stat().st_size, "wasm_sha256": hashlib.sha256(output.read_bytes()).hexdigest()}
(staging / "BROWSER_BUILD.json").write_text(json.dumps(receipt, indent=2) + "\n", encoding="utf-8")
print(json.dumps(receipt))



