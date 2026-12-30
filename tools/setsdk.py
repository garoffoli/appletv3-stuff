"""Declares iOS 8.0 / SDK 8.4 in a Mach-O program built by the 2009 linker, which cannot. Without it iOS treats the program
as an old one and allows it only TLS 1.0. Sign it (ldid -S) afterwards. usage: py -I setsdk.py <in> <out>"""
import sys,struct
b=bytearray(open(sys.argv[1],'rb').read())
magic,cpu,sub,kind,n,size,flags=struct.unpack_from('<7I',b,0); assert magic==0xfeedface
end=28+size; first=len(b); p=28
for _ in range(n):
    c,l=struct.unpack_from('<2I',b,p); assert c!=0x25,'already declared'
    if c==1:
        for k in range(struct.unpack_from('<I',b,p+48)[0]):
            off=struct.unpack_from('<I',b,p+56+k*68+40)[0]
            if off: first=min(first,off)
    p+=l
assert end+16<=first and not any(b[end:end+16]),'no room'
struct.pack_into('<4I',b,end,0x25,16,0x00080000,0x00080400); struct.pack_into('<2I',b,16,n+1,size+16)
open(sys.argv[2],'wb').write(b); print('declared iOS 8.0, SDK 8.4')
