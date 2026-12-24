import struct,itertools
M32=0xffffffff;M64=(1<<64)-1
def s32(x): x&=M32; return x-(1<<32) if x>>31 else x
def s64(x): x&=M64; return x-(1<<64) if x>>63 else x
def f(x): return struct.unpack('<f',struct.pack('<I',x&M32))[0]
def u(x): return struct.unpack('<I',struct.pack('<f',x))[0]
def d(x): return struct.unpack('<d',struct.pack('<Q',x&M64))[0]
ops={}
def mk(b):
    M=M32 if b==32 else M64; s=s32 if b==32 else s64
    return {'add_u':lambda t,a,c:(t+a)&M,'sub_u':lambda t,a,c:(t-a)&M,'rsub_u':lambda t,a,c:(a-t)&M,'inc_u':lambda t,a,c:0 if t>=a else t+1,'dec_u':lambda t,a,c:a if (t==0 or t>a) else t-1,
     'min_i':lambda t,a,c:min(s(t),s(a))&M,'max_i':lambda t,a,c:max(s(t),s(a))&M,'min_u':lambda t,a,c:min(t,a),'max_u':lambda t,a,c:max(t,a),
     'and_b':lambda t,a,c:t&a,'or_b':lambda t,a,c:t|a,'xor_b':lambda t,a,c:t^a,'mskor_b':lambda t,a,c:(t&~a&M)|c,'cmpst_b':lambda t,a,c:c if t==a else t,'wrxchg_b':lambda t,a,c:a}
V32=[(5,7,9),(7,5,1),(0xfffffff0,0x20,0xff),(0x80000000,1,2),(5,5,0x1234),(0,3,4),(9,0,0xffffffff)]
V64=[(5,7,9),(0xffffffff,1,2),(0x1_0000_0005,0x2_0000_0001,0x3_0000_0007),(0x8000000000000000,1,2),(0x1234_5678_9abc_def0,0x1234_5678_9abc_def0,0xdead_beef_0000_0001),(0,3,4)]
out=[]
def prog(name,b,ins,t,a,c,ret,exp_ret,exp_mem,off=''):
    w=b//32
    L=['@%s =%x =%x =%x =%x u=0,0,0,0'%(name,exp_ret&M32,exp_ret>>32,exp_mem&M32,exp_mem>>32)]
    L+=['s_mov_b32 m0, -1','v_mov_b32 v1, 16','v_mov_b32 v20, 0','v_mov_b32 v21, 0','v_mov_b32 v22,0','v_mov_b32 v23,0']
    for i,(r,v) in enumerate([(2,t),(4,a),(6,c)]):
        for k in range(2): L.append('v_mov_b32 v%d, 0x%x'%(r+k,(v>>(32*k))&M32))
    rr=lambda r:'v%d'%r if w==1 else 'v[%d:%d]'%(r,r+1)
    L.append('ds_write_b%d v1, %s offset:8'%(b,rr(2)))
    L.append(ins.format(d=rr(20),a=rr(4),c=rr(6))+' offset:8')
    L.append('ds_read_b%d %s, v1 offset:8'%(b,rr(22)))
    L+=['buffer_store_dwordx4 v[20:23], off, s[0:3], 0','s_endpgm']
    out.append('\n'.join(L)+'\n')
for b,V in ((32,V32),(64,V64)):
    for n,fn in mk(b).items():
        two=n in('mskor_b','cmpst_b')
        for i,(t,a,c) in enumerate(V):
            e=fn(t,a,c)
            args='v1, {a}'+(', {c}' if two else '')
            if n!='wrxchg_b': prog('ds_%s%d_%d'%(n,b,i),b,'ds_%s%d '%(n,b)+args,t,a,c,False,0,e)
            nm='ds_%s_rtn_%s%d'%(n[:-2],n[-1],b) 
            prog(nm+'_%d'%i,b,nm+' {d}, '+args,t,a,c,True,t,e)
for n,fn in {'min_f':min,'max_f':max}.items():
    for i,(t,a) in enumerate([(1.5,2.5),(-1.0,-3.0),(4.0,0.5)]):
        e=u(fn(t,a)); prog('ds_%s32_%d'%(n,i),32,'ds_%s32 v1, {a}'%n,u(t),u(a),0,0,0,e); prog('ds_%s_rtn_f32_%d'%(n[:3],i),32,'ds_%s_rtn_f32 {d}, v1, {a}'%n[:3],u(t),u(a),0,1,u(t),e)
for i,(t,a,c) in enumerate([(1.5,1.5,7.0),(1.5,2.5,7.0)]):
    e=u(c) if t==a else u(t); prog('ds_cmpst_f32_%d'%i,32,'ds_cmpst_f32 v1, {a}, {c}',u(t),u(a),u(c),0,0,e); prog('ds_cmpst_rtn_f32_%d'%i,32,'ds_cmpst_rtn_f32 {d}, v1, {a}, {c}',u(t),u(a),u(c),0,u(t),e)
def raw(name,exp,body): out.append('@%s '%name+' '.join('=%x'%x for x in exp)+' u=0,0,0,0\ns_mov_b32 m0,-1\nv_mov_b32 v1,16\n'+body+'\nbuffer_store_dwordx4 v[20:23], off, s[0:3], 0\ns_endpgm\n')
I='v_mov_b32 v2,0x8182f3f4\nv_mov_b32 v3,0x11223344\nv_mov_b32 v4,0xa5a6a7a8\nv_mov_b32 v5,0x55667788\nv_mov_b32 v20,0\nv_mov_b32 v21,0\nv_mov_b32 v22,0\nv_mov_b32 v23,0\nds_write_b32 v1,v2\nds_write_b32 v1,v3 offset:4\n'
raw('ds_read_sub1',[0xf4,0xfffffff4,0xf3f4,0xfffff3f4],I+'ds_read_u8 v20,v1\nds_read_i8 v21,v1\nds_read_u16 v22,v1\nds_read_i16 v23,v1')
raw('ds_read_sub2',[0xf3,0xffffff81,0x8182,0xffff8182],I+'ds_read_u8 v20,v1 offset:1\nds_read_i8 v21,v1 offset:3\nds_read_u16 v22,v1 offset:2\nds_read_i16 v23,v1 offset:2')
raw('ds_write8',[0x81a8f3f4,0x7788_3344,0,0],I+'ds_write_b8 v1,v4 offset:2\nds_write_b16 v1,v5 offset:6\nds_read_b32 v20,v1\nds_read_b32 v21,v1 offset:4')
raw('ds_write96',[0x8182f3f4,0x11223344,0xa5a6a7a8,0],I+'ds_write_b96 v1,v[2:4] offset:16\nds_read_b96 v[20:22],v1 offset:16')
raw('ds_write128',[0x8182f3f4,0x11223344,0xa5a6a7a8,0x55667788],I+'ds_write_b128 v1,v[2:5] offset:16\nds_read_b128 v[20:23],v1 offset:16')
raw('ds_write2',[0x8182f3f4,0x11223344,0xa5a6a7a8,0x55667788],I+'ds_write2_b64 v1,v[2:3],v[4:5] offset0:3 offset1:7\nds_read2_b64 v[20:23],v1 offset0:3 offset1:7')
raw('ds_write2st',[0x8182f3f4,0xa5a6a7a8,0,0],I+'ds_write2st64_b32 v1,v2,v4 offset0:1 offset1:2\nds_read2st64_b32 v[20:21],v1 offset0:1 offset1:2')
raw('ds_xchg2',[0x8182f3f4,0x11223344,0xa5a6a7a8,0x55667788],I+'ds_wrxchg2_rtn_b32 v[20:21],v1,v4,v5 offset0:0 offset1:1\nds_read2_b32 v[22:23],v1 offset0:0 offset1:1')
open('/tmp/pipe/ds.s','w').write('\n'.join(out))
