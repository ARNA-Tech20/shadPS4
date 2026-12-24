# interpreter-based expected values: 4 threads, each writes one dword. conditions by thread bitmasks
import random
ALL=0xf
class S: pass
def run(prog):
    ex=ALL; sg={}; v=[{0:i,20:100+i,21:200+i} for i in range(4)]; vcc=0
    F=(1<<64)-1
    def rd(x): return {'exec':ex,'vcc':vcc}.get(x) if x in('exec','vcc') else sg.get(x,0)
    for op in prog:
        k=op[0]
        if k=='cmp': 
            m=0
            for i in range(4):
                if ex>>i&1 and (op[2]>>i&1): m|=1<<i
            if op[1]=='vcc': vcc=m
            else: sg[op[1]]=m
        elif k=='cmpx':
            m=0
            for i in range(4):
                if ex>>i&1 and (op[1]>>i&1): m|=1<<i
            ex=m; vcc=m
        elif k=='mov':
            for i in range(4):
                if ex>>i&1: v[i][op[1]]=op[2]
        elif k=='add':
            for i in range(4):
                if ex>>i&1: v[i][op[1]]=(v[i][op[1]]+op[2])&0xffffffff
        elif k=='save':
            o=op[1]; s=rd(op[3]); e=ex
            r={'and':s&e,'or':s|e,'xor':s^e,'andn2':s&~e,'orn2':s|~e,'nand':~(s&e),'nor':~(s|e),'xnor':~(s^e)}[o]&F
            sg[op[2]]=e; ex=r
        elif k=='ex':
            o=op[1]; a=rd(op[2]); b=rd(op[3])
            ex={'and':a&b,'or':a|b,'xor':a^b,'andn2':a&~b,'orn2':a|~b,'nand':~(a&b),'nor':~(a|b),'xnor':~(a^b)}[o]&F
        elif k=='mex': ex=ALL if op[1]=='-1' else rd(op[1])
    return [ (v[i][20]*1000+v[i][21])&0xffffffff for i in range(4)]
def asm(name,prog):
    e=run(prog); L=['@%s '%name+' '.join('=%x'%x for x in e)+' u=0,0,0,0','s_mov_b64 exec, 15' if 0 else 's_nop 0','v_add_i32 v20, vcc, 100, v0','v_add_i32 v21, vcc, 200, v0','v_lshlrev_b32 v9, 2, v0','s_mov_b64 vcc, 0']
    R=lambda x:{'exec':'exec','vcc':'vcc'}.get(x) or 's[%d:%d]'%(x,x+1)
    for op in prog:
        k=op[0]
        if k in('cmp','cmpx'):
            m=op[2] if k=='cmp' else op[1]
            L.append('v_lshr_b32_e32 v10, 0x%x, v0'%m if 0 else 'v_mov_b32 v10, 0x%x'%m); L.append('v_lshrrev_b32 v10, v0, v10'); L.append('v_and_b32 v10, 1, v10')
            L.append('v_cmp_eq_u32_e64 %s, 1, v10'%R(op[1]) if k=='cmp' else 'v_cmpx_eq_u32_e32 1, v10')
        elif k=='mov': L.append('v_mov_b32 v%d, %d'%(op[1],op[2]))
        elif k=='add': L.append('v_add_i32 v%d, s[30:31], %d, v%d'%(op[1],op[2],op[1]))
        elif k=='save': L.append('s_%s_saveexec_b64 %s, %s'%(op[1],R(op[2]),R(op[3])))
        elif k=='ex': L.append('s_%s_b64 exec, %s, %s'%(op[1],R(op[2]),R(op[3])))
        elif k=='mex': L.append('s_mov_b64 exec, %s'%(op[1] if op[1]=='-1' else R(op[1])))
    L+=['v_mul_lo_u32 v11, v20, 1000' if 0 else 'v_mov_b32 v12, 0x3e8','v_mul_lo_u32 v11, v20, v12','v_add_i32 v11, vcc, v11, v21','buffer_store_dword v11, v9, s[0:3], 0 offen','s_endpgm']
    return '\n'.join(L)+'\n'
out=[]; end=[('mex','-1')]
C=5
for m in (0,5,9,15):
  T=lambda n,p:out.append(asm('%s_%x'%(n,m),p))
  T('ifelse_xor',[('cmp','vcc',m),('save','and',10,'vcc'),('mov',20,5),('ex','xor','exec',10),('mov',21,6),('mex',10)])
  T('ifelse_andn2',[('cmp','vcc',m),('save','and',10,'vcc'),('mov',20,5),('ex','andn2',10,'exec'),('mov',21,6),('mex',10)])
  T('if_or',[('cmp','vcc',m),('save','and',10,'vcc'),('add',20,5),('add',21,7),('ex','or','exec',10),('add',21,3)]+end)
  T('noSave_and',[('cmp',12,m),('ex','and','exec',12),('add',20,5),('add',21,7)]+end+[('add',20,1)])
  T('noSave_andn2',[('cmp',12,m),('ex','andn2','exec',12),('add',20,5),('add',21,7)]+end+[('add',20,1)])
  T('nested',[('cmp','vcc',m),('save','and',10,'vcc'),('add',20,5),('cmp','vcc',3),('save','and',14,'vcc'),('add',21,7),('mex',14),('add',21,1),('mex',10),('add',20,2)])
  T('nested_and',[('cmp','vcc',m),('save','and',10,'vcc'),('add',20,5),('cmp','vcc',3),('ex','and','exec','vcc'),('add',21,7),('mex',10),('add',20,2)])
  T('cmpx',[('cmpx',m),('add',20,5),('add',21,7)]+end+[('add',20,1)])
  T('cmpx2',[('cmpx',m),('add',20,5),('cmpx',3),('add',21,7)]+end+[('add',20,1)])
  for o in('and','or','xor','andn2','orn2','nand','nor','xnor'):
    T('save_'+o,[('cmp','vcc',m),('save',o,10,'vcc'),('add',20,5),('add',21,7),('mex',10),('add',20,1)])
    T('two_save_'+o,[('cmp','vcc',m),('cmp',16,6),('save','and',10,'vcc'),('add',20,5),('save',o,14,16),('add',21,7),('mex',14),('add',21,1),('mex',10),('add',20,2)])
    T('ex_'+o,[('cmp','vcc',m),('cmp',16,6),('save','and',10,'vcc'),('add',20,5),('ex',o,'exec',16),('add',21,7),('mex',10),('add',20,1)])
random.seed(3)
for n in range(150):
    p=[('cmp','vcc',random.randrange(16)),('cmp',16,random.randrange(16)),('cmp',18,random.randrange(16))]; st=[]
    for i in range(random.randrange(3,12)):
        r=random.random(); 
        if r<.2 and len(st)<3: s=[10,12,14][len(st)]; st.append(s); p.append(('save',random.choice(['and','and','and','xor','andn2','or','orn2','nand']),s,random.choice(['vcc',16,18])))
        elif r<.4 and st: p.append(('ex',random.choice(['and','xor','andn2','or','xor']),*random.choice([('exec',st[-1]),(st[-1],'exec'),('exec','vcc'),('exec',16)])))
        elif r<.5 and st: p.append(('mex',st.pop()))
        elif r<.55: p.append(('cmpx',random.randrange(16)))
        elif r<.62: p.append(('cmp','vcc',random.randrange(16)))
        else: p.append((random.choice(['mov','add','add']),random.choice([20,21]),random.randrange(1,60)))
        if random.random()<.6: p.append(('add',random.choice([20,21]),random.randrange(1,60)))
    p+=end; out.append(asm('rnd_%d'%n,p))
open('/tmp/pipe/cfg.s','w').write('\n'.join(out))
