import random,struct
exec(open('gends.py').read().split('def prog(')[0])
random.seed(7); out=[]
H='s_mov_b32 m0, -1\nv_mov_b32 v1, 16\n'
def raw(name,exp,body): out.append('@%s '%name+' '.join('=%x'%(x&M32) for x in exp)+' u=0,0,0,0\n'+H+''.join('v_mov_b32 v%d, 0\n'%i for i in range(20,24))+body+'\nbuffer_store_dwordx4 v[20:23], off, s[0:3], 0\ns_endpgm\n')
def movs(r,vals): return ''.join('v_mov_b32 v%d, 0x%x\n'%(r+i,v&M32) for i,v in enumerate(vals))
def q(x): return [x&M32,x>>32]
def ud(x): return struct.unpack('<Q',struct.pack('<d',x))[0]
# src2
O={**{k:v for k,v in mk(32).items()}}
def src2(b,op,fn,t,a,dist,i):
    w=b//32; enc=(dist//4)&0x7fff; o0=enc&0xff; o1=enc>>8
    nm={'add_u':'add_src2_u','sub_u':'sub_src2_u','rsub_u':'rsub_src2_u','inc_u':'inc_src2_u','dec_u':'dec_src2_u','min_i':'min_src2_i','max_i':'max_src2_i','min_u':'min_src2_u','max_u':'max_src2_u','and_b':'and_src2_b','or_b':'or_src2_b','xor_b':'xor_src2_b','write':'write_src2_b','min_f':'min_src2_f','max_f':'max_src2_f'}[op]
    e=fn(t,a); st='ds_write_b%d'%b; rr=lambda r:'v%d'%r if w==1 else 'v[%d:%d]'%(r,r+1)
    base=64
    body='v_mov_b32 v1, %d\nv_mov_b32 v8, %d\n'%(base,base+dist)+movs(2,q(t))+movs(4,q(a))+'%s v1, %s\n%s v8, %s\n'%(st,rr(2),st,rr(4))+'ds_%s%d v1 offset:%d\n'%(nm,b,enc)+'ds_read_b%d %s, v1\nds_read_b%d %s, v8'%(b,rr(20),b,rr(22))
    ea=(q(e) if w==2 else [e,0]); eb=q(a) if w==2 else [a,0]
    raw('src2_%s%d_%d'%(op,b,i),ea+eb,body)
for b,V in((32,V32),(64,V64)):
    F=mk(b); M=M32 if b==32 else M64
    for op in ('add_u','sub_u','rsub_u','inc_u','dec_u','min_i','max_i','min_u','max_u','and_b','or_b','xor_b'):
        for i,(t,a,c) in enumerate(V): src2(b,op,lambda t,a:F[op](t,a,0),t&M,a&M,[16,-16,8,-8][i%4],i)
    for i,(t,a,c) in enumerate(V): src2(b,'write',lambda t,a:a,t,a,8,i)
    conv=u if b==32 else ud
    for n,fn in(('min_f',min),('max_f',max)):
        for i,(t,a) in enumerate([(1.5,2.5),(-1.0,-3.0),(4.0,0.5),(-2.0,3.0),(3.0,-2.0),(0.0,-1.5)]): src2(b,n,lambda t,a,fn=fn: conv(fn(struct.unpack('<f',struct.pack('<I',t))[0] if b==32 else d(t),struct.unpack('<f',struct.pack('<I',a))[0] if b==32 else d(a))),conv(t),conv(a),16,i)
# distance in the upper bits of the address
raw('src2_addr_bits',[12,0,7,0],'v_mov_b32 v1, 64\nv_mov_b32 v8, 96\nv_mov_b32 v2,5\nv_mov_b32 v4,7\nds_write_b32 v1,v2\nds_write_b32 v8,v4\nv_mov_b32 v9, 0x%x\nds_add_src2_u32 v9 offset:0x8000\nds_read_b32 v20,v1\nds_read_b32 v22,v8'%(64|(8<<17)))
raw('src2_addr_bits_neg',[12,0,7,0],'v_mov_b32 v1, 64\nv_mov_b32 v8, 32\nv_mov_b32 v2,5\nv_mov_b32 v4,7\nds_write_b32 v1,v2\nds_write_b32 v8,v4\nv_mov_b32 v9, 0x%x\nds_add_src2_u32 v9 offset:0x8000\nds_read_b32 v20,v1\nds_read_b32 v22,v8'%((64|(-8<<17))&M32))
# f64
FV=[(1.5,2.5),(-1.0,-3.0),(4.0,0.5),(-2.0,3.0),(3.0,-2.0),(0.0,-1.5),(1e300,-1e300),(float('inf'),1.0),(float('-inf'),1.0),(5e-324,1.0),(1.0,1.0)]
for n,fn in(('min',min),('max',max)):
    for i,(t,a) in enumerate(FV):
        e=ud(fn(t,a)); T=movs(2,q(ud(t)))+movs(4,q(ud(a)))+'ds_write_b64 v1, v[2:3] offset:8\n'
        raw('ds_%s_f64_%d'%(n,i),[0,0]+q(e),T+'ds_%s_f64 v1, v[4:5] offset:8\nds_read_b64 v[22:23], v1 offset:8'%n)
        raw('ds_%s_rtn_f64_%d'%(n,i),q(ud(t))+q(e),T+'ds_%s_rtn_f64 v[20:21], v1, v[4:5] offset:8\nds_read_b64 v[22:23], v1 offset:8'%n)
        for g in(0,1): raw('buf_f%s_x2_%d_%d'%(n,i,g),(q(ud(t)) if g else q(ud(a)))+q(e),'v_mov_b32 v1, 8\n'+movs(2,q(ud(t)))+movs(4,q(ud(a)))+'buffer_store_dwordx2 v[2:3], v1, s[0:3], 0 offen\nbuffer_atomic_f%s_x2 v[4:5], v1, s[0:3], 0 offen%s\nv_mov_b32 v20,v4\nv_mov_b32 v21,v5\nbuffer_load_dwordx2 v[22:23], v1, s[0:3], 0 offen'%(n,' glc' if g else ''))
for i,(t,a,c) in enumerate([(1.5,1.5,7.0),(1.5,2.5,7.0)]):
    e=ud(c if t==a else t); T=movs(2,q(ud(t)))+movs(4,q(ud(a)))+movs(6,q(ud(c)))
    raw('ds_cmpst_f64_%d'%i,[0,0]+q(e),T+'ds_write_b64 v1, v[2:3]\nds_cmpst_f64 v1, v[4:5], v[6:7]\nds_read_b64 v[22:23], v1')
    raw('ds_cmpst_rtn_f64_%d'%i,q(ud(t))+q(e),T+'ds_write_b64 v1, v[2:3]\nds_cmpst_rtn_f64 v[20:21], v1, v[4:5], v[6:7]\nds_read_b64 v[22:23], v1')
    raw('buf_fcmpswap_x2_%d'%i,q(ud(t))+q(e),'v_mov_b32 v1, 8\n'+movs(2,q(ud(t)))+movs(4,q(ud(c)))+movs(6,q(ud(a)))+'buffer_store_dwordx2 v[2:3], v1, s[0:3], 0 offen\nbuffer_atomic_fcmpswap_x2 v[4:7], v1, s[0:3], 0 offen glc\nv_mov_b32 v20,v4\nv_mov_b32 v21,v5\nbuffer_load_dwordx2 v[22:23], v1, s[0:3], 0 offen')
# exchange 2 x 64
A,B=0x1111222233334444,0x5555666677778888; X,Y=0x9999aaaabbbbcccc,0xddddeeeeffff0000
I=movs(2,q(A))+movs(4,q(B))+movs(6,q(X))+movs(8,q(Y))
raw('xchg2_64_old',q(A)+q(B),I+'ds_write2_b64 v1,v[2:3],v[4:5] offset0:1 offset1:3\nds_wrxchg2_rtn_b64 v[20:23],v1,v[6:7],v[8:9] offset0:1 offset1:3')
raw('xchg2_64_new',q(X)+q(Y),I+'ds_write2_b64 v1,v[2:3],v[4:5] offset0:1 offset1:3\nds_wrxchg2_rtn_b64 v[20:23],v1,v[6:7],v[8:9] offset0:1 offset1:3\nds_read2_b64 v[20:23],v1 offset0:1 offset1:3')
raw('xchg2st_64_old',q(A)+q(B),I+'ds_write2st64_b64 v1,v[2:3],v[4:5] offset0:1 offset1:2\nds_wrxchg2st64_rtn_b64 v[20:23],v1,v[6:7],v[8:9] offset0:1 offset1:2')
raw('xchg2st_64_new',q(X)+q(Y),I+'ds_write2st64_b64 v1,v[2:3],v[4:5] offset0:1 offset1:2\nds_wrxchg2st64_rtn_b64 v[20:23],v1,v[6:7],v[8:9] offset0:1 offset1:2\nds_read2st64_b64 v[20:23],v1 offset0:1 offset1:2')
for i,(t,a,c) in enumerate([(5,7,9),(7,5,1),(5,5,3),(0xfffffff0,0x10,2),(0,1,0xffffffff)]):
    raw('ds_wrap_%d'%i,[t,0,(t-a if t>=a else t+c),0],movs(2,[t,a,c])+'ds_write_b32 v1,v2 offset:4\nds_wrap_rtn_b32 v20,v1,v3,v4 offset:4\nds_read_b32 v22,v1 offset:4')
C=[0x80000005,0x7,0xffffffff,0x12345678]; T=[1,2,3,4]; W=[(c&0x7fffffff) if c>>31 else t for c,t in zip(C,T)]
raw('condxchg64',T[:2]+W[:2],movs(2,T)+movs(6,C)+'ds_write_b64 v1,v[2:3] offset:8\nds_condxchg32_rtn_b64 v[20:21],v1,v[6:7] offset:8\nds_read_b64 v[22:23],v1 offset:8')
# sums of differences
def sad(a,b,m): return sum(0 if m and ((b>>s)&255)==0 else abs(((a>>s)&255)-((b>>s)&255)) for s in range(0,32,8))
for i in range(12):
    s0=random.getrandbits(64); s1=random.getrandbits(32); s2=[random.getrandbits(32) for _ in range(4)]
    if i%3==0: s1&=0xff00ff00
    if i%4==1: s0=int.from_bytes(bytes([s1&255]*8),'little')
    win=[(s0>>(8*k))&M32 for k in range(4)]; acc=s2[0]|s2[1]<<32
    for nm,m in(('qsad',0),('mqsad',1)):
        r=sum(((sad(win[k],s1,m)+((acc>>(16*k))&0xffff))&0xffff)<<(16*k) for k in range(4))
        raw('%s_%d'%(nm,i),q(r)+[0,0],movs(2,q(s0))+movs(4,[s1])+movs(6,s2)+'v_%s_pk_u16_u8 v[20:21], v[2:3], v4, v[6:7]'%nm)
    raw('mqsad32_%d'%i,[(sad(win[k],s1,1)+s2[k])&M32 for k in range(4)],movs(2,q(s0))+movs(4,[s1])+movs(6,s2)+'v_mqsad_u32_u8 v[20:23], v[2:3], v4, v[6:9]')
raw('qsad_dst_src',q(sum(((sad(((0x0102030405060708>>(8*k))&M32),0x11121314,0)+k+1)&0xffff)<<(16*k) for k in range(4)))+[0,0],movs(20,q(0x0102030405060708))+movs(4,[0x11121314])+movs(6,[0x00020001,0x00040003])+'v_qsad_pk_u16_u8 v[20:21], v[20:21], v4, v[6:7]')
# trig_preop
words=[0xa2f9836e,0x4e441529,0xfc2757d1,0xf534ddc0,0xdb629599,0x3c439041,0xfe5163ab,0xdebbc561,0xb7246e3a,0x424dd2e0,0x06492eea,0x09d1921c,0xfe1deb1c,0xb129a73e,0xe88235f5,0x2ebb4484,0xe99c7026,0xb45f7e41,0x3991d639,0x835339f4,0x9c845f8b,0xbdf9283b,0x1ff897ff,0xde05980f,0xef2f118b,0x5a0a6d1f,0x6d367ecf,0x27cb09b7,0x4f463f66,0x9e5fea2d,0x7527bac7,0xebe5f17b,0x3d0739f7,0x8a5292ea,0x6bfb5fb1,0x1f8d5d08,0x56033046,0xfc7b6bab]; big=0
def trig(xb,seg):
    e=(xb>>52)&0x7ff; sh=(seg&31)*53+(max(0,e-1077)); idx=sh>>5; bs=sh&31
    if idx+2>=len(words): return 0
    hi=(words[idx]<<32|words[idx+1]); lo=words[idx+2]<<32
    if bs: hi=((hi<<bs)|(lo>>(64-bs)))&M64
    v=float(hi>>11); sc=-53-sh+(128 if e>=1968 else 0)
    import math
    return ud(math.ldexp(v,sc))
for i,(x,seg) in enumerate([(1.0,0),(1.0,1),(1.0,2),(1e10,0),(1e30,0),(1e30,1),(1e30,2),(1e200,0),(1e200,2),(1.7e308,0),(1.7e308,1),(1e100,5),(3.0,19),(1.0,21),(1e300,31),(2.0**54,0),(2.0**55,0),(2.0**86,1),(1e290,0),(-1e30,1)]):
    raw('trig_%d'%i,q(trig(ud(x),seg))+[0,0],movs(2,q(ud(x)))+movs(4,[seg])+'v_trig_preop_f64 v[20:21], v[2:3], v4')
# scalar relative moves
S=''.join('s_mov_b32 s%d, 0x%x\n'%(20+i,0x100+i) for i in range(8))
def out4(regs): return ''.join('\nv_mov_b32 v%d, s%d'%(20+i,r) for i,r in enumerate(regs))
for m in (0,1,3,6):
    for dyn in(0,1):
        set0='s_mov_b32 m0, %d\n'%m if not dyn else 'v_mov_b32 v9, %d\nv_readfirstlane_b32 s40, v9\ns_and_b32 m0, s40, 7\n'%m
        raw('smovrels32_%d_%d'%(m,dyn),[0x100+m,0x101,0,0],S+set0+'s_movrels_b32 s30, s20\nv_mov_b32 v20,s30\nv_mov_b32 v21,s21')
        raw('smovrels64_%d_%d'%(m,dyn),[0x100+m,0x101+m,0,0],S+set0+'s_movrels_b64 s[30:31], s[20:21]\nv_mov_b32 v20,s30\nv_mov_b32 v21,s31')
        e=[0x100+k for k in range(8)]; e[m]=0x55; raw('smovreld32_%d_%d'%(m,dyn),e[:4],S+set0+'s_movreld_b32 s20, 0x55'+out4([20,21,22,23]))
        raw('smovreld32b_%d_%d'%(m,dyn),e[4:],S+set0+'s_movreld_b32 s20, 0x55'+out4([24,25,26,27]))
        e=[0x100+k for k in range(8)]; e[m]=0x111; e[m+1]=0x222; raw('smovreld64_%d_%d'%(m,dyn),e[4:],S+'s_mov_b32 s32,0x111\ns_mov_b32 s33,0x222\n'+set0+'s_movreld_b64 s[20:21], s[32:33]'+out4([24,25,26,27]))
raw('smovrels_loop',[sum(0x100+k for k in range(8)),0,0,0],S+'s_mov_b32 s40, 0\ns_mov_b32 s41, 0\nL0:\ns_mov_b32 m0, s40\ns_movrels_b32 s42, s20\ns_add_u32 s41, s41, s42\ns_add_u32 s40, s40, 1\ns_cmp_lt_u32 s40, 8\ns_cbranch_scc1 L0\nv_mov_b32 v20, s41')
raw('nops',[7,9,0,0],'s_icache_inv\ns_dcache_inv\ns_dcache_inv_vol\ns_sethalt 0\ns_setkill 0\ns_incperflevel 1\ns_decperflevel 1\nv_clrexcp\ns_cbranch_cdbgsys L1\ns_cbranch_cdbguser L1\ns_cbranch_cdbgsys_or_user L1\ns_cbranch_cdbgsys_and_user L1\ns_setvskip 0, 0\nv_mov_b32 v20, 7\nL1:\nv_mov_b32 v21, 9')
for k,n in enumerate(['s_icache_inv', 's_dcache_inv', 's_dcache_inv_vol', 's_sethalt 0', 's_setkill 0', 's_incperflevel 1', 's_decperflevel 1', 'v_clrexcp', 's_cbranch_cdbgsys L1', 's_setvskip 0, 0']): raw('nop_%d'%k,[7,9,0,0],n+'\nv_mov_b32 v20, 7\nL1:\nv_mov_b32 v21, 9')
raw('nope64',[7,9,0,0],'v_nop_e64\nv_nop\nv_mov_b32 v20, 7\nv_mov_b32 v21, 9')
open('/tmp/pipe/new.s','w').write('\n'.join(out)); print(len(out))
