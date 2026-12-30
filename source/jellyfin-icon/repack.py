"""Rebuilds JellyfinTV's released .deb with home screen icons in the stock size; its own files are otherwise unchanged.
usage: py -I repack.py <com.jellyfintv_1.0.0.deb> <artwork folder> <mkdeb.py> <work folder> <out.deb>"""
import sys,io,os,tarfile,subprocess
deb,art,mk,work,out=sys.argv[1:]
KEY='Applications/AppleTV.app/com.apple.frontrow.appliance.jellyfintv@'
b=open(deb,'rb').read(); assert b[:8]==b'!<arch>\n'; pos=8; parts={}
while pos<len(b):
    n=b[pos:pos+16].decode().strip().rstrip('/'); size=int(b[pos+48:pos+58]); parts[n]=b[pos+60:pos+60+size]; pos+=60+size+(size&1)
def tar(k): return tarfile.open(fileobj=io.BytesIO(next(v for n,v in parts.items() if n.startswith(k))))
ctl=os.path.join(work,'ctl'); os.makedirs(ctl,exist_ok=True); args=[]
for i in tar('control'):
    if not i.isfile(): continue
    d=tar('control').extractfile(i.name).read().decode(); n=os.path.basename(i.name)
    if n=='control':
        assert 'Version: 1.0.0\n' in d; d=d.replace('Version: 1.0.0\n','Version: 1.0.0-1\n')
    if n=='postinst':
        old='cp $ICON $M/$KEY@720.png && cp $ICON $M/$KEY@1080.png'; assert old in d
        d=d.replace(old,'cp /Applications/AppleTV.app/$KEY@720p.png $M/$KEY@720.png && cp /Applications/AppleTV.app/$KEY@1080p.png $M/$KEY@1080.png')
    if n in ('control','postinst','preinst','prerm','postrm'): open(os.path.join(ctl,n),'w',newline='\n').write(d)
t=tar('data')
for k,i in enumerate(t):
    if i.isdir(): continue
    assert i.isfile(),i.name
    name=i.name.lstrip('./'); f=os.path.join(work,str(k)); d=t.extractfile(i).read()
    if name==KEY+'720p.png': d=open(os.path.join(art,'jellyfin@720.png'),'rb').read()
    if name==KEY+'1080p.png': d=open(os.path.join(art,'jellyfin@1080.png'),'rb').read()
    open(f,'wb').write(d); args.append('%s=%s%s'%(name,f,':755' if i.mode&0o111 else ''))
subprocess.check_call([sys.executable,'-I',mk,ctl,out]+args)
