"""Builds a flat APT repository. usage: py -I mkrepo.py <folder with .deb files> <output folder>"""
import sys,os,gzip,bz2,hashlib,io,tarfile,shutil,email.utils
src,out=sys.argv[1:3]
def ar(d):
    i=8; o={}
    while i+60<=len(d):
        h=d[i:i+60]; n=h[:16].decode().strip().rstrip('/'); z=int(h[48:58]); o[n]=d[i+60:i+60+z]; i+=60+z+(z&1)
    return o
P=[]
for f in sorted(os.listdir(src)):
    if not f.endswith('.deb'): continue
    d=open(os.path.join(src,f),'rb').read(); a=ar(d)
    k=next(k for k in a if k.startswith('control.tar')); t=tarfile.open(fileobj=io.BytesIO(a[k]),mode='r:*')
    c=next(t.extractfile(m).read().decode() for m in t if m.name.lstrip('./')=='control').replace('\r','').strip('\n')
    shutil.copyfile(os.path.join(src,f),os.path.join(out,f))
    head,desc=c.split('Description:',1); H=lambda n:hashlib.new(n,d).hexdigest()
    P.append(head+'Filename: ./%s\nSize: %d\nMD5sum: %s\nSHA1: %s\nSHA256: %s\nDescription:%s\n'%(f,len(d),H('md5'),H('sha1'),H('sha256'),desc)); print('indexed',f)
data=('\n'.join(P)).encode()
files={'Packages':data,'Packages.gz':gzip.compress(data,9,mtime=0),'Packages.bz2':bz2.compress(data)}
for n,b in files.items(): open(os.path.join(out,n),'wb').write(b)
r='Origin: AppleTV3-Restoration\nLabel: AppleTV3-Restoration\nSuite: stable\nCodename: stable\nArchitectures: iphoneos-arm\nComponents: main\nDate: %s\n'%email.utils.formatdate(usegmt=True)
for t,n in (('MD5Sum','md5'),('SHA1','sha1'),('SHA256','sha256')): r+=t+':\n'+''.join(' %s %d %s\n'%(hashlib.new(n,b).hexdigest(),len(b),f) for f,b in files.items())
open(os.path.join(out,'Release'),'wb').write(r.encode())