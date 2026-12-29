#!/usr/bin/env bash
set -euo pipefail
source "$(dirname "$0")/data-root.sh"
export ADB=${ADB:-/Volumes/StandaloneVRProjects/rechan-quest/.toolchain/sdk/platform-tools/adb}
cd "$UT2004_DATA_ROOT"
python3 - "$@" <<'PY'
import sys,os,subprocess as sp,hashlib,shlex
from pathlib import Path
adb=[os.environ['ADB'],'-d','shell','-T']
dst='/sdcard/Android/data/org.recompvr.ut2004/files/UT2004'
def shell(c):
    return sp.check_output(adb+[c],text=True).strip()
if sys.argv[1:] not in (['--install'],['--verify'],['--install','--dm'],['--verify','--dm'],['--add-maps']):
    sys.exit('Use --install or --verify, optionally followed by --dm, or --add-maps')
if shell('getprop ro.product.model')!='Quest 3': sys.exit('Connect one Quest 3 over USB')
def include(p):
    if p.name.startswith('.') or p.name.endswith('~'): return False
    if p.parts[0] not in ('Animations','KarmaData','Maps','Music','Sounds','Speech','StaticMeshes','System','Textures','Web','ForceFeedback'): return False
    if p.parts[0]=='Maps' and '--dm' in sys.argv:
        return p.name.startswith('DM-') or '-' not in p.name or p.name.startswith(('Mov-','MOV-','TUT-DM'))
    if p.parts[0]=='System' and (p.name.lower() in ('default.ini','defuser.ini','user.ini','ut2004.ini') or p.suffix.lower() in ('.exe','.dll','.log')): return False
    return True
files=sorted(p for p in Path('.').rglob('*') if p.is_file() and include(p))
size=sum(p.stat().st_size for p in files)
print(len(files),'files,',size,'bytes',flush=True)
if sys.argv[1]=='--add-maps':
    # Upgrade a partial install in place. Neither the app nor its settings are opened.
    if not shell('pm path org.recompvr.ut2004') or shell(
            'cd '+dst+' && test -f System/Engine.u && test -d Maps && test ! -L Maps && test -w Maps && echo yes || echo no')!='yes':
        sys.exit('Expected an existing Quest installation with a writable Maps directory.')
    existing=set(shell('cd '+dst+' && find Maps -mindepth 1 -maxdepth 1 -print').splitlines())
    missing=[p for p in files if p.parent==Path('Maps') and p.suffix.lower()=='.ut2' and str(p) not in existing]
    required=sum(p.stat().st_size for p in missing)
    print('Missing maps:',len(missing),'bytes:',required,flush=True)
    if missing:
        if shell('pidof org.recompvr.ut2004 || true'): sys.exit('Close UT2004 before adding maps.')
        if int(shell('df -k '+dst).splitlines()[-1].split()[3])*1024<required+1024**3:
            sys.exit('Insufficient room')
        # Extract only absent maps and publish with no-clobber renames on the same volume.
        stage=shell('cd '+dst+' && mktemp -d Maps/.upload-XXXXXX')
        if not stage.startswith('Maps/.upload-') or '/' in stage[5:]: sys.exit('Invalid staging path')
        stage=shlex.quote(stage)
        print('Transferring to',stage,flush=True)
        with sp.Popen(['/usr/bin/tar','--format=ustar','-cf','-','-C','Maps',*[p.name for p in missing]],
                      stdout=sp.PIPE,env=dict(os.environ,COPYFILE_DISABLE='1')) as tar:
            sp.run(adb+['cd '+dst+'/'+stage+' && tar xf -'],stdin=tar.stdout,check=True)
            if tar.wait(): sys.exit('tar failed')
        shell('cd '+dst+' && for f in '+stage+'/*.ut2; do chmod 644 "$f" && mv -nT "$f" "Maps/${f##*/}" && test ! -e "$f" || exit 1; done && rmdir '+stage)
if sys.argv[1]=='--install':
    # The activity must own writable directories. Quest assigns adb-created directories to shell.
    if not shell('pm path org.recompvr.ut2004') or shell('test -d '+dst+'/System && echo yes || echo no')!='yes':
        sys.exit('Install UT2004 Quest and start it once to initialize the data directories.')
    if shell('ls -A '+dst)!='System' or shell('ls -A '+dst+'/System'):
        sys.exit('Destination not empty. Refusing to overwrite.')
    if int(shell('df -k '+dst).splitlines()[-1].split()[3])*1024<size+1024**3: sys.exit('Insufficient room')
    with sp.Popen(['/usr/bin/tar','--format=ustar','-cf','-',*map(str,files)],stdout=sp.PIPE,env=dict(os.environ,COPYFILE_DISABLE='1')) as tar:
        sp.run(adb+['cd '+dst+' && tar xf -'],stdin=tar.stdout,check=True)
        if tar.wait():sys.exit('tar failed')
    # Grant traversal of transferred resource directories, keeping the app-owned root private.
    shell('cd '+dst+" && find . -mindepth 1 -type d ! -path ./System -exec chmod 755 {} +")
print('Verifying SHA-256',flush=True)
with sp.Popen(adb+['cd '+dst+' && sha256sum -cs -'],stdin=sp.PIPE,text=True) as check:
    for p in files:
        with p.open('rb') as f: digest=hashlib.file_digest(f,'sha256').hexdigest()
        print(digest,' ./'+str(p),file=check.stdin)
    check.stdin.close()
    if check.wait():sys.exit('Verification failed')
print('All selected files verified.')
PY
