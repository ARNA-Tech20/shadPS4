#define O2(x) (u32(OpcodeVOP2::x)+256)
#define O1(x) (u32(OpcodeVOP1::x)+384)
#define O3(x) u32(OpcodeVOP3::x)
#define OC(x) u32(Shader::Gcn::OpcodeVOPC::x)
#define R [](const I4&i)->u64
static u32 bfeu(u32 a,u32 o,u32 w){o&=31;w&=31; if(!w)return 0; return o+w<32?(a<<(32-o-w))>>(32-w):a>>o;}
static u32 bfei(u32 a,u32 o,u32 w){o&=31;w&=31; if(!w)return 0; return o+w<32?u32(s32(a<<(32-o-w))>>(32-w)):u32(s32(a)>>o);}
static int cubeid(float x,float y,float z){ if(std::fabs(z)>=std::fabs(x)&&std::fabs(z)>=std::fabs(y))return z<0?5:4; if(std::fabs(y)>=std::fabs(x))return y<0?3:2; return x<0?1:0;}
static u32 sad8(u32 a,u32 b){u32 r=0; for(int k=0;k<4;k++){int x=(a>>(8*k))&255,y=(b>>(8*k))&255; r+=std::abs(x-y);} return r;}
static u32 f2h_rtz(float f){ u32 x=U(f),s=(x>>16)&0x8000; if(std::isnan(f))return s|0x7e00; double a=std::fabs(double(f)); if(std::isinf(f))return s|0x7c00; if(a>=65504.0)return s|0x7bff; if(a<std::ldexp(1.0,-24))return s; int e; std::frexp(a,&e); e-=1; if(e<-14)return s|u32(std::floor(std::ldexp(a,24))); return s|((e+15)<<10)|(u32(std::floor(std::ldexp(a,10-e)))&0x3ff);}
static u32 f2h(float f){ return U(f)==0?0: 0;}
static void vc(std::string n,u32 op,S s,std::function<bool(const I4&)> r,bool f64=false){ cases.push_back({n,{v3(op,106,V0,f64?V2:V1,ZERO),VCCSEL},INT,s,[r](const I4&i)->u64{return r(i)?1:0;}});}
static float omod(float f,int o){return o==1?f*2:o==2?f*4:o==3?f/2:f;}
static void build(){
  auto nn=[](const I4&i){return !std::isnan(F(i[0]))&&!std::isnan(F(i[1]))&&!std::isnan(F(i[2]));};
  // ---- VOP2
  vop("V_ADD_F32",O2(V_ADD_F32),FLT,SF,R{return U(F(i[0])+F(i[1]));});
  vop("V_SUB_F32",O2(V_SUB_F32),FLT,SF,R{return U(F(i[0])-F(i[1]));});
  vop("V_SUBREV_F32",O2(V_SUBREV_F32),FLT,SF,R{return U(F(i[1])-F(i[0]));});
  vop("V_MUL_F32",O2(V_MUL_F32),FLT,SF,R{return U(F(i[0])*F(i[1]));});
  vop("V_MUL_LEGACY_F32",O2(V_MUL_LEGACY_F32),FLT,SF,R{float a=F(i[0]),b=F(i[1]); return U(a==0||b==0?0.f:a*b);});
  vop("V_MUL_I32_I24",O2(V_MUL_I32_I24),INT,SI,R{return u32(sx24(i[0])*(s64)sx24(i[1]));});
  vop("V_MUL_HI_I32_I24",O2(V_MUL_HI_I32_I24),INT,SI,R{return u32((sx24(i[0])*(s64)sx24(i[1]))>>32);});
  vop("V_MUL_U32_U24",O2(V_MUL_U32_U24),INT,SI,R{return u32(u64(ux24(i[0]))*ux24(i[1]));});
  vop("V_MUL_HI_U32_U24",O2(V_MUL_HI_U32_U24),INT,SI,R{return u32((u64(ux24(i[0]))*ux24(i[1]))>>32);});
  vop("V_MIN_LEGACY_F32",O2(V_MIN_LEGACY_F32),FLT,SF,R{return F(i[0])<F(i[1])?i[0]:i[1];});
  vop("V_MAX_LEGACY_F32",O2(V_MAX_LEGACY_F32),FLT,SF,R{return F(i[0])>=F(i[1])?i[0]:i[1];});
  vop("V_MIN_F32",O2(V_MIN_F32),FLT,SF,R{return U(minf(F(i[0]),F(i[1])));});
  vop("V_MAX_F32",O2(V_MAX_F32),FLT,SF,R{return U(maxf(F(i[0]),F(i[1])));});
  vop("V_MIN_I32",O2(V_MIN_I32),INT,SI,R{return u32(std::min(s32(i[0]),s32(i[1])));});
  vop("V_MAX_I32",O2(V_MAX_I32),INT,SI,R{return u32(std::max(s32(i[0]),s32(i[1])));});
  vop("V_MIN_U32",O2(V_MIN_U32),INT,SI,R{return std::min(i[0],i[1]);});
  vop("V_MAX_U32",O2(V_MAX_U32),INT,SI,R{return std::max(i[0],i[1]);});
  vop("V_LSHR_B32",O2(V_LSHR_B32),INT,SI,R{return i[0]>>(i[1]&31);});
  vop("V_LSHRREV_B32",O2(V_LSHRREV_B32),INT,SI,R{return i[1]>>(i[0]&31);});
  vop("V_ASHR_I32",O2(V_ASHR_I32),INT,SI,R{return u32(s32(i[0])>>(i[1]&31));});
  vop("V_ASHRREV_I32",O2(V_ASHRREV_I32),INT,SI,R{return u32(s32(i[1])>>(i[0]&31));});
  vop("V_LSHL_B32",O2(V_LSHL_B32),INT,SI,R{return i[0]<<(i[1]&31);});
  vop("V_LSHLREV_B32",O2(V_LSHLREV_B32),INT,SI,R{return i[1]<<(i[0]&31);});
  vop("V_AND_B32",O2(V_AND_B32),INT,SI,R{return i[0]&i[1];});
  vop("V_OR_B32",O2(V_OR_B32),INT,SI,R{return i[0]|i[1];});
  vop("V_XOR_B32",O2(V_XOR_B32),INT,SI,R{return i[0]^i[1];});
  vop("V_BFM_B32",O2(V_BFM_B32),INT,SI,R{return ((1u<<(i[0]&31))-1)<<(i[1]&31);});
  cases.push_back({"V_MAC_F32",{v3(O2(V_MAC_F32),2,V0,V1)|0,mov(0,V2)},FLT,SFS,R{return U(F(i[0])*F(i[1])+F(i[2]));},1,nullptr,2e-6});
  cases.push_back({"V_MAC_LEGACY_F32",{v3(O2(V_MAC_LEGACY_F32),2,V0,V1),mov(0,V2)},FLT,SFS,R{float a=F(i[0]),b=F(i[1]); return U((a==0||b==0?0.f:a*b)+F(i[2]));},1,nullptr,2e-6});
  cases.push_back({"V_MADMK_F32",{(u64(U(3.5f))<<32)|(u32(OpcodeVOP2::V_MADMK_F32)<<25)|(0<<17)|(1<<9)|u32(V0)},FLT,SFS,R{return U(F(i[0])*3.5f+F(i[1]));},1,nullptr,2e-6});
  cases.push_back({"V_MADAK_F32",{(u64(U(3.5f))<<32)|(u32(OpcodeVOP2::V_MADAK_F32)<<25)|(0<<17)|(1<<9)|u32(V0)},FLT,SFS,R{return U(F(i[0])*F(i[1])+3.5f);},1,nullptr,2e-6});
  vop("V_BCNT_U32_B32",O2(V_BCNT_U32_B32),INT,SI,R{return u32(std::popcount(i[0]))+i[1];});
  vop("V_LDEXP_F32",O2(V_LDEXP_F32),FLT,SF,R{s32 e=std::clamp(s32(i[1]),-1000,1000); float r=std::ldexp(F(i[0]),e); return isden(U(r))?U(r)&0x80000000u:U(r);});
  vop("V_LDEXP_F32.small",O2(V_LDEXP_F32),FLT,SI,R{s32 e=std::clamp(s32(i[1]),-1000,1000); float r=std::ldexp(F(i[0]),e); return isden(U(r))?U(r)&0x80000000u:U(r);},0,[](const I4&i){return !isden(i[0]);});
  vop("V_CVT_PK_U16_U32",O2(V_CVT_PK_U16_U32),INT,SI,R{return std::min(i[0],65535u)|(std::min(i[1],65535u)<<16);});
  vop("V_CVT_PK_I16_I32",O2(V_CVT_PK_I16_I32),INT,SI,R{auto c=[](u32 x){return u32(std::clamp(s32(x),-32768,32767))&0xffff;}; return c(i[0])|(c(i[1])<<16);});
  vop("V_CVT_PKNORM_I16_F32",O2(V_CVT_PKNORM_I16_F32),INT,SFN,R{auto c=[](u32 x){return u32(s32(std::nearbyint(std::clamp(F(x),-1.f,1.f)*32767.f)))&0xffff;}; return c(i[0])|(c(i[1])<<16);});
  vop("V_CVT_PKNORM_U16_F32",O2(V_CVT_PKNORM_U16_F32),INT,SFN,R{auto c=[](u32 x){return u32(s32(std::nearbyint(std::clamp(F(x),0.f,1.f)*65535.f)))&0xffff;}; return c(i[0])|(c(i[1])<<16);});
  vop("V_CVT_PKRTZ_F16_F32",O2(V_CVT_PKRTZ_F16_F32),INT,SFN,R{return f2h_rtz(F(i[0]))|(f2h_rtz(F(i[1]))<<16);},0,[](const I4&i){auto s=[](u32 x){float a=std::fabs(F(x)); return a==0||a>=6.2e-5f;}; return s(i[0])&&s(i[1]);});
  // carries: result and vcc
  auto carry=[&](const char*n,u32 op,auto fn){ cases.push_back({n,{v3b(op,0,106,V0,V1)},INT,SI,[fn](const I4&i)->u64{return u32(fn(i));}});
     cases.push_back({std::string(n)+".vcc",{v3b(op,3,106,V0,V1),VCCSEL},INT,SI,[fn](const I4&i)->u64{return (fn(i)>>32)&1;}}); };
  carry("V_ADD_I32",O2(V_ADD_I32),[](const I4&i){return u64(i[0])+i[1];});
  carry("V_SUB_I32",O2(V_SUB_I32),[](const I4&i){return u64(i[0])-i[1];});
  carry("V_SUBREV_I32",O2(V_SUBREV_I32),[](const I4&i){return u64(i[1])-i[0];});
  // with carry in from v2 bit0 (v_cmp_ne_u32 v2&1)
  auto carry3=[&](const char*n,u32 op,auto fn){ std::vector<u64> pre{v3(O2(V_AND_B32),2,V2,ONE),v3(OC(V_CMP_NE_U32),106,V2,ZERO)};
     auto a=pre; a.push_back(v3b(op,0,106,V0,V1,VCC)); cases.push_back({n,a,INT,SI,[fn](const I4&i)->u64{return u32(fn(i));}});
     auto b=pre; b.push_back(v3b(op,3,106,V0,V1,VCC)); b.push_back(VCCSEL); cases.push_back({std::string(n)+".vcc",b,INT,SI,[fn](const I4&i)->u64{return (fn(i)>>32)&1;}}); };
  carry3("V_ADDC_U32",O2(V_ADDC_U32),[](const I4&i){return u64(i[0])+i[1]+(i[2]&1);});
  carry3("V_SUBB_U32",O2(V_SUBB_U32),[](const I4&i){return u64(i[0])-i[1]-(i[2]&1);});
  carry3("V_SUBBREV_U32",O2(V_SUBBREV_U32),[](const I4&i){return u64(i[1])-i[0]-(i[2]&1);});
  // ---- VOP1
  auto v1=[&](const char*n,u32 op,K k,S s,std::function<u64(const I4&)> r,double tol=0,std::function<bool(const I4&)> ok=nullptr){ vop(n,op,k,s,r,tol,ok);};
  v1("V_CVT_F32_I32",O1(V_CVT_F32_I32),FLT,SI,R{return U(float(s32(i[0])));});
  v1("V_CVT_F32_U32",O1(V_CVT_F32_U32),FLT,SI,R{return U(float(i[0]));});
  v1("V_CVT_U32_F32",O1(V_CVT_U32_F32),INT,SF,R{return satu32(std::trunc(F(i[0])));});
  v1("V_CVT_I32_F32",O1(V_CVT_I32_F32),INT,SF,R{return u32(sat32(std::trunc(F(i[0]))));});
  v1("V_CVT_FLR_I32_F32",O1(V_CVT_FLR_I32_F32),INT,SF,R{return u32(sat32(std::floor(F(i[0]))));});
  v1("V_CVT_RPI_I32_F32",O1(V_CVT_RPI_I32_F32),INT,SF,R{return u32(sat32(std::floor(double(F(i[0]))+0.5)));});
  v1("V_CVT_OFF_F32_I4",O1(V_CVT_OFF_F32_I4),FLT,SI,R{return U(float(s32(i[0]<<28)>>28)/16.f);});
  v1("V_CVT_F32_UBYTE0",O1(V_CVT_F32_UBYTE0),FLT,SI,R{return U(float(i[0]&255));});
  v1("V_CVT_F32_UBYTE1",O1(V_CVT_F32_UBYTE1),FLT,SI,R{return U(float((i[0]>>8)&255));});
  v1("V_CVT_F32_UBYTE2",O1(V_CVT_F32_UBYTE2),FLT,SI,R{return U(float((i[0]>>16)&255));});
  v1("V_CVT_F32_UBYTE3",O1(V_CVT_F32_UBYTE3),FLT,SI,R{return U(float(i[0]>>24));});
  v1("V_FRACT_F32",O1(V_FRACT_F32),FLT,SFN,R{float x=F(i[0]); return U(x-std::floor(x));},1e-6,[](const I4&i){return !std::isinf(F(i[0]));});
  v1("V_TRUNC_F32",O1(V_TRUNC_F32),FLT,SF,R{return U(std::trunc(F(i[0])));});
  v1("V_CEIL_F32",O1(V_CEIL_F32),FLT,SF,R{return U(std::ceil(F(i[0])));});
  v1("V_RNDNE_F32",O1(V_RNDNE_F32),FLT,SF,R{return U(std::nearbyint(F(i[0])));});
  v1("V_FLOOR_F32",O1(V_FLOOR_F32),FLT,SF,R{return U(std::floor(F(i[0])));});
  v1("V_EXP_F32",O1(V_EXP_F32),FLT,SFS,R{return U(std::exp2(F(i[0])));},3e-6,[](const I4&i){return std::fabs(F(i[0]))<120;});
  v1("V_EXP_LEGACY_F32",O1(V_EXP_LEGACY_F32),FLT,SFS,R{return U(std::exp2(F(i[0])));},3e-6,[](const I4&i){return std::fabs(F(i[0]))<120;});
  v1("V_LOG_F32",O1(V_LOG_F32),FLT,SFN,R{return U(std::log2(F(i[0])));},3e-6);
  v1("V_LOG_LEGACY_F32",O1(V_LOG_LEGACY_F32),FLT,SFN,R{return U(std::log2(F(i[0])));},3e-6);
  v1("V_LOG_CLAMP_F32",O1(V_LOG_CLAMP_F32),FLT,SFN,R{float x=std::log2(F(i[0])); return U(x==-INFINITY?-3.4028234663852886e38f:x);},3e-6);
  v1("V_RCP_F32",O1(V_RCP_F32),FLT,SF,R{return U(1.f/F(i[0]));},3e-6);
  v1("V_RCP_IFLAG_F32",O1(V_RCP_IFLAG_F32),FLT,SF,R{return U(1.f/F(i[0]));},3e-6);
  v1("V_RCP_CLAMP_F32",O1(V_RCP_CLAMP_F32),FLT,SF,R{float x=1.f/F(i[0]); return U(x==INFINITY?3.4028234663852886e38f:x==-INFINITY?-3.4028234663852886e38f:x);},3e-6);
  v1("V_RSQ_F32",O1(V_RSQ_F32),FLT,SF,R{return U(1.f/std::sqrt(F(i[0])));},3e-6);
  v1("V_RSQ_CLAMP_F32",O1(V_RSQ_CLAMP_F32),FLT,SF,R{float x=1.f/std::sqrt(F(i[0])); return U(x==INFINITY?3.4028234663852886e38f:x==-INFINITY?-3.4028234663852886e38f:x);},3e-6);
  v1("V_SQRT_F32",O1(V_SQRT_F32),FLT,SF,R{return U(std::sqrt(F(i[0])));},3e-6);
  v1("V_SIN_F32",O1(V_SIN_F32),APX,SFS,R{return U(float(std::sin(double(F(i[0]))*6.283185307179586)));},2e-3,[](const I4&i){return std::fabs(F(i[0]))<=256;});
  v1("V_COS_F32",O1(V_COS_F32),APX,SFS,R{return U(float(std::cos(double(F(i[0]))*6.283185307179586)));},2e-3,[](const I4&i){return std::fabs(F(i[0]))<=256;});
  v1("V_NOT_B32",O1(V_NOT_B32),INT,SI,R{return ~i[0];});
  v1("V_BFREV_B32",O1(V_BFREV_B32),INT,SI,R{u32 r=0; for(int k=0;k<32;k++) r|=((i[0]>>k)&1)<<(31-k); return r;});
  v1("V_FFBH_U32",O1(V_FFBH_U32),INT,SI,R{return i[0]?u32(std::countl_zero(i[0])):~0u;});
  v1("V_FFBL_B32",O1(V_FFBL_B32),INT,SI,R{return i[0]?u32(std::countr_zero(i[0])):~0u;});
  v1("V_FFBH_I32",O1(V_FFBH_I32),INT,SI,R{u32 x=s32(i[0])<0?~i[0]:i[0]; return x?u32(std::countl_zero(x)):~0u;});
  v1("V_FREXP_EXP_I32_F32",O1(V_FREXP_EXP_I32_F32),INT,SF,R{float x=F(i[0]); if(!std::isfinite(x))return 0; int e; std::frexp(x,&e); return u32(e);});
  v1("V_FREXP_MANT_F32",O1(V_FREXP_MANT_F32),FLT,SF,R{float x=F(i[0]); if(!std::isfinite(x))return i[0]; int e; return U(std::frexp(x,&e));});
  // f64
  auto fd=[](double d){return UD(d);}; (void)fd;
  cases.push_back({"V_CVT_F64_I32",{v3(O1(V_CVT_F64_I32),0,V0,V0)},INT,SI,R{return UD(double(s32(i[0])));},2});
  cases.push_back({"V_CVT_F64_U32",{v3(O1(V_CVT_F64_U32),0,V0,V0)},INT,SI,R{return UD(double(i[0]));},2});
  cases.push_back({"V_CVT_F64_F32",{v3(O1(V_CVT_F64_F32),0,V0,V0)},DBL,SFN,R{return UD(double(F(i[0])));},2});
  cases.push_back({"V_CVT_F32_F64",{v3(O1(V_CVT_F32_F64),0,V0,V0)},FLT,SD,R{return U(float(D(i[0],i[1])));},1,nullptr,1e-7});
  cases.push_back({"V_CVT_I32_F64",{v3(O1(V_CVT_I32_F64),0,V0,V0)},INT,SD,R{return u32(sat32(std::trunc(D(i[0],i[1]))));}});
  cases.push_back({"V_CVT_U32_F64",{v3(O1(V_CVT_U32_F64),0,V0,V0)},INT,SD,R{return satu32(std::trunc(D(i[0],i[1])));}});
  vopd("V_TRUNC_F64",O1(V_TRUNC_F64),SD,R{return UD(std::trunc(D(i[0],i[1])));});
  vopd("V_CEIL_F64",O1(V_CEIL_F64),SD,R{return UD(std::ceil(D(i[0],i[1])));});
  vopd("V_RNDNE_F64",O1(V_RNDNE_F64),SD,R{return UD(std::nearbyint(D(i[0],i[1])));});
  vopd("V_FLOOR_F64",O1(V_FLOOR_F64),SD,R{return UD(std::floor(D(i[0],i[1])));});
  vopd("V_FRACT_F64",O1(V_FRACT_F64),SD,R{double x=D(i[0],i[1]); return UD(x-std::floor(x));},1e-9,[](const I4&i){return std::isfinite(D(i[0],i[1]));});
  vopd("V_RCP_F64",O1(V_RCP_F64),SD,R{return UD(1.0/D(i[0],i[1]));},1e-6);
  vopd("V_RSQ_F64",O1(V_RSQ_F64),SD,R{return UD(1.0/std::sqrt(D(i[0],i[1])));},1e-6);
  vopd("V_SQRT_F64",O1(V_SQRT_F64),SD,R{return UD(std::sqrt(D(i[0],i[1])));},1e-6);
  cases.push_back({"V_FREXP_EXP_I32_F64",{v3(O1(V_FREXP_EXP_I32_F64),0,V0,V0)},INT,SD,R{double x=D(i[0],i[1]); if(!std::isfinite(x))return 0; int e; std::frexp(x,&e); return u32(e);}});
  vopd("V_FREXP_MANT_F64",O1(V_FREXP_MANT_F64),SD,R{double x=D(i[0],i[1]); if(!std::isfinite(x))return UD(x); int e; return UD(std::frexp(x,&e));});
  vopd("V_ADD_F64",O3(V_ADD_F64),SD,R{return UD(D(i[0],i[1])+D(i[2],i[3]));});
  vopd("V_MUL_F64",O3(V_MUL_F64),SD,R{return UD(D(i[0],i[1])*D(i[2],i[3]));});
  vopd("V_MIN_F64",O3(V_MIN_F64),SD,R{return UD(std::fmin(D(i[0],i[1]),D(i[2],i[3])));});
  vopd("V_MAX_F64",O3(V_MAX_F64),SD,R{return UD(std::fmax(D(i[0],i[1]),D(i[2],i[3])));});
  vopd("V_FMA_F64",O3(V_FMA_F64),SD,R{return UD(std::fma(D(i[0],i[1]),D(i[2],i[3]),D(i[2],i[3])));},1e-12);
  cases.push_back({"V_LDEXP_F64",{v3(O2(V_AND_B32),2,V2,SOperand9(159)),v3(O3(V_LDEXP_F64),0,V0,V2)},DBL,SD,R{return UD(std::ldexp(D(i[0],i[1]),int(i[2]&31)));},2});
  // ---- VOP3
  vop("V_MAD_LEGACY_F32",O3(V_MAD_LEGACY_F32),FLT,SFS,R{float a=F(i[0]),b=F(i[1]); return U((a==0||b==0?0.f:a*b)+F(i[2]));},2e-6);
  vop("V_MAD_F32",O3(V_MAD_F32),FLT,SFS,R{return U(F(i[0])*F(i[1])+F(i[2]));},2e-6);
  vop("V_MAD_I32_I24",O3(V_MAD_I32_I24),INT,SI,R{return u32(sx24(i[0])*(s64)sx24(i[1]))+i[2];});
  vop("V_MAD_U32_U24",O3(V_MAD_U32_U24),INT,SI,R{return u32(u64(ux24(i[0]))*ux24(i[1]))+i[2];});
  vop("V_CUBEID_F32",O3(V_CUBEID_F32),FLT,SFN,R{return U(float(cubeid(F(i[0]),F(i[1]),F(i[2]))));});
  vop("V_CUBESC_F32",O3(V_CUBESC_F32),FLT,SFN,R{float x=F(i[0]),y=F(i[1]),z=F(i[2]); int c=cubeid(x,y,z); return U(c>=4?(z<0?-x:x):c>=2?x:(x<0?z:-z));});
  vop("V_CUBETC_F32",O3(V_CUBETC_F32),FLT,SFN,R{float x=F(i[0]),y=F(i[1]),z=F(i[2]); int c=cubeid(x,y,z); return U(c>=4?-y:c>=2?(y<0?-z:z):-y);});
  vop("V_CUBEMA_F32",O3(V_CUBEMA_F32),FLT,SFN,R{float x=F(i[0]),y=F(i[1]),z=F(i[2]); int c=cubeid(x,y,z); return U(2*(c>=4?z:c>=2?y:x));});
  vop("V_BFE_U32",O3(V_BFE_U32),INT,SI,R{return bfeu(i[0],i[1],i[2]);});
  vop("V_BFE_I32",O3(V_BFE_I32),INT,SI,R{return bfei(i[0],i[1],i[2]);});
  vop("V_BFI_B32",O3(V_BFI_B32),INT,SI,R{return (i[0]&i[1])|(~i[0]&i[2]);});
  vop("V_FMA_F32",O3(V_FMA_F32),FLT,SFS,R{return U(std::fma(F(i[0]),F(i[1]),F(i[2])));},2e-6);
  vop("V_LERP_U8",O3(V_LERP_U8),INT,SI,R{u32 r=0; for(int k=0;k<32;k+=8) r|=((((i[0]>>k)&255)+((i[1]>>k)&255)+((i[2]>>k)&1))>>1)<<k; return r;});
  vop("V_ALIGNBIT_B32",O3(V_ALIGNBIT_B32),INT,SI,R{return u32(Q(i[1],i[0])>>(i[2]&31));});
  vop("V_ALIGNBYTE_B32",O3(V_ALIGNBYTE_B32),INT,SI,R{return u32(Q(i[1],i[0])>>(8*(i[2]&3)));});
  vop("V_MIN3_F32",O3(V_MIN3_F32),FLT,SF,R{return U(minf(minf(F(i[0]),F(i[1])),F(i[2])));});
  vop("V_MAX3_F32",O3(V_MAX3_F32),FLT,SF,R{return U(maxf(maxf(F(i[0]),F(i[1])),F(i[2])));});
  vop("V_MED3_F32",O3(V_MED3_F32),FLT,SF,R{float a=F(i[0]),b=F(i[1]),c=F(i[2]); if(std::isnan(a)||std::isnan(b)||std::isnan(c))return U(minf(minf(a,b),c)); return U(std::max(std::min(a,b),std::min(std::max(a,b),c)));});
  vop("V_MIN3_I32",O3(V_MIN3_I32),INT,SI,R{return u32(std::min({s32(i[0]),s32(i[1]),s32(i[2])}));});
  vop("V_MIN3_U32",O3(V_MIN3_U32),INT,SI,R{return std::min({i[0],i[1],i[2]});});
  vop("V_MAX3_I32",O3(V_MAX3_I32),INT,SI,R{return u32(std::max({s32(i[0]),s32(i[1]),s32(i[2])}));});
  vop("V_MAX3_U32",O3(V_MAX3_U32),INT,SI,R{return std::max({i[0],i[1],i[2]});});
  vop("V_MED3_I32",O3(V_MED3_I32),INT,SI,R{s32 a=i[0],b=i[1],c=i[2]; return u32(std::max(std::min(a,b),std::min(std::max(a,b),c)));});
  vop("V_MED3_U32",O3(V_MED3_U32),INT,SI,R{u32 a=i[0],b=i[1],c=i[2]; return std::max(std::min(a,b),std::min(std::max(a,b),c));});
  vop("V_SAD_U8",O3(V_SAD_U8),INT,SI,R{return sad8(i[0],i[1])+i[2];});
  vop("V_SAD_HI_U8",O3(V_SAD_HI_U8),INT,SI,R{return (sad8(i[0],i[1])<<16)+i[2];});
  vop("V_SAD_U16",O3(V_SAD_U16),INT,SI,R{return u32(std::abs(int(i[0]&0xffff)-int(i[1]&0xffff)))+u32(std::abs(int(i[0]>>16)-int(i[1]>>16)))+i[2];});
  vop("V_SAD_U32",O3(V_SAD_U32),INT,SI,R{return (i[0]>i[1]?i[0]-i[1]:i[1]-i[0])+i[2];});
  vop("V_MSAD_U8",O3(V_MSAD_U8),INT,SI,R{u32 r=i[2]; for(int k=0;k<32;k+=8){int x=(i[0]>>k)&255,y=(i[1]>>k)&255; if(y) r+=std::abs(x-y);} return r;});
  cases.push_back({"V_CVT_PK_U8_F32",{v3(O1(V_CVT_F32_I32),0,V0,V0),v3(O3(V_CVT_PK_U8_F32),0,V0,V1,V2)},INT,SI,R{u32 v=u32(std::clamp<s64>(s32(i[0]),0,255)); u32 sh=8*(i[1]&3); return (i[2]&~(255u<<sh))|(v<<sh);}});
  vop("V_MUL_LO_U32",O3(V_MUL_LO_U32),INT,SI,R{return i[0]*i[1];});
  vop("V_MUL_HI_U32",O3(V_MUL_HI_U32),INT,SI,R{return u32((u64(i[0])*i[1])>>32);});
  vop("V_MUL_LO_I32",O3(V_MUL_LO_I32),INT,SI,R{return i[0]*i[1];});
  vop("V_MUL_HI_I32",O3(V_MUL_HI_I32),INT,SI,R{return u32((s64(s32(i[0]))*s32(i[1]))>>32);});
  cases.push_back({"V_MAD_U64_U32",{v3b(O3(V_MAD_U64_U32),0,106,V0,V1,V2)},INT,SI,R{return u64(i[0])*i[1]+Q(i[2],i[3]);},2});
  cases.push_back({"V_MAD_I64_I32",{v3b(O3(V_MAD_I64_I32),0,106,V0,V1,V2)},INT,SI,R{return u64(s64(s32(i[0]))*s32(i[1]))+Q(i[2],i[3]);},2});
  cases.push_back({"V_LSHL_B64",{v3(O3(V_LSHL_B64),0,V0,V2)},INT,SI,R{return Q(i[0],i[1])<<(i[2]&63);},2});
  cases.push_back({"V_LSHR_B64",{v3(O3(V_LSHR_B64),0,V0,V2)},INT,SI,R{return Q(i[0],i[1])>>(i[2]&63);},2});
  cases.push_back({"V_ASHR_I64",{v3(O3(V_ASHR_I64),0,V0,V2)},INT,SI,R{return u64(s64(Q(i[0],i[1]))>>(i[2]&63));},2});
  vop("V_MULLIT_F32",O3(V_MULLIT_F32),FLT,SFS,R{float a=F(i[0]),b=F(i[1]),c=F(i[2]); if(b==-3.4028234663852886e38f||b==-INFINITY||std::isnan(b)||!(c>0))return U(-3.4028234663852886e38f); return U(a==0||b==0?0.f:a*b);},1e-6);
  vop("V_DIV_FIXUP_F32",O3(V_DIV_FIXUP_F32),FLT,SF,R{float q=F(i[0]),d=F(i[1]),n=F(i[2]); bool s=std::signbit(d)!=std::signbit(n); if(std::isnan(n))return U(n); if(std::isnan(d))return U(d); if(d==0&&n==0)return 0xffc00000u; if(std::isinf(d)&&std::isinf(n))return 0xffc00000u; if(d==0||std::isinf(n))return U(s?-INFINITY:INFINITY); if(std::isinf(d)||n==0)return U(s?-0.f:0.f); int en,ed; std::frexp(n,&en); std::frexp(d,&ed); return U(s?-std::fabs(q):std::fabs(q));});
  // modifiers
  cases.push_back({"V_ADD_F32 abs/neg",{v3(O2(V_ADD_F32),0,V0,V1,S0,1,2)},FLT,SF,R{return U(std::fabs(F(i[0]))-F(i[1]));}});
  cases.push_back({"V_ADD_F32 neg|abs|",{v3(O2(V_ADD_F32),0,V0,V1,S0,2,2)},FLT,SF,R{return U(F(i[0])-std::fabs(F(i[1])));}});
  for(int o=1;o<4;o++) cases.push_back({"V_MUL_F32 omod"+std::to_string(o),{v3(O2(V_MUL_F32),0,V0,V1,S0,0,0,o)},FLT,SFS,[o](const I4&i)->u64{return U(omod(F(i[0])*F(i[1]),o));},1,nullptr,1e-6});
  cases.push_back({"V_ADD_F32 clamp",{v3(O2(V_ADD_F32),0,V0,V1,S0,0,0,0,true)},FLT,SFN,R{float r=F(i[0])+F(i[1]); return U(std::isnan(r)?0.f:std::clamp(r,0.f,1.f));}});
  cases.push_back({"V_MAD_F32 neg2",{v3(O3(V_MAD_F32),0,V0,V1,V2,0,4)},FLT,SFS,R{return U(F(i[0])*F(i[1])-F(i[2]));},1,nullptr,2e-6});
  cases.push_back({"V_CNDMASK neg",{v3(OC(V_CMP_NE_U32),106,V2,ZERO),v3(256,0,V0,V1,VCC,0,3)},INT,SI,R{return (i[2]?i[1]:i[0])^0x80000000u;}});
  cases.push_back({"V_MAX_F32 abs2",{v3(O2(V_MAX_F32),0,V0,V1,S0,3,0)},FLT,SF,R{return U(maxf(std::fabs(F(i[0])),std::fabs(F(i[1]))));}});
  // ---- compares
  #define CF(n,e) vc(#n,OC(n),SF,[](const I4&i)->bool{float a=F(i[0]),b=F(i[1]);(void)a;(void)b; return e;});
  #define un (std::isnan(a)||std::isnan(b))
  CF(V_CMP_F_F32,false) CF(V_CMP_LT_F32,a<b) CF(V_CMP_EQ_F32,a==b) CF(V_CMP_LE_F32,a<=b) CF(V_CMP_GT_F32,a>b) CF(V_CMP_LG_F32,!un&&a!=b) CF(V_CMP_GE_F32,a>=b) CF(V_CMP_O_F32,!un) CF(V_CMP_U_F32,un)
  CF(V_CMP_NGE_F32,!(a>=b)) CF(V_CMP_NLG_F32,!(a<b||a>b)) CF(V_CMP_NGT_F32,!(a>b)) CF(V_CMP_NLE_F32,!(a<=b)) CF(V_CMP_NEQ_F32,!(a==b)) CF(V_CMP_NLT_F32,!(a<b)) CF(V_CMP_TRU_F32,true)
  CF(V_CMPS_LT_F32,a<b) CF(V_CMPS_NEQ_F32,!(a==b))
  #define CX(n,e) cases.push_back({#n,{v3(OC(n),106,V0,V1,ZERO),mov(0,V3)|0},INT,SF,[](const I4&i)->u64{return i[0]*0;}}); cases.pop_back(); vc(#n,OC(n),SF,[](const I4&i)->bool{float a=F(i[0]),b=F(i[1]);(void)a;(void)b; return e;}); cases.back().ok=[](const I4&i)->bool{float a=F(i[0]),b=F(i[1]);(void)a;(void)b; return e;};
  CX(V_CMPX_LT_F32,a<b) CX(V_CMPX_O_F32,!un) CX(V_CMPX_U_F32,un) CX(V_CMPX_TRU_F32,true) CX(V_CMPX_NLG_F32,!(a<b||a>b))
  #define CD(n,e) vc(#n,OC(n),SD,[](const I4&i)->bool{double a=D(i[0],i[1]),b=D(i[2],i[3]);(void)a;(void)b; return e;},true);
  CD(V_CMP_LT_F64,a<b) CD(V_CMP_EQ_F64,a==b) CD(V_CMP_LE_F64,a<=b) CD(V_CMP_GT_F64,a>b) CD(V_CMP_LG_F64,!un&&a!=b) CD(V_CMP_GE_F64,a>=b) CD(V_CMP_O_F64,!un) CD(V_CMP_U_F64,un) CD(V_CMP_NGE_F64,!(a>=b)) CD(V_CMP_NLG_F64,!(a<b||a>b)) CD(V_CMP_NGT_F64,!(a>b)) CD(V_CMP_NLE_F64,!(a<=b)) CD(V_CMP_NEQ_F64,!(a==b)) CD(V_CMP_NLT_F64,!(a<b))
  #define CI(n,T,e) vc(#n,OC(n),SI,[](const I4&i)->bool{T a=T(i[0]),b=T(i[1]);(void)a;(void)b; return e;});
  CI(V_CMP_F_I32,s32,false) CI(V_CMP_LT_I32,s32,a<b) CI(V_CMP_EQ_I32,s32,a==b) CI(V_CMP_LE_I32,s32,a<=b) CI(V_CMP_GT_I32,s32,a>b) CI(V_CMP_NE_I32,s32,a!=b) CI(V_CMP_GE_I32,s32,a>=b) CI(V_CMP_TRU_I32,s32,true)
  CI(V_CMP_F_U32,u32,false) CI(V_CMP_LT_U32,u32,a<b) CI(V_CMP_EQ_U32,u32,a==b) CI(V_CMP_LE_U32,u32,a<=b) CI(V_CMP_GT_U32,u32,a>b) CI(V_CMP_NE_U32,u32,a!=b) CI(V_CMP_GE_U32,u32,a>=b) CI(V_CMP_TRU_U32,u32,true)
  #define CQ(n,T,e) vc(#n,OC(n),SI,[](const I4&i)->bool{T a=T(Q(i[0],i[1])),b=T(Q(i[2],i[3]));(void)a;(void)b; return e;},true);
  CQ(V_CMP_F_I64,s64,false) CQ(V_CMP_LT_I64,s64,a<b) CQ(V_CMP_EQ_I64,s64,a==b) CQ(V_CMP_LE_I64,s64,a<=b) CQ(V_CMP_GT_I64,s64,a>b) CQ(V_CMP_NE_I64,s64,a!=b) CQ(V_CMP_GE_I64,s64,a>=b) CQ(V_CMP_TRU_I64,s64,true)
  CQ(V_CMP_F_U64,u64,false) CQ(V_CMP_LT_U64,u64,a<b) CQ(V_CMP_EQ_U64,u64,a==b) CQ(V_CMP_LE_U64,u64,a<=b) CQ(V_CMP_GT_U64,u64,a>b) CQ(V_CMP_NE_U64,u64,a!=b) CQ(V_CMP_GE_U64,u64,a>=b) CQ(V_CMP_TRU_U64,u64,true)
  for(int m=0;m<10;m++){ u32 mask=1u<<m; cases.push_back({"V_CMP_CLASS_F32 "+std::to_string(m),{sopk(0,1,u16(mask)),v3(OC(V_CMP_CLASS_F32),106,V0,S1),VCCSEL},INT,SF,[m](const I4&i)->u64{u32 x=i[0]; float f=F(x); bool s=x>>31; bool r=false; switch(m){case 0:r=std::isnan(f)&&!(x&0x400000);break;case 1:r=std::isnan(f)&&(x&0x400000);break;case 2:r=std::isinf(f)&&s;break;case 3:r=std::isnormal(f)&&s;break;case 4:r=isden(x)&&s;break;case 5:r=f==0&&s;break;case 6:r=f==0&&!s;break;case 7:r=isden(x)&&!s;break;case 8:r=std::isnormal(f)&&!s;break;case 9:r=std::isinf(f)&&!s;} return r;}}); }
  cases.push_back({"V_CMP_CLASS_F32 var",{v3(OC(V_CMP_CLASS_F32),106,V0,V1),VCCSEL},INT,SI,R{u32 x=i[0]; float f=F(x); bool s=x>>31; int c=std::isnan(f)?((x&0x400000)?1:0):std::isinf(f)?(s?2:9):isden(x)?(s?4:7):f==0?(s?5:6):(s?3:8); return (i[1]>>c)&1;},1,[](const I4&i){return !isden(i[0]);}});
  // ---- scalar
  auto s2=[&](const char*n,u32 op,std::function<u64(const I4&)> r,std::function<bool(const I4&)> scc){ cases.push_back({n,{sop2(op,0,0,1),mov(0,S0)},INT,SI,r}); if(scc) cases.push_back({std::string(n)+".scc",{sop2(op,3,0,1),SCCSEL},INT,SI,[scc](const I4&i)->u64{return scc(i);}}); };
  #define OS2(x) u32(OpcodeSOP2::x)
  #define SC [](const I4&i)->bool
  s2("S_ADD_U32",OS2(S_ADD_U32),R{return i[0]+i[1];},SC{return (u64(i[0])+i[1])>>32;});
  s2("S_SUB_U32",OS2(S_SUB_U32),R{return i[0]-i[1];},SC{return i[1]>i[0];});
  s2("S_ADD_I32",OS2(S_ADD_I32),R{return i[0]+i[1];},SC{s64 r=s64(s32(i[0]))+s32(i[1]); return r!=s32(r);});
  s2("S_SUB_I32",OS2(S_SUB_I32),R{return i[0]-i[1];},SC{s64 r=s64(s32(i[0]))-s32(i[1]); return r!=s32(r);});
  s2("S_MIN_I32",OS2(S_MIN_I32),R{return u32(std::min(s32(i[0]),s32(i[1])));},nullptr);
  s2("S_MIN_U32",OS2(S_MIN_U32),R{return std::min(i[0],i[1]);},nullptr);
  s2("S_MAX_I32",OS2(S_MAX_I32),R{return u32(std::max(s32(i[0]),s32(i[1])));},nullptr);
  s2("S_MAX_U32",OS2(S_MAX_U32),R{return std::max(i[0],i[1]);},nullptr);
  #define B2(n,e) s2(#n,OS2(n),R{u32 a=i[0],b=i[1];return u32(e);},SC{u32 a=i[0],b=i[1];return u32(e)!=0;});
  B2(S_AND_B32,a&b) B2(S_OR_B32,a|b) B2(S_XOR_B32,a^b) B2(S_ANDN2_B32,a&~b) B2(S_ORN2_B32,a|~b) B2(S_NAND_B32,~(a&b)) B2(S_NOR_B32,~(a|b)) B2(S_XNOR_B32,~(a^b))
  B2(S_LSHL_B32,a<<(b&31)) B2(S_LSHR_B32,a>>(b&31)) B2(S_ASHR_I32,s32(a)>>(b&31))
  s2("S_BFM_B32",OS2(S_BFM_B32),R{return ((1u<<(i[0]&31))-1)<<(i[1]&31);},nullptr);
  s2("S_MUL_I32",OS2(S_MUL_I32),R{return i[0]*i[1];},nullptr);
  auto sbfe=[](u32 a,u32 b,bool sg)->u32{ u32 o=b&31,w=(b>>16)&0x7f; if(w==0)return 0; u32 x=sg?u32(s32(a)>>o):a>>o; if(o+w>=32)return x; u32 sh=32-w; return sg?u32(s32(x<<sh)>>sh):(x<<sh)>>sh; };
  s2("S_BFE_U32",OS2(S_BFE_U32),[=](const I4&i)->u64{return sbfe(i[0],i[1],false);},[=](const I4&i){return sbfe(i[0],i[1],false)!=0;});
  s2("S_BFE_I32",OS2(S_BFE_I32),[=](const I4&i)->u64{return sbfe(i[0],i[1],true);},[=](const I4&i){return sbfe(i[0],i[1],true)!=0;});
  s2("S_ABSDIFF_I32",OS2(S_ABSDIFF_I32),R{s32 d=s32(i[0]-i[1]); return u32(d<0?0u-u32(d):u32(d));},SC{return i[0]!=i[1];});
  auto s64c=[&](const char*n,u32 op,std::function<u64(const I4&)> r,bool scc){ // S0:1 op S2:3 -> S0:1
     cases.push_back({std::string(n)+".lo",{sop2(op,0,0,2),mov(0,S0)},INT,SI,[r](const I4&i)->u64{return u32(r(i));}}); cases.push_back({std::string(n)+".hi",{sop2(op,0,0,2),mov(0,S1)},INT,SI,[r](const I4&i)->u64{return u32(r(i)>>32);}});
     if(scc) cases.push_back({std::string(n)+".scc",{sop2(op,0,0,2),SCCSEL},INT,SI,[r](const I4&i)->u64{return r(i)!=0;}}); };
  s64c("S_LSHL_B64",OS2(S_LSHL_B64),R{return Q(i[0],i[1])<<(i[2]&63);},true);
  s64c("S_LSHR_B64",OS2(S_LSHR_B64),R{return Q(i[0],i[1])>>(i[2]&63);},true);
  s64c("S_ASHR_I64",OS2(S_ASHR_I64),R{return u64(s64(Q(i[0],i[1]))>>(i[2]&63));},true);
  s64c("S_BFM_B64",OS2(S_BFM_B64),R{return ((1ull<<(i[0]&63))-1)<<(i[2]&63);},false);
  s64c("S_AND_B64",OS2(S_AND_B64),R{return Q(i[0],i[1])&Q(i[2],i[3]);},false);
  s64c("S_OR_B64",OS2(S_OR_B64),R{return Q(i[0],i[1])|Q(i[2],i[3]);},false);
  s64c("S_XOR_B64",OS2(S_XOR_B64),R{return Q(i[0],i[1])^Q(i[2],i[3]);},false);
  s64c("S_ANDN2_B64",OS2(S_ANDN2_B64),R{return Q(i[0],i[1])&~Q(i[2],i[3]);},false);
  s64c("S_ORN2_B64",OS2(S_ORN2_B64),R{return Q(i[0],i[1])|~Q(i[2],i[3]);},false);
  s64c("S_NAND_B64",OS2(S_NAND_B64),R{return ~(Q(i[0],i[1])&Q(i[2],i[3]));},false);
  s64c("S_NOR_B64",OS2(S_NOR_B64),R{return ~(Q(i[0],i[1])|Q(i[2],i[3]));},false);
  s64c("S_XNOR_B64",OS2(S_XNOR_B64),R{return ~(Q(i[0],i[1])^Q(i[2],i[3]));},false);
  static auto bfe64=[](u64 a,u32 b,bool sg)->u64{ u32 o=b&63,w=(b>>16)&0x7f; if(!w)return 0; u64 x=sg?u64(s64(a)>>o):a>>o; if(o+w>=64)return x; u32 sh=64-w; return sg?u64(s64(x<<sh)>>sh):(x<<sh)>>sh; };
  s64c("S_BFE_U64",OS2(S_BFE_U64),R{return bfe64(Q(i[0],i[1]),i[2],false);},true);
  s64c("S_BFE_I64",OS2(S_BFE_I64),R{return bfe64(Q(i[0],i[1]),i[2],true);},true);
  // addc/subb with scc in = (s2&1)
  auto s2c=[&](const char*n,u32 op,std::function<u64(const I4&)> r){ std::vector<u64> pre{sop2(OS2(S_AND_B32),2,2,129)}; auto a=pre; a.push_back(sop2(op,0,0,1)); a.push_back(mov(0,S0)); cases.push_back({n,a,INT,SI,[r](const I4&i)->u64{return u32(r(i));}}); auto b=pre; b.push_back(sop2(op,3,0,1)); b.push_back(sop2(10,0,129,128)); b.push_back(mov(0,S0)); cases.push_back({std::string(n)+".scc",b,INT,SI,[r](const I4&i)->u64{return (r(i)>>32)&1;}}); };
  s2c("S_ADDC_U32",OS2(S_ADDC_U32),R{return u64(i[0])+i[1]+(i[2]&1);});
  s2c("S_SUBB_U32",OS2(S_SUBB_U32),R{return u64(i[0])-i[1]-(i[2]&1);});
  s2c("S_CSELECT_B32",OS2(S_CSELECT_B32),R{return i[2]&1?i[0]:i[1];}); cases.pop_back();
  // SOP1
  #define OS1(x) u32(OpcodeSOP1::x)
  auto s1=[&](const char*n,u32 op,std::function<u64(const I4&)> r,bool scc){ cases.push_back({n,{sop1(op,0,0),mov(0,S0)},INT,SI,r}); if(scc) cases.push_back({std::string(n)+".scc",{sop1(op,3,0),SCCSEL},INT,SI,[r](const I4&i)->u64{return u32(r(i))!=0;}}); };
  auto s1q=[&](const char*n,u32 op,std::function<u64(const I4&)> r){ cases.push_back({std::string(n)+".lo",{sop1(op,0,0),mov(0,S0)},INT,SI,[r](const I4&i)->u64{return u32(r(i));}}); cases.push_back({std::string(n)+".hi",{sop1(op,0,0),mov(0,S1)},INT,SI,[r](const I4&i)->u64{return u32(r(i)>>32);}}); };
  s1("S_NOT_B32",OS1(S_NOT_B32),R{return ~i[0];},true);
  s1q("S_NOT_B64",OS1(S_NOT_B64),R{return ~Q(i[0],i[1]);});
  s1("S_BREV_B32",OS1(S_BREV_B32),R{u32 r=0; for(int k=0;k<32;k++) r|=((i[0]>>k)&1)<<(31-k); return r;},false);
  s1q("S_BREV_B64",OS1(S_BREV_B64),R{u64 q=Q(i[0],i[1]),r=0; for(int k=0;k<64;k++) r|=((q>>k)&1)<<(63-k); return r;});
  s1("S_BCNT0_I32_B32",OS1(S_BCNT0_I32_B32),R{return u32(32-std::popcount(i[0]));},true);
  s1("S_BCNT0_I32_B64",OS1(S_BCNT0_I32_B64),R{return u32(64-std::popcount(Q(i[0],i[1])));},true);
  s1("S_BCNT1_I32_B32",OS1(S_BCNT1_I32_B32),R{return u32(std::popcount(i[0]));},true);
  s1("S_BCNT1_I32_B64",OS1(S_BCNT1_I32_B64),R{return u32(std::popcount(Q(i[0],i[1])));},true);
  s1("S_FF0_I32_B32",OS1(S_FF0_I32_B32),R{return ~i[0]?u32(std::countr_one(i[0])):~0u;},false);
  s1("S_FF0_I32_B64",OS1(S_FF0_I32_B64),R{u64 q=Q(i[0],i[1]); return ~q?u32(std::countr_one(q)):~0u;},false);
  s1("S_FF1_I32_B32",OS1(S_FF1_I32_B32),R{return i[0]?u32(std::countr_zero(i[0])):~0u;},false);
  s1("S_FF1_I32_B64",OS1(S_FF1_I32_B64),R{u64 q=Q(i[0],i[1]); return q?u32(std::countr_zero(q)):~0u;},false);
  s1("S_FLBIT_I32_B32",OS1(S_FLBIT_I32_B32),R{return i[0]?u32(std::countl_zero(i[0])):~0u;},false);
  s1("S_FLBIT_I32_B64",OS1(S_FLBIT_I32_B64),R{u64 q=Q(i[0],i[1]); return q?u32(std::countl_zero(q)):~0u;},false);
  s1("S_FLBIT_I32",OS1(S_FLBIT_I32),R{u32 x=s32(i[0])<0?~i[0]:i[0]; return x?u32(std::countl_zero(x)):~0u;},false);
  s1("S_FLBIT_I32_I64",OS1(S_FLBIT_I32_I64),R{u64 q=Q(i[0],i[1]); if(s64(q)<0)q=~q; return q?u32(std::countl_zero(q)):~0u;},false);
  s1("S_SEXT_I32_I8",OS1(S_SEXT_I32_I8),R{return u32(s32(s8(i[0])));},false);
  s1("S_SEXT_I32_I16",OS1(S_SEXT_I32_I16),R{return u32(s32(s16(i[0])));},false);
  s1("S_ABS_I32",OS1(S_ABS_I32),R{return s32(i[0])<0?0u-i[0]:i[0];},true);
  s1("S_WQM_B32",OS1(S_WQM_B32),R{u32 r=0; for(int k=0;k<32;k+=4) if((i[0]>>k)&15) r|=15u<<k; return r;},true); cases[cases.size()-2].name="S_WQM_B32 (skip)";
  s1("S_QUADMASK_B32",OS1(S_QUADMASK_B32),R{u32 r=0; for(int k=0;k<8;k++) if((i[0]>>(4*k))&15) r|=1u<<k; return r;},true);
  cases.push_back({"S_CMOV_B32",{sop2(OS2(S_AND_B32),2,2,129),sop1(OS1(S_CMOV_B32),0,1),mov(0,S0)},INT,SI,R{return i[2]&1?i[1]:i[0];}});
  cases.push_back({"S_BITSET0_B32",{sop1(OS1(S_BITSET0_B32),0,1),mov(0,S0)},INT,SI,R{return i[0]&~(1u<<(i[1]&31));}});
  cases.push_back({"S_BITSET1_B32",{sop1(OS1(S_BITSET1_B32),0,1),mov(0,S0)},INT,SI,R{return i[0]|(1u<<(i[1]&31));}});
  cases.push_back({"S_BITSET0_B64.lo",{sop1(OS1(S_BITSET0_B64),0,2),mov(0,S0)},INT,SI,R{return u32(Q(i[0],i[1])&~(1ull<<(i[2]&63)));}});
  cases.push_back({"S_BITSET1_B64.hi",{sop1(OS1(S_BITSET1_B64),0,2),mov(0,S1)},INT,SI,R{return (Q(i[0],i[1])|(1ull<<(i[2]&63)))>>32;}});
  // SOPC
  #define OSC(x) u32(OpcodeSOPC::x)
  #define SCMP(n,e) cases.push_back({#n,{sopc(OSC(n),0,1),SCCSEL},INT,SI,R{return e;}});
  SCMP(S_CMP_EQ_I32,i[0]==i[1]) SCMP(S_CMP_LG_I32,i[0]!=i[1]) SCMP(S_CMP_GT_I32,s32(i[0])>s32(i[1])) SCMP(S_CMP_GE_I32,s32(i[0])>=s32(i[1])) SCMP(S_CMP_LT_I32,s32(i[0])<s32(i[1])) SCMP(S_CMP_LE_I32,s32(i[0])<=s32(i[1]))
  SCMP(S_CMP_EQ_U32,i[0]==i[1]) SCMP(S_CMP_LG_U32,i[0]!=i[1]) SCMP(S_CMP_GT_U32,i[0]>i[1]) SCMP(S_CMP_GE_U32,i[0]>=i[1]) SCMP(S_CMP_LT_U32,i[0]<i[1]) SCMP(S_CMP_LE_U32,i[0]<=i[1])
  SCMP(S_BITCMP0_B32,!((i[0]>>(i[1]&31))&1)) SCMP(S_BITCMP1_B32,(i[0]>>(i[1]&31))&1)
  cases.push_back({"S_BITCMP0_B64",{sopc(OSC(S_BITCMP0_B64),0,2),SCCSEL},INT,SI,R{return !((Q(i[0],i[1])>>(i[2]&63))&1);}});
  cases.push_back({"S_BITCMP1_B64",{sopc(OSC(S_BITCMP1_B64),0,2),SCCSEL},INT,SI,R{return (Q(i[0],i[1])>>(i[2]&63))&1;}});
  // SOPK
  #define OSK(x) u32(OpcodeSOPK::x)
  for(u32 imm:{0x0005u,0x7fffu,0x8000u,0xffffu}){ std::string t="#"+std::to_string(imm); s32 si=s16(imm); u32 ui=imm;
    auto k=[&](const char*n,u32 op,std::function<bool(u32)> r){cases.push_back({n+t,{sopk(op,0,u16(imm)),SCCSEL},INT,SI,[r](const I4&i)->u64{return r(i[0]);}});};
    k("S_CMPK_EQ_I32",OSK(S_CMPK_EQ_I32),[=](u32 a){return s32(a)==si;}); k("S_CMPK_LG_I32",OSK(S_CMPK_LG_I32),[=](u32 a){return s32(a)!=si;}); k("S_CMPK_GT_I32",OSK(S_CMPK_GT_I32),[=](u32 a){return s32(a)>si;}); k("S_CMPK_LE_I32",OSK(S_CMPK_LE_I32),[=](u32 a){return s32(a)<=si;});
    k("S_CMPK_EQ_U32",OSK(S_CMPK_EQ_U32),[=](u32 a){return a==ui;}); k("S_CMPK_LG_U32",OSK(S_CMPK_LG_U32),[=](u32 a){return a!=ui;}); k("S_CMPK_GT_U32",OSK(S_CMPK_GT_U32),[=](u32 a){return a>ui;}); k("S_CMPK_GE_U32",OSK(S_CMPK_GE_U32),[=](u32 a){return a>=ui;}); k("S_CMPK_LT_U32",OSK(S_CMPK_LT_U32),[=](u32 a){return a<ui;}); k("S_CMPK_LE_U32",OSK(S_CMPK_LE_U32),[=](u32 a){return a<=ui;});
    cases.push_back({"S_MOVK_I32"+t,{sopk(OSK(S_MOVK_I32),0,u16(imm)),mov(0,S0)},INT,SI,[=](const I4&)->u64{return u32(si);}});
    cases.push_back({"S_ADDK_I32"+t,{sopk(OSK(S_ADDK_I32),0,u16(imm)),mov(0,S0)},INT,SI,[=](const I4&i)->u64{return i[0]+u32(si);}});
    cases.push_back({"S_MULK_I32"+t,{sopk(OSK(S_MULK_I32),0,u16(imm)),mov(0,S0)},INT,SI,[=](const I4&i)->u64{return i[0]*u32(si);}});
  }
}
