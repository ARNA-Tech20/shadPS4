import random,sys
src=open('gencfg2.py').read().split("exec(src); out=[]")[0]; exec(src); 
src=src.replace("        elif k=='save':\n            o=op[1]; s=rd","        elif k in('brz','lab'): pass\n        elif k=='save':\n            o=op[1]; s=rd",1)
src=src.replace("        elif k=='save': L.append","        elif k=='brz': L.append('s_cbranch_execz L%d'%op[1])\n        elif k=='lab': L.append('L%d:'%op[1])\n        elif k=='save': L.append",1)
exec(src); out=[]
random.seed(int(sys.argv[1])); cnt=[0]
def body(d,regs):
    p=[]
    for i in range(random.randrange(1,5)):
        r=random.random()
        if r<.45 and d<3:
            s=10+2*d; c=random.randrange(16); cnt[0]+=1; me=cnt[0]
            p.append(('cmp','vcc',c)); p.append(('save',random.choice(['and','and','andn2','xor']) if 0 else 'and',s,'vcc'))
            if random.random()<.5: p.append(('add',20,random.randrange(1,60)))
            br=random.random()<.7
            if br: p.append(('brz',me))
            p+=body(d+1,regs)
            if br: p.append(('lab',me))
            if random.random()<.4:
                cnt[0]+=1; m2=cnt[0]
                p.append(('ex',*random.choice([('andn2',s,'exec'),('xor','exec',s)]))) if not br else p.append(('ex','xor','exec',s)) if 0 else p.append(('mex',s))
                p+=body(d+1,regs) if not br else []
            p.append(('mex',s))
        else: p.append((random.choice(['mov','add','add']),random.choice([20,21]),random.randrange(1,60)))
    return p
for n in range(200):
    cnt[0]=0; p=body(0,None); out.append(asm('br_%d'%n,p))
open('/tmp/pipe/br.s','w').write('\n'.join(out))
