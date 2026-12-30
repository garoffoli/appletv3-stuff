# Lists tar entries that use the ustar prefix field, or names dpkg 1.14 on the Apple TV would misplace.
import sys,gzip
def ar(d):
    i=8; out={}
    while i+60<=len(d):
        h=d[i:i+60]; n=h[:16].decode().strip().rstrip('/'); z=int(h[48:58]); out[n]=d[i+60:i+60+z]; i+=60+z+(z&1)
    return out
for p in sys.argv[1:]:
    a=ar(open(p,'rb').read()); print(p.split('\\')[-1], list(a))
    for k,v in a.items():
        if not k.endswith('.tar.gz'): continue
        t=gzip.decompress(v); i=0; n=pre=lng=nodot=0; kinds=set()
        while i+512<=len(t) and t[i]!=0:
            h=t[i:i+512]; size=int(h[124:136].strip(b'\0 ') or b'0',8); n+=1; kinds.add((h[257:265],chr(h[156])))
            if h[257:263]==b'ustar\0' and h[345]!=0: pre+=1
            if h[156:157] in (b'L',b'x',b'g'): lng+=1
            if not h[:2] in (b'./',b'.\0'): nodot+=1
            i+=512+(size+511)//512*512
        print('  ',k,'entries',n,'prefix-field',pre,'extended',lng,'no ./',nodot,kinds)