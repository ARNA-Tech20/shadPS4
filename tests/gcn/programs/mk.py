import subprocess,sys,re
# input file blocks: "@name [=hex ...] [u=..]" then asm lines
def enc(asm,cpu):
    p=subprocess.run(['llvm-mc-20','-triple=amdgcn','-mcpu='+cpu,'-show-encoding'],input=asm,capture_output=True,text=True)
    if 'error' in p.stderr: return None,p.stderr
    w=[]
    for m in re.finditer(r'encoding: \[([^\]]*)\]',p.stdout):
        b=m.group(1).split(',')
        w.append(b)
    return w,p.stdout
def main(src,out,cpu='bonaire'):
    blocks=open(src).read().split('@')[1:]
    o=open(out,'w')
    for b in blocks:
        h,_,body=b.partition('\n'); 
        # use object output to resolve branches
        p=subprocess.run(['llvm-mc-20','-triple=amdgcn','-mcpu='+cpu,'-filetype=obj','-o','/tmp/pipe/t.o'],input=body,capture_output=True,text=True)
        if p.returncode: print('ASM',h,p.stderr[:200]); continue
        subprocess.run(['llvm-objcopy-20','-O','binary','--only-section=.text','/tmp/pipe/t.o','/tmp/pipe/t.bin'],check=True)
        d=open('/tmp/pipe/t.bin','rb').read()
        parts=h.split(); 
        o.write(parts[0]+' '+' '.join('%08x'%int.from_bytes(d[i:i+4],'little') for i in range(0,len(d),4))+' '+' '.join(parts[1:])+'\n')
main(*sys.argv[1:])
