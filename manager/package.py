from pathlib import Path
import re, subprocess, shutil, sys
from collections import deque
src=Path(__file__).resolve().parent
exe,qt,compiler,git,dest=map(lambda x:Path(x).resolve(),sys.argv[1:]);dest.mkdir(parents=True,exist_ok=True)
roots=[qt/'bin',compiler/'bin',git/'bin']; objdump=compiler/'bin/objdump.exe';queue=deque()
def put(source,relative):
 target=dest/relative;target.parent.mkdir(parents=True,exist_ok=True);shutil.copy2(source,target);queue.append(target)
put(qt/'plugins/imageformats/qjpeg.dll','imageformats/qjpeg.dll');put(exe,exe.name);put(qt/'plugins/platforms/qwindows.dll','platforms/qwindows.dll');put(git/'bin/libcurl-openssl-4.dll','libcurl-4.dll');seen=set()
while queue:
 f=queue.popleft()
 if f in seen:continue
 seen.add(f); deps=subprocess.check_output([str(objdump),'-p',str(f)]).decode('latin1')
 for dll in re.findall(r'DLL Name:\s*([^\r\n]+)',deps):
  dll=dll.strip()
  if (dest/dll).exists():continue
  for folder in roots:
   if (folder/dll).is_file():put(folder/dll,dll);break
for f in ['使用说明.md','manager-icon.ico']:shutil.copy2(src/f,dest/f)

shutil.copytree(git/'share/licenses',dest/'licenses/git-runtime',dirs_exist_ok=True)
