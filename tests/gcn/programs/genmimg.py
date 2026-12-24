import re,sys
src=open('../../../src/shader_recompiler/frontend/opcodes.h').read()
m=re.search(r'enum class OpcodeMIMG[^{]*\{(.*?)\};',src,re.S).group(1)
ops=re.findall(r'(IMAGE_\w+) = (\d+)',m)
def mov(d,v): return ['%08x'%((0b0111111<<25)|(d<<17)|(1<<9)|255),'%08x'%v]
out=[]
for da in(0,1):
  for un in (0,1):
    for n,o in ops:
        o=int(o)
        dm=1 if 'ATOMIC' in n or 'GATHER' in n else 15
        w0=(0b111100<<26)|((o&0x7f)<<18)|(da<<14)|(1<<13 if 'ATOMIC' in n else 0)|(un<<12)|(dm<<8); w1=0|(16<<8)|(2<<16)|(1<<21)
        c=[]
        for r in range(24): c+=mov(r,0x3f000000 if 'SAMPLE' in n or 'GATHER' in n else r&3)
        c+=['%08x'%w0,'%08x'%w1,'e0780000','80001000','bf810000']
        out.append('%s_da%d_un%d %s u=0x2d,0xfff000,0x500000,0'%(n,da,un,' '.join(c)))
open('/tmp/pipe/mimg.txt','w').write('\n'.join(out)+'\n')
print(len(ops))
