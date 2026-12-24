// usage: pipe <list>   lines: name w0 w1 ...   -> /tmp/pipe/<name>.spv ; optional "=hex" expected result, "u=a,b,c,d" inputs in s4..s7
#include "gcn_test_runner.hpp"
#include "shader_recompiler/runtime_info.h"
#include "shader_recompiler/backend/spirv/emit_spirv.h"
#include "shader_recompiler/info.h"
#include "shader_recompiler/ir/program.h"
#include "shader_recompiler/ir/basic_block.h"
#include "shader_recompiler/profile.h"
#include "shader_recompiler/recompiler.h"
#include <fstream>
#include <sstream>
#include <iostream>
#include <sys/wait.h>
#include <unistd.h>
using namespace Shader;
static std::vector<u32> mem(4096);
static std::vector<u32> Tr(const std::vector<u32>&code,std::array<u32,16>&ud,bool image){
  Info info{}; info.hw_stage=HwStage::Compute; info.sw_stage=SwStage::Compute; info.pgm_base=(VAddr)code.data(); info.user_data=ud;
  bool fs=getenv("FS"); if(fs){info.hw_stage=HwStage::Fragment; info.sw_stage=SwStage::Fragment;} RuntimeInfo ri{}; ri.Initialize(info.hw_stage,info.sw_stage); if(fs) ri.hw.fs.color_buffers[0].num_class=u16(AmdGpu::NumberClass::Float); ri.props.num_user_data=16; if(!fs){u16 w=getenv("WG")?atoi(getenv("WG")):1; ri.hw.cs.workgroup_size={w,1,1};} if(!fs)ri.hw.cs.shared_memory_size=4096; ri.props.num_allocated_vgprs=64;
  Profile p{}; p.supported_spirv=0x00010600; p.subgroup_size=8; p.max_shared_memory_size=32768; p.support_int8=p.support_int16=p.support_int64=true; p.support_float16=p.support_float64=true; p.supports_buffer_int64_atomics=true; p.supports_shared_int64_atomics=true; p.supports_workgroup_explicit_memory_layout=true; p.supports_image_load_store_lod=false; p.supports_buffer_fp32_atomic_min_max=true;p.supports_image_fp32_atomic_min_max=true;p.supports_shared_fp32_atomic_min_max=true;
  if(getenv("NOF")){p.supports_buffer_fp32_atomic_min_max=p.supports_image_fp32_atomic_min_max=p.supports_shared_fp32_atomic_min_max=false; p.supports_shared_int64_atomics=false; p.supports_workgroup_explicit_memory_layout=false;}
  if(getenv("STO")){p.max_shared_memory_size=1024;}
  if(auto s=getenv("SG")) p.subgroup_size=atoi(s);
  Pools pools; auto prog=TranslateProgram(code,pools,info,ri,p); if(getenv("DUMP")) IR::DumpProgram(prog,info,"pipe");
  Backend::Bindings b{}; auto r=Backend::SPIRV::EmitSPIRV(p,ri,prog,b);
  if(getenv("DUMP")){int i=0;for(auto&d:info.buffers) std::cerr<<"buf "<<i++<<" type "<<int(d.buffer_type)<<" written "<<d.is_written<<"\n";}
  return r;}
int main(int c,char**v){ std::ifstream f(v[1]); std::string l; int bad=0,n=0,ran=0; bool exec=getenv("RUN");
 while(std::getline(f,l)){ std::istringstream ss(l); std::string name,t; ss>>name; if(c>2&&name.find(v[2])==std::string::npos)continue; std::vector<u32> code; std::vector<u32> u; std::vector<u32> want;
  while(ss>>t){ if(t[0]=='=') want.push_back(strtoul(t.c_str()+1,0,16)); else if(t.substr(0,2)=="u=") {std::istringstream q(t.substr(2)); std::string x; while(std::getline(q,x,',')) u.push_back(strtoul(x.c_str(),0,0));} else code.push_back(strtoul(t.c_str(),0,16)); }
  n++; fflush(stdout); pid_t p=fork(); if(!p){ std::array<u32,16> ud{}; u64 base=(u64)mem.data(); 
    // V#: base, stride 0, 256 bytes, dst_sel xyzw, nfmt uint(4) dfmt 32(4)
    ud[0]=u32(base); ud[1]=u32(base>>32)&0xffff; ud[2]=256; ud[3]=(4)|(5<<3)|(6<<6)|(7<<9)|(4<<12)|(4<<15);
    for(size_t i=0;i<u.size()&&i<4;i++) ud[4+i]=u[i];
    // T# 2D 32_float/uint 64x64 at s8..s15
    u64 ib=((u64)mem.data()+255)&~255ull; ud[8]=u32(ib>>8); ud[9]=u32(ib>>40)&0xff; ud[9]|=(4<<20)|((getenv("FLT")?7:4)<<26); ud[10]=63|(63<<14); ud[11]=4|(5<<3)|(6<<6)|(7<<9)|(8u<<20)|(u32(getenv("DIM")?atoi(getenv("DIM")):9)<<28); ud[12]=(getenv("LAYERS")?3:0)|(63u<<13); ud[13]=0;
    std::vector<u32> sp=Tr(code,ud,false); std::ofstream o("/tmp/pipe/"+name+".spv",std::ios::binary); o.write((char*)sp.data(),sp.size()*4); o.close();
    std::string cmd="spirv-val --target-env vulkan1.3 /tmp/pipe/"+name+".spv 2>&1 | head -3 >&2; exit ${PIPESTATUS[0]}"; cmd="bash -c '"+cmd+"'"; if(system(cmd.c_str())){printf("%-34s INVALID\n",name.c_str()); fflush(stdout); _exit(2);} 
    if(!want.empty()&&exec){ auto r=gcn_test::Runner::instance(); if(!r){printf("norunner\n");_exit(3);} auto g=(*r)->run<std::array<u32,4>>(sp,ud); if(!g){printf("%-34s RUNFAIL\n",name.c_str());_exit(3);} bool ok=true; for(size_t i=0;i<want.size();i++) ok&=(*g)[i]==want[i]; if(!ok){printf("%-34s got",name.c_str()); for(size_t i=0;i<want.size();i++)printf(" %x",(*g)[i]); printf(" want"); for(auto w:want)printf(" %x",w); printf("\n"); fflush(stdout); _exit(4);} }
    _exit(0);} int st; waitpid(p,&st,0); if(!want.empty())ran++; if(WIFSIGNALED(st)){printf("%-34s CRASH %d\n",name.c_str(),WTERMSIG(st));bad++;} else if(WEXITSTATUS(st)) {bad++; if(WEXITSTATUS(st)==1)printf("%-34s EXIT1\n",name.c_str());} }
 printf("programs %d, with result %d, bad %d\n",n,ran,bad); }
