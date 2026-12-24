exec(open('gends.py').read().split('def prog(')[0]); out=[]
V32=V32; V64=V64
names={'add_u':'add','sub_u':'sub','inc_u':'inc','dec_u':'dec','min_i':'smin','max_i':'smax','min_u':'umin','max_u':'umax','and_b':'and','or_b':'or','xor_b':'xor','cmpst_b':'cmpswap','wrxchg_b':'swap'}
def prog(name,b,ins,t,a,c,glc,e):
    w=b//32
    ret=t if glc else (a if w==2 else a)
    L=['@%s =%x =%x =%x =%x u=0,0,0,0'%(name,ret&M32,(ret>>32) if w==2 else (c&M32 if 0 else 0),e&M32,e>>32)]
    L+=['v_mov_b32 v1, 8']
    for r,v in ((2,t),(4,a if 'cmpswap' not in ins else c),(4+w,c if 'cmpswap' not in ins else a)):
        for k in range(w): L.append('v_mov_b32 v%d, 0x%x'%(r+k,(v>>(32*k))&M32))
    rr=lambda r,n=1:'v%d'%r if n==1 else 'v[%d:%d]'%(r,r+n-1)
    st='dword' if w==1 else 'dwordx2'
    L.append('buffer_store_%s %s, v1, s[0:3], 0 offen'%(st,rr(2,w)))
    d=rr(4,w*2 if 'cmpswap' in ins else w)
    L.append('%s %s, v1, s[0:3], 0 offen%s'%(ins,d,' glc' if glc else ''))
    L.append('v_mov_b32 v20, v4'); L.append('v_mov_b32 v21, %s'%('v5' if w==2 else '0'))
    L.append('v_mov_b32 v23,0'); L.append('buffer_load_%s %s, v1, s[0:3], 0 offen'%(st,rr(22,w)))
    if not glc: L[0]=L[0].replace(L[0].split()[1],'=%x'%((c if 'cmpswap' in ins else a)&M32)).replace(L[0].split()[2],'=%x'%(((c if 'cmpswap' in ins else a)>>32)),1) if 0 else '@%s =%x =%x =%x =%x u=0,0,0,0'%(name,(c if 'cmpswap' in ins else a)&M32,((c if 'cmpswap' in ins else a)>>32) if w==2 else 0,e&M32,e>>32)
    L+=['buffer_store_dwordx4 v[20:23], off, s[0:3], 0','s_endpgm']; out.append('\n'.join(L)+'\n')
for b,V in ((32,V32),(64,V64)):
    F=mk(b)
    for n,a in names.items():
        for i,(t,x,c) in enumerate(V):
            for g in (0,1): prog('buf_%s%s_%d_%d'%(a,'' if b==32 else '_x2',i,g),b,'buffer_atomic_%s%s'%(a,'' if b==32 else '_x2'),t,x,c,g,F[n](t,x,c))
for a,fn in(('fmin',min),('fmax',max)):
    for i,(t,x) in enumerate([(1.5,2.5),(-1.0,-3.0),(4.0,0.5)]):
        for g in(0,1): prog('buf_%s_%d_%d'%(a,i,g),32,'buffer_atomic_'+a,u(t),u(x),0,g,u(fn(t,x)))
open('/tmp/pipe/buf.s','w').write('\n'.join(out))
