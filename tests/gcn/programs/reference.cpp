#include "translator.hpp"
#include "gcn_test_runner.hpp"
#include "instructions.hpp"
#include <array>
#include <bit>
#include <cmath>
#include <cstdio>
#include <cstring>
#include <functional>
#include <random>
#include <string>
#include <vector>
#include <algorithm>
#include <sys/wait.h>
#include <unistd.h>
using I4=std::array<u32,4>;
static float F(u32 x){return std::bit_cast<float>(x);} static u32 U(float f){return std::bit_cast<u32>(f);}
static double D(u32 lo,u32 hi){return std::bit_cast<double>((u64(hi)<<32)|lo);} static u64 UD(double d){return std::bit_cast<u64>(d);}
static u64 Q(u32 lo,u32 hi){return (u64(hi)<<32)|lo;}
enum K{INT,FLT,DBL,APX};         // result comparison
enum S{SI,SF,SD,SFN,SFS};           // inputs: ints, floats, doubles, floats without nan, small floats
struct Case{std::string name; std::vector<u64> code; K k; S s; std::function<u64(const I4&)> ref; int words=1; std::function<bool(const I4&)> ok=nullptr; double tol=0;};
static std::vector<Case> cases;
using enum SOperand9;
static u64 v3(u32 op,int dst,SOperand9 a,SOperand9 b,SOperand9 c=S0,u32 abs=0,u32 neg=0,u32 omod=0,bool clamp=false){
  u64 lo=u64(dst)|(u64(abs)<<8)|(u64(clamp)<<11)|(u64(op)<<17)|(0b110100ull<<26);
  u64 hi=u64(a)|(u64(b)<<9)|(u64(c)<<18)|(u64(omod)<<27)|(u64(neg)<<29);
  return lo|(hi<<32);}
static u64 v3b(u32 op,int dst,int sdst,SOperand9 a,SOperand9 b,SOperand9 c=S0){
  u64 lo=u64(dst)|(u64(sdst)<<8)|(u64(op)<<17)|(0b110100ull<<26); u64 hi=u64(a)|(u64(b)<<9)|(u64(c)<<18); return lo|(hi<<32);}
static u64 mov(int vd,SOperand9 s){return (0b0111111u<<25)|(vd<<17)|(1u<<9)|u32(s);}
static u64 sop2(u32 op,int d,int a,int b){return (0b10u<<30)|(op<<23)|(d<<16)|(b<<8)|a;}
static u64 sop1(u32 op,int d,int a){return (0b101111101u<<23)|(d<<16)|(op<<8)|a;}
static u64 sopc(u32 op,int a,int b){return (0b101111110u<<23)|(op<<16)|(b<<8)|a;}
static u64 sopk(u32 op,int d,u16 imm){return (0b1011u<<28)|(op<<23)|(d<<16)|imm;}
static const SOperand9 V[4]={V0,V1,V2,V3};
#define SCCSEL sop2(10,0,129,128), mov(0,S0)
static const SOperand9 VCC=SOperand9(106), ONE=SOperand9(129), ZERO=SOperand9(128);
#define VCCSEL v3(256,0,ZERO,ONE,VCC)
// vop3 with v0,v1,v2 -> v0
static void vop(std::string n,u32 op,K k,S s,std::function<u64(const I4&)> r,double tol=0,std::function<bool(const I4&)> ok=nullptr){cases.push_back({n,{v3(op,0,V0,V1,V2)},k,s,r,1,ok,tol});}
static void vopd(std::string n,u32 op,S s,std::function<u64(const I4&)> r,double tol=0,std::function<bool(const I4&)> ok=nullptr){ // f64/64-bit: src0=v[0:1] src1=v[2:3]
  cases.push_back({n+".lohi",{v3(op,0,V0,V2,V2)},DBL,s,r,2,ok,tol});}
static u32 fbits(float f){return U(f);}
static s32 sat32(double d){ if(std::isnan(d))return 0; if(d>=2147483647.0)return 2147483647; if(d<=-2147483648.0)return INT32_MIN; return s32(d);}
static u32 satu32(double d){ if(std::isnan(d))return 0; if(d>=4294967295.0)return 0xffffffffu; if(d<=0)return 0; return u32(d);}
static bool isden(u32 x){return (x&0x7f800000)==0&&(x&0x7fffff);}
static s32 sx24(u32 x){return s32(x<<8)>>8;} static u32 ux24(u32 x){return x&0xffffff;}
static float minf(float a,float b){ if(std::isnan(a))return b; if(std::isnan(b))return a; return a<b?a:b;}
static float maxf(float a,float b){ if(std::isnan(a))return b; if(std::isnan(b))return a; return a>b?a:b;}
#include "reference_cases.inc"
static std::vector<I4> inputs(S s){
  std::mt19937 g(1234); std::vector<I4> r;
  static const u32 iv[]={0,1,2,3,5,31,32,33,63,64,0x7f,0x80,0xff,0x7fff,0x8000,0xffff,0x10000,0x7fffff,0x800000,0xffffff,0x1000000,0x7fffffff,0x80000000,0x80000001,0xfffffffe,0xffffffff,0x12345678,0xdeadbeef,0xa5a5a5a5,0x00010010,0x00200000,0x00080018,0x00100018};
  static const float fv[]={0.f,-0.f,1.f,-1.f,.5f,-.5f,1.5f,-1.5f,2.f,2.5f,-2.5f,3.5f,.1f,-.1f,.999999f,7.25f,100.f,-100.f,255.f,256.f,254.4f,300.f,1023.75f,65504.f,65535.f,-65535.f,1e6f,2147483648.f,-2147483648.f,4294967296.f,5e9f,-5e9f,1e30f,-1e30f,1e-10f,-1e-10f,INFINITY,-INFINITY,NAN};
  auto fl=[&](bool nan,bool small)->u32{ for(;;){ float f=fv[g()%(sizeof(fv)/4)]; if(g()%3==0) f=std::ldexp(float(g()%16777216)/8388608.f-1.f,int(g()%12)-2); if(!nan&&std::isnan(f))continue; if(small&&!(std::fabs(f)<=1024.f))continue; return U(f);} };
  int N=(s==SD)?90:160;
  for(int i=0;i<N;i++){ I4 a;
    if(s==SI) for(auto&x:a) x=(g()%4==0)?g():iv[g()%(sizeof(iv)/4)];
    else if(s==SF) for(auto&x:a) x=fl(true,false);
    else if(s==SFN) for(auto&x:a) x=fl(false,false);
    else if(s==SFS) for(auto&x:a) x=fl(false,true);
    else { for(int j=0;j<2;j++){ double d; u32 w; do{ w=fl(true,false);}while(false); d=F(w); if(g()%2) d=std::ldexp(double(g())/4294967296.0-0.5,int(g()%40)-8); u64 q=UD(d); a[2*j]=u32(q); a[2*j+1]=u32(q>>32);} }
    r.push_back(a);} return r;}
static bool same(const Case&c,u64 got,u64 exp){
  if(got==exp) return true;
  if(c.k==INT) return false;
  if(c.k==DBL && c.s!=SD) return false;
  double a,b; if(c.words==2){a=std::bit_cast<double>(got);b=std::bit_cast<double>(exp);} else {a=F(u32(got));b=F(u32(exp)); if(isden(u32(exp))&&(u32(got)&0x7fffffff)==0) return true;}
  if(std::isnan(a)&&std::isnan(b)) return true;
  if(a==b) return true; // -0/+0
  if(std::isnan(a)||std::isnan(b)||std::isinf(a)||std::isinf(b)) return false;
  return std::fabs(a-b)<=c.tol*std::max(1.0,std::fabs(b)) ;
}
static int run(const Case&c){
  std::vector<u32> sp,sp2; try{ sp=TranslateToSpirv(c.code); if(c.words==2){auto k=c.code; k.push_back(mov(0,V1)); sp2=TranslateToSpirv(k);} }catch(std::exception&e){ printf("%-28s MISSING\n",c.name.c_str()); return 1;}
  auto r=gcn_test::Runner::instance(); if(!r){printf("norunner\n");return 1;}
  int bad=0,n=0; 
  for(auto&in:inputs(c.s)){ if(c.ok&&!c.ok(in))continue; bool den=false; if(c.s==SF||c.s==SFN||c.s==SFS) for(auto x:in) den|=isden(x); if(den)continue;
    auto a=(*r)->run<u32>(sp,in); u64 got=a?*a:0xbad; if(c.words==2){auto b=(*r)->run<u32>(sp2,in); got|=u64(b?*b:0xbad)<<32;}
    u64 e=c.ref(in); if(c.words==1) e=u32(e); n++;
    if(!same(c,got,e)){ if(bad++<3) printf("%-28s in %08x %08x %08x %08x (%g %g %g) got %llx (%g) want %llx (%g)\n",c.name.c_str(),in[0],in[1],in[2],in[3],F(in[0]),F(in[1]),F(in[2]),(unsigned long long)got,c.words==2?std::bit_cast<double>(got):F(u32(got)),(unsigned long long)e,c.words==2?std::bit_cast<double>(e):F(u32(e))); } }
  if(bad) printf("%-28s FAIL %d/%d\n",c.name.c_str(),bad,n); 
  return bad?1:0; }
int main(int argc,char**argv){ setvbuf(stdout,0,_IONBF,0); build(); int f=0,t=0,cr=0; for(auto&c:cases){ if(argc>1&&c.name.find(argv[1])==std::string::npos)continue; t++; pid_t p=fork(); if(!p){ int r=run(c); _exit(r);} int st; waitpid(p,&st,0); if(WIFSIGNALED(st)){printf("%-28s CRASH sig %d\n",c.name.c_str(),WTERMSIG(st)); cr++;} else if(WEXITSTATUS(st)) f++; } printf("cases %d, failing %d, crashing %d\n",t,f,cr); return f+cr; }
