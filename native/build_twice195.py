"""Independent native builds of a disabled diagnostic candidate; no hardware APIs."""
from pathlib import Path
import shutil,subprocess,os,json,hashlib,uuid
P=Path('/out');S=Path('/source');V=Path('/candidate');sha=lambda f:hashlib.sha256(f.read_bytes()).hexdigest()
assert sha(Path('/compiler.tar.xz'))=='a1545cddbc451a06bac43eb5cd96d831470c42a97c5c0b1f98879a20fc7647bd'
tool=Path('/tmp/jieli-linux-toolchains-20260730.1');tool.mkdir()
subprocess.run(['tar','--no-same-owner','-xJf','/compiler.tar.xz','--strip-components=1','-C',str(tool)],check=True)
env=dict(os.environ,JIELI_DOCKER='0',AC79_SDK='/sdk',BINARYEN_CORES='1',AUTO_BREAK='0',AUTO_BREAK_MIDI='0',MAIN_SAMPLER_STATE_FREE='1')
for k in ['EUCLIDEAN_KERNEL','EUCLIDEAN_PROJECT','EUCLIDEAN_USB_SNAPSHOT','EUCLIDEAN_LIVE','HELP_PACK','MAIN_EUCLIDEAN_SCOPE','LIVE_REMOTE','CONTROL_COLD_SIZE','SEQUENCER_SIZE','PERF_NATIVE_COMMAND']:env[k]='1'
rows=[]
for label in ('build195a-r4','build195b-r4'):
 out=P/label;out.mkdir(exist_ok=False);nonce=uuid.uuid4().hex
 # Deletion is container-local scratch only, bounded to /candidate.
 for child in V.iterdir():
  assert child.parent==V and not child.is_symlink()
  if child.is_dir():shutil.rmtree(child)
  else:child.unlink()
 shutil.copytree(S,V,dirs_exist_ok=True,ignore=shutil.ignore_patterns('build','.git','__pycache__'))
 (V/'build').mkdir()
 shutil.copytree(S/'build/gen',V/'build/gen',ignore=shutil.ignore_patterns('x0x_break*.h'))
 shutil.copyfile(P/'build.py',V/'tools/build.py')
 changes=[]
 for f in sorted((P/'overlay').rglob('*')):
  if not f.is_file():continue
  rel=f.relative_to(P/'overlay');dest=V/'firmware/src'/rel;dest.parent.mkdir(parents=True,exist_ok=True);dest.write_bytes(f.read_bytes());changes.append(str(rel))
 (out/'SOURCE_OVERLAY.json').write_text(json.dumps(dict(changes=changes,nonce=nonce),indent=2)+'\n')
 with (out/'native-build.log').open('w') as log:
  result=subprocess.run(['python3','/out/build_target195.py','synth'],env=dict(env,BUILD_RECORD=str(out),BUILD_NONCE=nonce),stdout=log,stderr=subprocess.STDOUT,timeout=540)
 for f in (V/'build').glob('*.fwsc'):f.rename(f.with_name(f.name+'.test-only.disabled'))
 for name in ('full.map','MAIN_UNIT_SIZE_ARGS.txt','PAGED_REVIEW.json'):
  if (P/name).exists():shutil.copyfile(P/name,out/name)
 if result.returncode:
  print((out/'native-build.log').read_text()[-5000:],flush=True)
  (P/'BUILD_FAILURE.json').write_text(json.dumps(dict(label=label,exit_code=result.returncode,nonce=nonce),indent=2)+'\n')
  raise SystemExit(result.returncode)
 check=json.loads((out/'native-checks.json').read_text());assert check['run_nonce']==nonce and not check['errors']
 for option,name in [('-h','native-sections.txt'),('-t','native-symbols.txt'),('-d','native-disassembly.txt')]:
  cmd=[str(tool/'common/bin/objdump'),option]+(['--mcpu=r3'] if option=='-d' else [])+[str(V/'build/x0x.elf')]
  r=subprocess.run(cmd,capture_output=True,text=True,check=True);(out/name).write_text(r.stdout)
 shutil.copytree(V,out/'candidate')
 packages=list((V/'build').glob('*.fwsc.test-only.disabled'));assert len(packages)==1
 row=dict(label=label,nonce=nonce,exit_code=0,native_bytes=(V/'build/x0x.bin').stat().st_size,native_sha256=sha(V/'build/x0x.bin'),ELF_sha256=sha(V/'build/x0x.elf'),package_sha256=sha(packages[0]),package_bytes=packages[0].stat().st_size)
 rows.append(row);(P/'FULL_BUILD_REVIEW.json').write_text(json.dumps(dict(status='PENDING_FINAL_QUALIFICATION',builds=rows,device_access=False),indent=2)+'\n');print(json.dumps(row),flush=True)
assert all(rows[0][k]==rows[1][k] for k in ('native_sha256','ELF_sha256','package_sha256'))
for name in ('native-checks.json','native-symbols.txt','native-disassembly.txt','native-sections.txt'):shutil.copyfile(P/'build195a-r4'/name,P/name)
print('PASS independent native, ELF and disabled package bytes identical',flush=True)
