import struct, sys
import os
base=os.path.dirname(os.path.abspath(__file__))+'/'
img=bytearray(open(base+'emucon/fat.img.clean','rb').read())
boot=open(base+'boot.bin','rb').read()
ker=open(base+sys.argv[3],'rb').read()
ksecs=(len(ker)+511)//512
assert 512 + len(ker) <= 960*512, 'kernel overlaps partition'
img[0:446]=boot[0:446]
img[446:510]=b'\0'*64
img[510:512]=b'\x55\xaa'
img[512:960*512]=b'\0'*(960*512-512)
img[512:512+len(ker)]=ker
struct.pack_into('<H', img, 436, ksecs)
total=len(img)//512
psize=total-960
def chs(lba):
    c=lba//(63*16); h=(lba//63)%16; s=lba%63+1
    if c>1023: return bytes([254,255,255])
    return bytes([h, s|((c>>8)<<6), c&0xff])
img[446:462]=bytes([0x80])+chs(960)+bytes([0x06])+chs(960+psize-1)+struct.pack('<II',960,psize)
po=960*512
bps,spc,res,nfats,rootents=struct.unpack_from('<HBHBH',img,po+11)
fatsz=struct.unpack_from('<H',img,po+22)[0]
fat_off=po+res*512
root_off=po+(res+nfats*fatsz)*512
data_off=root_off+rootents*32
def getfat(c): return struct.unpack_from('<H',img,fat_off+c*2)[0]
def setfat(c,v):
    for i in range(nfats): struct.pack_into('<H',img,po+(res+i*fatsz)*512+c*2,v)
for spec in sys.argv[4:]:
    name,path=spec.split('=',1)
    content=open(path,'rb').read()
    n=max(1,(len(content)+511)//512)
    free=[]; c=2
    while len(free)<n:
        if getfat(c)==0: free.append(c)
        c+=1
    for i,c in enumerate(free):
        setfat(c, free[i+1] if i+1<n else 0xFFFF)
        off=data_off+(c-2)*512
        img[off:off+512]=content[i*512:(i+1)*512].ljust(512,b'\0')
    slot=None
    for i in range(rootents):
        if img[root_off+i*32] in (0,0xe5): slot=i; break
    nm,ext=(name.split('.')+[''])[:2]
    img[root_off+slot*32:root_off+slot*32+32]=struct.pack('<8s3sB10xHHHI',nm.encode().ljust(8),ext.encode().ljust(3),0x20,0,0,free[0],len(content))
open(sys.argv[1],'wb').write(img)
print('wrote',sys.argv[1],'kernel',len(ker),'bytes',ksecs,'sectors; partition 1 at LBA 960,',psize,'sectors')
