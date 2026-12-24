import random,sys
src=open('gencfg.py').read(); src=src.split("out=[]; end=")[0]
src=src.replace("        elif k=='add':\n            for i in range(4):","        elif k=='sadd': s_[op[1]]=(s_[op[1]]*3+op[2])&0xffffffff; scc=0\n        elif k=='sscc':\n            s_[op[1]]=(s_[op[1]]+op[3])&0xffffffff if s_[op[2]]&1 else s_[op[1]]\n        elif k=='orm': sg[op[1]]=rd(op[2])|rd(op[3])\n        elif k=='addm':\n            for i in range(4):\n                if (ex>>i)&1 and (rd(op[2])>>i)&1: v[i][op[1]]+=op[3]\n        elif k=='vs':\n            for i in range(4):\n                if ex>>i&1: v[i][op[1]]=(v[i][op[1]]+s_[op[2]])&0xffffffff\n        elif k=='add':\n            for i in range(4):",1)
src=src.replace("ex=ALL; sg={}","ex=ALL; s_={20:3,21:4}; sg={}")
src=src.replace("'s_mov_b64 vcc, 0']","'s_mov_b64 vcc, 0','s_mov_b64 s[16:17],0','s_mov_b64 s[18:19],0','s_mov_b32 s20,3','s_mov_b32 s21,4']")
src=src.replace("        elif k=='save': L.append","        elif k=='sadd': L.append('s_mul_i32 s%d, s%d, 3\\ns_add_u32 s%d, s%d, %d'%(op[1],op[1],op[1],op[1],op[2]))\n        elif k=='sscc': L.append('s_bitcmp1_b32 s%d, 0\\ns_mov_b32 s22, %d\\ns_cselect_b32 s22, s22, 0\\ns_add_u32 s%d, s%d, s22'%(op[2],op[3],op[1],op[1]))\n        elif k=='orm': L.append('s_or_b64 %s, %s, %s'%(R(op[1]),R(op[2]),R(op[3])))\n        elif k=='addm': L.append('v_cndmask_b32_e64 v13, 0, %d, %s\\nv_add_i32 v%d, s[30:31], v13, v%d'%(op[3],R(op[2]),op[1],op[1]))\n        elif k=='vs': L.append('v_add_i32 v%d, s[30:31], s%d, v%d'%(op[1],op[2],op[1]))\n        elif k=='save': L.append",1)
exec(src); out=[]; end=[('mex','-1')]
random.seed(int(sys.argv[1]) if len(sys.argv)>1 else 11)
for n in range(200):
    p=[('cmp','vcc',random.randrange(16)),('cmp',16,random.randrange(16)),('cmp',18,random.randrange(16))]; st=[]
    for i in range(random.randrange(4,16)):
        r=random.random(); M=['vcc',16,18]
        if r<.18 and len(st)<3: s=[10,12,14][len(st)]; st.append(s); p.append(('save',random.choice(['and','and','and','xor','andn2','or']),s,random.choice(M)))
        elif r<.28 and st: p.append(('ex',random.choice(['and','xor','andn2','or']),*random.choice([('exec',st[-1]),(st[-1],'exec'),('exec','vcc'),('exec',16)])))
        elif r<.38 and st: p.append(('mex',st.pop()))
        elif r<.42: p.append(('cmpx',random.randrange(16)))
        elif r<.55: p.append(('cmp',random.choice(M),random.randrange(16)))
        elif r<.62: p.append(('orm',random.choice([16,18]),random.choice(M),random.choice(M)))
        elif r<.68: p.append(('addm',random.choice([20,21]),random.choice(M),random.randrange(1,60)))
        elif r<.76: p.append(('sadd',random.choice([20,21]),random.randrange(9)))
        elif r<.80: p.append(('sscc',random.choice([20,21]),random.choice([20,21]),random.randrange(1,20)))
        elif r<.88: p.append(('vs',random.choice([20,21]),random.choice([20,21])))
        else: p.append((random.choice(['mov','add','add']),random.choice([20,21]),random.randrange(1,60)))
    p+=end+[('vs',20,20),('vs',21,21)]; out.append(asm('r2_%d'%n,p))
open('/tmp/pipe/cfg2.s','w').write('\n'.join(out))
