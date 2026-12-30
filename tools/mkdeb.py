"""Builds a .deb that dpkg 1.14 on the Apple TV unpacks correctly: GNU tar, ./ names, never the ustar prefix field.
usage: py -I mkdeb.py <control dir> <out.deb> <path in package>=<local file>[:mode] ..."""
import sys,tarfile,io,gzip,os,time
ctl,out=sys.argv[1:3]; now=int(time.time())
def tgz(items):
    raw=io.BytesIO(); t=tarfile.open(fileobj=raw,mode='w',format=tarfile.GNU_FORMAT)
    def add(name,data,mode):
        i=tarfile.TarInfo(name); i.uid=i.gid=0; i.uname='root'; i.gname='wheel'; i.mtime=now; i.mode=mode
        assert len(name)<100,name
        if data is None: i.type=tarfile.DIRTYPE; t.addfile(i)
        elif isinstance(data,str): i.type=tarfile.SYMTYPE; i.linkname=data; t.addfile(i)
        else: i.size=len(data); t.addfile(i,io.BytesIO(data))
    add('./',None,0o755); seen=set()
    for path,data,mode in sorted(items):
        parts=path.split('/')
        for n in range(1,len(parts)):
            d='/'.join(parts[:n])
            if d not in seen: seen.add(d); add('./'+d+'/',None,0o755)
        add('./'+path,data,mode)
    t.close(); return gzip.compress(raw.getvalue(),9,mtime=0)
data=[]
for a in sys.argv[3:]:
    dst,src=a.split('=',1); mode=0o644
    if src.startswith('->'): data.append((dst.lstrip('/'),src[2:],0o755)); continue
    if src.endswith(':755'): src=src[:-4]; mode=0o755
    data.append((dst.lstrip('/'),open(src,'rb').read(),mode))
size=sum(len(d[1]) for d in data)//1024+1
c=[]
for f in sorted(os.listdir(ctl)):
    x=open(os.path.join(ctl,f),'rb').read().replace(b'\r',b'')
    if f=='control' and b'Installed-Size' not in x: x=x.replace(b'Architecture:',b'Installed-Size: %d\nArchitecture:'%size,1)
    c.append((f,x,0o644 if f in('control','conffiles') else 0o755))
def ent(n,d): return ('%-16s%-12d%-6d%-6d%-8s%-10d`\n'%(n,now,0,0,'100644',len(d))).encode()+d+(b'\n' if len(d)&1 else b'')
open(out,'wb').write(b'!<arch>\n'+ent('debian-binary',b'2.0\n')+ent('control.tar.gz',tgz(c))+ent('data.tar.gz',tgz(data)))
print('built',os.path.basename(out),os.path.getsize(out),'bytes,',len(data),'files')