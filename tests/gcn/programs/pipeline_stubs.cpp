#include <string>
#include "common/decoder.h"
namespace Common{ DecoderImpl::DecoderImpl(){} DecoderImpl::~DecoderImpl(){} std::string DecoderImpl::disassembleInst(ZydisDecodedInstruction&,ZydisDecodedOperand*,u64){return "";} ZyanStatus DecoderImpl::decodeInstruction(ZydisDecodedInstruction&,ZydisDecodedOperand*,void*,u64){return 0;} void* GetRip(void*){return nullptr;} }
