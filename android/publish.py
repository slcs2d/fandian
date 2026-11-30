#!/usr/bin/env python3
"""Run with sudo on the app server AFTER verifying release signature and manifest against the previous APK."""
import sys,pathlib,tempfile,os,json,hashlib,shutil,zipfile,fcntl
root=pathlib.Path('/srv/fandian-releases');root.mkdir(mode=0o755,exist_ok=True)
if len(sys.argv)!=5:sys.exit('usage: publish.py VERIFIED.apk versionCode versionName "release notes"')
apk=pathlib.Path(sys.argv[1]);code=int(sys.argv[2]);version,notes=sys.argv[3:]; data=apk.read_bytes();assert 0<code<10**9 and 0<len(data)<=32*1024*1024 and 0<len(version)<32 and len(notes)<2000
with zipfile.ZipFile(apk) as z: assert 'AndroidManifest.xml' in z.namelist() and 'classes.dex' in z.namelist()
f=open(root/'.publish.lock','a');fcntl.flock(f,fcntl.LOCK_EX);current=root/'current.json';assert not current.exists() or code>json.loads(current.read_text())['code'],'versionCode must increase'
def atomic(path,blob):
 with tempfile.NamedTemporaryFile(dir=root,delete=False) as t:t.write(blob);t.flush();os.fsync(t.fileno());os.fchmod(t.fileno(),0o644)
 os.replace(t.name,path)
atomic(root/(str(code)+'.apk'),data);atomic(current,json.dumps(dict(code=code,version=version,notes=notes,bytes=len(data),sha256=hashlib.sha256(data).hexdigest()),ensure_ascii=False).encode());print('published',version,code)
