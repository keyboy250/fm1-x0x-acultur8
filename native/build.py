"""Run the pinned 0.2.46 builder with the next release overlay inside local WSL."""
import hashlib
import os
from pathlib import Path
import shutil
import subprocess
import sys
import tempfile
import uuid

HERE = Path(__file__).resolve().parent
DEPENDENCIES = Path(sys.argv[1]).resolve()
compiler = DEPENDENCIES / 'jieli-linux-toolchains-20260730.1.tar.xz'
with compiler.open('rb') as stream:
    assert hashlib.file_digest(stream, 'sha256').hexdigest() == 'a1545cddbc451a06bac43eb5cd96d831470c42a97c5c0b1f98879a20fc7647bd'
out = HERE / sys.argv[2]
assert out.parent == HERE and out.name.startswith('native')
out.mkdir()
with tempfile.TemporaryDirectory(prefix='fm1-song-native-') as scratch:
    root = Path(scratch)
    tool = root / 'toolchain'
    tool.mkdir()
    subprocess.run(['tar', '--no-same-owner', '-xJf', str(compiler), '--strip-components=1',
                    '-C', str(tool)], check=True)
    candidate = root / 'candidate'
    base = HERE.parent / 'source'
    shutil.copytree(base, candidate, ignore=shutil.ignore_patterns('build', '.git', '__pycache__'))
    shutil.copytree(base / 'build/gen', candidate / 'build/gen')
    # Font inputs are unchanged. Reuse the verified 0.2.46 generated font
    # when the offline WSL image has no Pillow available.
    if subprocess.run([sys.executable, '-c', 'import PIL'], capture_output=True).returncode:
        font = candidate / 'build/gen/felucca_font.h'
        digest = hashlib.sha256(font.read_bytes()).hexdigest()
        (candidate / 'tools/gen_font.py').write_text(
            'import hashlib, sys\nfrom pathlib import Path\n'
            f'assert hashlib.sha256(Path(sys.argv[1]).read_bytes()).hexdigest() == {digest!r}\n',
            encoding='utf-8')
    script = (HERE / 'build_target.py').read_text(encoding='utf-8')
    script = script.replace('/tmp/jieli-linux-toolchains-20260730.1', str(tool))
    script = script.replace('/candidate', str(candidate)).replace('/out', str(out))
    script = script.replace("'/sdk'", repr(str(DEPENDENCIES / 'ac79-sdk')))
    # The upstream wrapper pins probes for disassembly measurements. In a
    # runtime link the entry point, relocation graph and linker KEEP rules
    # determine what can execute. Only strip the wrapper's synthetic roots.
    anchor = ' original_tc=m.tc\n'
    assert script.count(anchor) == 1
    script = script.replace(anchor, (
        ' toolchain_tc=m.tc\n'
        ' def original_tc(tool,*args):\n'
        '  if tool=="cc" and any(str(a).endswith("/dsp/drum909.c") for a in args):\n'
        '   assert "-O2" in args and "-Oz" not in args\n'
        f'   Path({str(out / "DRUM909_BUILD_ARGS.txt")!r}).write_text("\\n".join(map(str,args))+"\\n")\n'
        '  if not str(tool).endswith("/ld") or not any(Path(str(a)).name.startswith("app") and Path(str(a)).suffix==".ld" for a in args):\n'
        '   return toolchain_tc(tool,*args)\n'
        '  roots=[]; kept=[]; tokens=iter(args)\n'
        '  for arg in tokens:\n'
        '   if arg=="-u": roots.append(str(next(tokens)))\n'
        '   else: kept.append(arg)\n'
        '  assert roots and "--gc-sections" in kept\n'
        f'  Path({str(out / "probe-roots.txt")!r}).write_text("\\n".join(sorted(set(roots)))+"\\n")\n'
        '  return toolchain_tc(tool,*kept)\n'
    ))
    wrapper = root / 'build_target.py'
    wrapper.write_text(script, encoding='utf-8')
    env = dict(os.environ, BUILD_RECORD=str(out), BUILD_NONCE=uuid.uuid4().hex,
               JIELI_DOCKER='0', AUTO_BREAK='0', AUTO_BREAK_MIDI='0', MAIN_SAMPLER_STATE_FREE='1')
    for flag in ('EUCLIDEAN_KERNEL', 'EUCLIDEAN_PROJECT', 'EUCLIDEAN_USB_SNAPSHOT',
                 'EUCLIDEAN_LIVE', 'HELP_PACK', 'MAIN_EUCLIDEAN_SCOPE', 'LIVE_REMOTE',
                 'CONTROL_COLD_SIZE', 'SEQUENCER_SIZE', 'PERF_NATIVE_COMMAND'):
        env[flag] = '1'
    with (out / 'native-build.log').open('w') as log:
        result = subprocess.run([sys.executable, str(wrapper), 'synth'], env=env,
                                stdout=log, stderr=subprocess.STDOUT, timeout=540)
    for artifact in ('x0x.dis', 'x0x.bin'):
        built = candidate / 'build' / artifact
        if built.is_file():
            shutil.copyfile(built, out / (artifact if artifact.endswith('.dis') else 'x0x.unqualified.bin'))
    if result.returncode:
        sys.exit((out / 'native-build.log').read_text(errors='replace')[-6000:])
    shutil.copyfile(candidate / 'build/x0x.bin', out / 'x0x.bin')
    packages = list((candidate / 'build').glob('*.fwsc'))
    assert len(packages) == 1
    shutil.copyfile(packages[0], out / (packages[0].name + '.test-only.disabled'))
    print((out / 'native-checks.json').read_text())
