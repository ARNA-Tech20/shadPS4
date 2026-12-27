// SPDX-FileCopyrightText: Copyright 2024-2026 shadPS4 Emulator Project
// SPDX-License-Identifier: GPL-2.0-or-later

#include "shader_recompiler/frontend/translate/translate.h"
#include "shader_recompiler/ir/reg.h"
#include "shader_recompiler/runtime_info.h"

namespace Shader::Gcn {

void Translator::EmitDataShare(const GcnInst& inst) {
    switch (inst.opcode) {
        // DS
    case Opcode::DS_ADD_U32:
        return DS_OP(inst, AtomicOp::Add, false);
    case Opcode::DS_ADD_U64:
        return DS_OP<IR::U64>(inst, AtomicOp::Add, false);
    case Opcode::DS_SUB_U32:
        return DS_OP(inst, AtomicOp::Sub, false);
    case Opcode::DS_INC_U32:
        return DS_OP(inst, AtomicOp::Inc, false);
    case Opcode::DS_DEC_U32:
        return DS_OP(inst, AtomicOp::Dec, false);
    case Opcode::DS_MIN_I32:
        return DS_OP(inst, AtomicOp::Smin, false);
    case Opcode::DS_MAX_I32:
        return DS_OP(inst, AtomicOp::Smax, false);
    case Opcode::DS_MIN_U32:
        return DS_OP(inst, AtomicOp::Umin, false);
    case Opcode::DS_MAX_U32:
        return DS_OP(inst, AtomicOp::Umax, false);
    case Opcode::DS_MAX_F32:
        return DS_OP_F32(inst, AtomicOp::Fmax, false);
    case Opcode::DS_MIN_F32:
        return DS_OP_F32(inst, AtomicOp::Fmin, false);
    case Opcode::DS_MAX_RTN_F32:
        return DS_OP_F32(inst, AtomicOp::Fmax, true);
    case Opcode::DS_MIN_RTN_F32:
        return DS_OP_F32(inst, AtomicOp::Fmin, true);
    case Opcode::DS_AND_B32:
        return DS_OP(inst, AtomicOp::And, false);
    case Opcode::DS_OR_B32:
        return DS_OP(inst, AtomicOp::Or, false);
    case Opcode::DS_XOR_B32:
        return DS_OP(inst, AtomicOp::Xor, false);
    case Opcode::DS_WRITE_B32:
        return DS_WRITE(32, false, false, false, inst);
    case Opcode::DS_WRITE2_B32:
        return DS_WRITE(32, false, true, false, inst);
    case Opcode::DS_WRITE2ST64_B32:
        return DS_WRITE(32, false, true, true, inst);
    case Opcode::DS_ADD_RTN_U32:
        return DS_OP(inst, AtomicOp::Add, true);
    case Opcode::DS_SUB_RTN_U32:
        return DS_OP(inst, AtomicOp::Sub, true);
    case Opcode::DS_INC_RTN_U32:
        return DS_OP(inst, AtomicOp::Inc, true);
    case Opcode::DS_DEC_RTN_U32:
        return DS_OP(inst, AtomicOp::Dec, true);
    case Opcode::DS_MIN_RTN_I32:
        return DS_OP(inst, AtomicOp::Smin, true);
    case Opcode::DS_MAX_RTN_I32:
        return DS_OP(inst, AtomicOp::Smax, true);
    case Opcode::DS_WRXCHG_RTN_B32:
        return DS_OP(inst, AtomicOp::Swap, true);
    case Opcode::DS_WRXCHG_RTN_B64:
        return DS_OP<IR::U64>(inst, AtomicOp::Swap, true);
    case Opcode::DS_WRXCHG2_RTN_B32:
        return DS_WRXCHG2_RTN_B32(inst, false);
    case Opcode::DS_WRXCHG2ST64_RTN_B32:
        return DS_WRXCHG2_RTN_B32(inst, true);
    case Opcode::DS_RSUB_U32:
        return DS_OP(inst, AtomicOp::RSub, false);
    case Opcode::DS_RSUB_RTN_U32:
        return DS_OP(inst, AtomicOp::RSub, true);
    case Opcode::DS_RSUB_U64:
        return DS_OP<IR::U64>(inst, AtomicOp::RSub, false);
    case Opcode::DS_RSUB_RTN_U64:
        return DS_OP<IR::U64>(inst, AtomicOp::RSub, true);
    case Opcode::DS_MSKOR_B32:
        return DS_MSKOR(32, inst, false);
    case Opcode::DS_MSKOR_RTN_B32:
        return DS_MSKOR(32, inst, true);
    case Opcode::DS_MSKOR_B64:
        return DS_MSKOR(64, inst, false);
    case Opcode::DS_MSKOR_RTN_B64:
        return DS_MSKOR(64, inst, true);
    case Opcode::DS_MIN_RTN_U32:
        return DS_OP(inst, AtomicOp::Umin, true);
    case Opcode::DS_MAX_RTN_U32:
        return DS_OP(inst, AtomicOp::Umax, true);
    case Opcode::DS_AND_RTN_B32:
        return DS_OP(inst, AtomicOp::And, true);
    case Opcode::DS_OR_RTN_B32:
        return DS_OP(inst, AtomicOp::Or, true);
    case Opcode::DS_XOR_RTN_B32:
        return DS_OP(inst, AtomicOp::Xor, true);
    case Opcode::DS_ADD_RTN_U64:
        return DS_OP<IR::U64>(inst, AtomicOp::Add, true);
    case Opcode::DS_SUB_U64:
        return DS_OP<IR::U64>(inst, AtomicOp::Sub, false);
    case Opcode::DS_SUB_RTN_U64:
        return DS_OP<IR::U64>(inst, AtomicOp::Sub, true);
    case Opcode::DS_INC_U64:
        return DS_OP<IR::U64>(inst, AtomicOp::Inc, false);
    case Opcode::DS_INC_RTN_U64:
        return DS_OP<IR::U64>(inst, AtomicOp::Inc, true);
    case Opcode::DS_DEC_U64:
        return DS_OP<IR::U64>(inst, AtomicOp::Dec, false);
    case Opcode::DS_DEC_RTN_U64:
        return DS_OP<IR::U64>(inst, AtomicOp::Dec, true);
    case Opcode::DS_MIN_I64:
        return DS_OP<IR::U64>(inst, AtomicOp::Smin, false);
    case Opcode::DS_MIN_RTN_I64:
        return DS_OP<IR::U64>(inst, AtomicOp::Smin, true);
    case Opcode::DS_MAX_I64:
        return DS_OP<IR::U64>(inst, AtomicOp::Smax, false);
    case Opcode::DS_MAX_RTN_I64:
        return DS_OP<IR::U64>(inst, AtomicOp::Smax, true);
    case Opcode::DS_MIN_U64:
        return DS_OP<IR::U64>(inst, AtomicOp::Umin, false);
    case Opcode::DS_MIN_RTN_U64:
        return DS_OP<IR::U64>(inst, AtomicOp::Umin, true);
    case Opcode::DS_MAX_U64:
        return DS_OP<IR::U64>(inst, AtomicOp::Umax, false);
    case Opcode::DS_MAX_RTN_U64:
        return DS_OP<IR::U64>(inst, AtomicOp::Umax, true);
    case Opcode::DS_AND_B64:
        return DS_OP<IR::U64>(inst, AtomicOp::And, false);
    case Opcode::DS_AND_RTN_B64:
        return DS_OP<IR::U64>(inst, AtomicOp::And, true);
    case Opcode::DS_OR_B64:
        return DS_OP<IR::U64>(inst, AtomicOp::Or, false);
    case Opcode::DS_OR_RTN_B64:
        return DS_OP<IR::U64>(inst, AtomicOp::Or, true);
    case Opcode::DS_XOR_B64:
        return DS_OP<IR::U64>(inst, AtomicOp::Xor, false);
    case Opcode::DS_XOR_RTN_B64:
        return DS_OP<IR::U64>(inst, AtomicOp::Xor, true);
    // Only differs from the integer version in how it compares NaN and zeros.
    case Opcode::DS_CMPST_F32:
        return DS_CMPST(32, false, inst);
    case Opcode::DS_CMPST_RTN_F32:
        return DS_CMPST(32, true, inst);
    case Opcode::DS_CMPST_B32:
        return DS_CMPST(32, false, inst);
    case Opcode::DS_CMPST_RTN_B32:
        return DS_CMPST(32, true, inst);
    case Opcode::DS_CMPST_B64:
        return DS_CMPST(64, false, inst);
    case Opcode::DS_CMPST_RTN_B64:
        return DS_CMPST(64, true, inst);
    case Opcode::DS_CMPST_F64:
        return DS_CMPST(64, false, inst);
    case Opcode::DS_CMPST_RTN_F64:
        return DS_CMPST(64, true, inst);
    case Opcode::DS_MIN_F64:
        return DS_OP<IR::U64>(inst, AtomicOp::Fmin, false);
    case Opcode::DS_MIN_RTN_F64:
        return DS_OP<IR::U64>(inst, AtomicOp::Fmin, true);
    case Opcode::DS_MAX_F64:
        return DS_OP<IR::U64>(inst, AtomicOp::Fmax, false);
    case Opcode::DS_MAX_RTN_F64:
        return DS_OP<IR::U64>(inst, AtomicOp::Fmax, true);
    case Opcode::DS_WRXCHG2_RTN_B64:
        return DS_WRXCHG2_RTN_B64(inst, false);
    case Opcode::DS_WRXCHG2ST64_RTN_B64:
        return DS_WRXCHG2_RTN_B64(inst, true);
    case Opcode::DS_WRAP_RTN_B32:
        return DS_WRAP_RTN_B32(inst);
    case Opcode::DS_CONDXCHG32_RTN_B64:
        return DS_CONDXCHG32_RTN(inst, 2);
    case Opcode::DS_CONDXCHG32_RTN_B128:
        return DS_CONDXCHG32_RTN(inst, 4);
    case Opcode::DS_ADD_SRC2_U32:
        return DS_SRC2<IR::U32>(inst, AtomicOp::Add);
    case Opcode::DS_ADD_SRC2_U64:
        return DS_SRC2<IR::U64>(inst, AtomicOp::Add);
    case Opcode::DS_SUB_SRC2_U32:
        return DS_SRC2<IR::U32>(inst, AtomicOp::Sub);
    case Opcode::DS_SUB_SRC2_U64:
        return DS_SRC2<IR::U64>(inst, AtomicOp::Sub);
    case Opcode::DS_RSUB_SRC2_U32:
        return DS_SRC2<IR::U32>(inst, AtomicOp::RSub);
    case Opcode::DS_RSUB_SRC2_U64:
        return DS_SRC2<IR::U64>(inst, AtomicOp::RSub);
    case Opcode::DS_INC_SRC2_U32:
        return DS_SRC2<IR::U32>(inst, AtomicOp::Inc);
    case Opcode::DS_INC_SRC2_U64:
        return DS_SRC2<IR::U64>(inst, AtomicOp::Inc);
    case Opcode::DS_DEC_SRC2_U32:
        return DS_SRC2<IR::U32>(inst, AtomicOp::Dec);
    case Opcode::DS_DEC_SRC2_U64:
        return DS_SRC2<IR::U64>(inst, AtomicOp::Dec);
    case Opcode::DS_MIN_SRC2_I32:
        return DS_SRC2<IR::U32>(inst, AtomicOp::Smin);
    case Opcode::DS_MIN_SRC2_I64:
        return DS_SRC2<IR::U64>(inst, AtomicOp::Smin);
    case Opcode::DS_MAX_SRC2_I32:
        return DS_SRC2<IR::U32>(inst, AtomicOp::Smax);
    case Opcode::DS_MAX_SRC2_I64:
        return DS_SRC2<IR::U64>(inst, AtomicOp::Smax);
    case Opcode::DS_MIN_SRC2_U32:
        return DS_SRC2<IR::U32>(inst, AtomicOp::Umin);
    case Opcode::DS_MIN_SRC2_U64:
        return DS_SRC2<IR::U64>(inst, AtomicOp::Umin);
    case Opcode::DS_MAX_SRC2_U32:
        return DS_SRC2<IR::U32>(inst, AtomicOp::Umax);
    case Opcode::DS_MAX_SRC2_U64:
        return DS_SRC2<IR::U64>(inst, AtomicOp::Umax);
    case Opcode::DS_AND_SRC2_B32:
        return DS_SRC2<IR::U32>(inst, AtomicOp::And);
    case Opcode::DS_AND_SRC2_B64:
        return DS_SRC2<IR::U64>(inst, AtomicOp::And);
    case Opcode::DS_OR_SRC2_B32:
        return DS_SRC2<IR::U32>(inst, AtomicOp::Or);
    case Opcode::DS_OR_SRC2_B64:
        return DS_SRC2<IR::U64>(inst, AtomicOp::Or);
    case Opcode::DS_XOR_SRC2_B32:
        return DS_SRC2<IR::U32>(inst, AtomicOp::Xor);
    case Opcode::DS_XOR_SRC2_B64:
        return DS_SRC2<IR::U64>(inst, AtomicOp::Xor);
    case Opcode::DS_WRITE_SRC2_B32:
        return DS_SRC2<IR::U32>(inst, AtomicOp::Swap);
    case Opcode::DS_WRITE_SRC2_B64:
        return DS_SRC2<IR::U64>(inst, AtomicOp::Swap);
    case Opcode::DS_MIN_SRC2_F32:
        return DS_SRC2<IR::U32>(inst, AtomicOp::Fmin);
    case Opcode::DS_MIN_SRC2_F64:
        return DS_SRC2<IR::U64>(inst, AtomicOp::Fmin);
    case Opcode::DS_MAX_SRC2_F32:
        return DS_SRC2<IR::U32>(inst, AtomicOp::Fmax);
    case Opcode::DS_MAX_SRC2_F64:
        return DS_SRC2<IR::U64>(inst, AtomicOp::Fmax);
    case Opcode::DS_SWIZZLE_B32:
        return DS_SWIZZLE_B32(inst);
    case Opcode::DS_READ_B32:
        return DS_READ(32, false, false, false, inst);
    case Opcode::DS_READ2_B32:
        return DS_READ(32, false, true, false, inst);
    case Opcode::DS_READ2ST64_B32:
        return DS_READ(32, false, true, true, inst);
    case Opcode::DS_READ_U16:
        return DS_READ(16, false, false, false, inst);
    case Opcode::DS_READ_I16:
        return DS_READ(16, true, false, false, inst);
    case Opcode::DS_READ_U8:
        return DS_READ_B8(inst, false);
    case Opcode::DS_READ_I8:
        return DS_READ_B8(inst, true);
    case Opcode::DS_WRITE_B8:
        return DS_WRITE_B8(inst);
    case Opcode::DS_READ_B96:
        return DS_READ_DWORDS(3, inst);
    case Opcode::DS_READ_B128:
        return DS_READ_DWORDS(4, inst);
    case Opcode::DS_WRITE_B96:
        return DS_WRITE_DWORDS(3, inst);
    case Opcode::DS_WRITE_B128:
        return DS_WRITE_DWORDS(4, inst);
    case Opcode::DS_NOP:
        return;
    case Opcode::DS_CONSUME:
        return DS_CONSUME(inst);
    case Opcode::DS_APPEND:
        return DS_APPEND(inst);
    case Opcode::DS_WRITE_B16:
        return DS_WRITE(16, false, false, false, inst);
    case Opcode::DS_WRITE_B64:
        return DS_WRITE(64, false, false, false, inst);
    case Opcode::DS_WRITE2_B64:
        return DS_WRITE(64, false, true, false, inst);
    case Opcode::DS_WRITE2ST64_B64:
        return DS_WRITE(64, false, true, true, inst);
    case Opcode::DS_READ_B64:
        return DS_READ(64, false, false, false, inst);
    case Opcode::DS_READ2_B64:
        return DS_READ(64, false, true, false, inst);
    case Opcode::DS_READ2ST64_B64:
        return DS_READ(64, false, true, true, inst);
    case Opcode::DS_ORDERED_COUNT:
        return DS_ORDERED_COUNT(inst);
    default:
        LogMissingOpcode(inst);
    }
}

// VOP2

void Translator::V_READFIRSTLANE_B32(const GcnInst& inst) {
    const IR::U32 value{GetSrc(inst.src[0])};
    SetDst(inst.dst[0], ir.ReadFirstLane(value));
}

void Translator::V_READLANE_B32(const GcnInst& inst) {
    ASSERT(inst.src[0].field == OperandField::VectorGPR);
    const IR::U32 value{GetSrc(inst.src[0])};
    const IR::U32 lane{GetSrc(inst.src[1])};
    SetDst(inst.dst[0], ir.ReadLane(value, lane));
}

void Translator::V_WRITELANE_B32(const GcnInst& inst) {
    const IR::VectorReg dst{inst.dst[0].code};
    const IR::U32 value{GetSrc(inst.src[0])};
    const IR::U32 lane{GetSrc(inst.src[1])};
    const IR::U32 old_value{GetSrc(inst.dst[0])};
    ir.SetVectorReg(dst, ir.WriteLane(old_value, value, lane));
}

// DS

template <typename T>
T Translator::SharedAtomic(AtomicOp op, const IR::U32& addr_offset, const T& data, bool is_gds) {
    switch (op) {
    case AtomicOp::Add:
        return ir.SharedAtomicIAdd(addr_offset, data, is_gds);
    case AtomicOp::Umin:
        return ir.SharedAtomicIMin(addr_offset, data, false, is_gds);
    case AtomicOp::Smin:
        return ir.SharedAtomicIMin(addr_offset, data, true, is_gds);
    case AtomicOp::Umax:
        return ir.SharedAtomicIMax(addr_offset, data, false, is_gds);
    case AtomicOp::Smax:
        return ir.SharedAtomicIMax(addr_offset, data, true, is_gds);
    case AtomicOp::And:
        return ir.SharedAtomicAnd(addr_offset, data, is_gds);
    case AtomicOp::Or:
        return ir.SharedAtomicOr(addr_offset, data, is_gds);
    case AtomicOp::Xor:
        return ir.SharedAtomicXor(addr_offset, data, is_gds);
    case AtomicOp::Sub:
        return ir.SharedAtomicISub(addr_offset, data, is_gds);
    case AtomicOp::Swap:
        if constexpr (std::is_same_v<T, IR::U32>) {
            return ir.SharedAtomicSwap(addr_offset, data, is_gds);
        } else {
            const IR::Value halves = ir.UnpackUint2x32(data);
            const IR::U32 high_address = ir.IAdd(addr_offset, ir.Imm32(4u));
            const IR::U32 low =
                ir.SharedAtomicSwap(addr_offset, IR::U32{ir.CompositeExtract(halves, 0)}, is_gds);
            const IR::U32 high =
                ir.SharedAtomicSwap(high_address, IR::U32{ir.CompositeExtract(halves, 1)}, is_gds);
            return ir.PackUint2x32(ir.CompositeConstruct(low, high));
        }
    case AtomicOp::RSub: {
        // MEM = DATA - MEM = ~MEM + DATA + 1. Split in two like DS_MSKOR.
        const auto imm = [this](u64 value) -> T {
            if constexpr (std::is_same_v<T, IR::U32>) {
                return ir.Imm32(static_cast<u32>(value));
            } else {
                return ir.Imm64(value);
            }
        };
        const T original{ir.SharedAtomicXor(addr_offset, imm(~0ULL), is_gds)};
        static_cast<void>(ir.SharedAtomicIAdd(addr_offset, T{ir.IAdd(data, imm(1ULL))}, is_gds));
        return original;
    }
    case AtomicOp::Inc:
        return ir.SharedAtomicInc(addr_offset, data, is_gds);
    case AtomicOp::Dec:
        return ir.SharedAtomicDec(addr_offset, data, is_gds);
    case AtomicOp::Fmin:
    case AtomicOp::Fmax: {
        const bool is_min = op == AtomicOp::Fmin;
        if constexpr (std::is_same_v<T, IR::U32>) {
            const IR::F32 value = ir.BitCast<IR::F32>(data);
            return ir.BitCast<IR::U32>(
                IR::F32{is_min ? ir.SharedAtomicFMin(addr_offset, value, is_gds)
                               : ir.SharedAtomicFMax(addr_offset, value, is_gds)});
        } else {
            return AtomicFMinMax64(
                data, is_min,
                [&](const IR::U64& value) {
                    return is_min ? ir.SharedAtomicIMax(addr_offset, value, false, is_gds)
                                  : ir.SharedAtomicIMin(addr_offset, value, false, is_gds);
                },
                [&](const IR::U64& value) {
                    return is_min ? ir.SharedAtomicIMin(addr_offset, value, true, is_gds)
                                  : ir.SharedAtomicIMax(addr_offset, value, true, is_gds);
                });
        }
    }
    default:
        UNREACHABLE();
    }
}

template <typename T>
void Translator::DS_OP(const GcnInst& inst, AtomicOp op, bool rtn) {
    const bool is_gds = inst.control.ds.gds;
    const IR::U32 addr{GetSrc(inst.src[0])};
    const T data = [&] {
        if constexpr (std::is_same_v<T, IR::U32>) {
            return GetSrc(inst.src[1]);
        } else {
            return GetSrc64(inst.src[1]);
        }
    }();
    const IR::U32 offset =
        ir.Imm32((u32(inst.control.ds.offset1) << 8u) + u32(inst.control.ds.offset0));
    const IR::U32 addr_offset = ir.IAdd(addr, offset);
    const T original_val = SharedAtomic<T>(op, addr_offset, data, is_gds);
    if (rtn) {
        if constexpr (std::is_same_v<T, IR::U32>) {
            SetDst(inst.dst[0], original_val);
        } else {
            SetDst64(inst.dst[0], original_val);
        }
    }
}

template <typename T>
void Translator::DS_SRC2(const GcnInst& inst, AtomicOp op) {
    // Like DS_OP with the data in shared memory too, at a distance from the address.
    const bool is_gds = inst.control.ds.gds;
    const u32 offset1 = inst.control.ds.offset1;
    IR::U32 address{GetSrc(inst.src[0])};
    IR::U32 data_address;
    if ((offset1 & 0x80) != 0) {
        const IR::U32 distance = ir.ShiftRightArithmetic(address, ir.Imm32(17u));
        address = ir.BitwiseAnd(address, ir.Imm32(0x1FFFFu));
        data_address = ir.IAdd(address, ir.ShiftLeftLogical(distance, ir.Imm32(2u)));
    } else {
        // A signed number of dwords in fifteen bits.
        const u32 bits = (offset1 << 8u) | inst.control.ds.offset0;
        const s32 distance = static_cast<s32>(bits << 17u) >> 17;
        data_address = ir.IAdd(address, ir.Imm32(distance * 4));
    }
    constexpr int bit_size = std::is_same_v<T, IR::U32> ? 32 : 64;
    const T data{ir.LoadShared(bit_size, false, data_address, is_gds)};
    if (op == AtomicOp::Swap) {
        return ir.WriteShared(bit_size, data, address, is_gds);
    }
    static_cast<void>(SharedAtomic<T>(op, address, data, is_gds));
}

void Translator::DS_OP_F32(const GcnInst& inst, AtomicOp op, bool rtn) {
    const bool is_gds = inst.control.ds.gds;
    const IR::U32 addr{GetSrc(inst.src[0])};
    const IR::F32 data{GetSrc<IR::F32>(inst.src[1])};

    const IR::U32 offset =
        ir.Imm32((u32(inst.control.ds.offset1) << 8u) + u32(inst.control.ds.offset0));
    const IR::U32 addr_offset = ir.IAdd(addr, offset);
    const IR::F32 original_val = [&] {
        switch (op) {
        case AtomicOp::Fmax:
            return ir.SharedAtomicFMax(addr_offset, data, is_gds);
        case AtomicOp::Fmin:
            return ir.SharedAtomicFMin(addr_offset, data, is_gds);
        default:
            UNREACHABLE();
        }
    }();
    if (rtn) {
        SetDst(inst.dst[0], original_val);
    }
}

void Translator::DS_MSKOR(int bit_size, const GcnInst& inst, bool rtn) {
    // MEM = (MEM & ~DATA0) | DATA1. Split in two, nothing else may touch the masked bits meanwhile.
    const bool is_gds = inst.control.ds.gds;
    const IR::U32 offset =
        ir.Imm32((u32(inst.control.ds.offset1) << 8u) + u32(inst.control.ds.offset0));
    const IR::U32 address = ir.IAdd(GetSrc(inst.src[0]), offset);
    if (bit_size == 64) {
        const IR::U64 mask{GetSrc64(inst.src[1])};
        const IR::U64 bits{GetSrc64(inst.src[2])};
        const IR::U64 original{ir.SharedAtomicAnd(address, IR::U64{ir.BitwiseNot(mask)}, is_gds)};
        static_cast<void>(ir.SharedAtomicOr(address, bits, is_gds));
        if (rtn) {
            SetDst64(inst.dst[0], original);
        }
        return;
    }
    const IR::U32 mask{GetSrc(inst.src[1])};
    const IR::U32 bits{GetSrc(inst.src[2])};
    const IR::U32 original{ir.SharedAtomicAnd(address, IR::U32{ir.BitwiseNot(mask)}, is_gds)};
    static_cast<void>(ir.SharedAtomicOr(address, bits, is_gds));
    if (rtn) {
        SetDst(inst.dst[0], original);
    }
}

void Translator::DS_WRXCHG2_RTN_B32(const GcnInst& inst, bool stride64) {
    const bool is_gds = inst.control.ds.gds;
    const u32 stride = stride64 ? 256u : 4u;
    const IR::U32 address{GetSrc(inst.src[0])};
    const IR::U32 address0 = ir.IAdd(address, ir.Imm32(inst.control.ds.offset0 * stride));
    const IR::U32 address1 = ir.IAdd(address, ir.Imm32(inst.control.ds.offset1 * stride));
    const IR::U32 data0{GetSrc(inst.src[1])};
    const IR::U32 data1{GetSrc(inst.src[2])};
    const IR::VectorReg dst{inst.dst[0].code};
    const IR::U32 old0 = ir.SharedAtomicSwap(address0, data0, is_gds);
    const IR::U32 old1 = ir.SharedAtomicSwap(address1, data1, is_gds);
    ir.SetVectorReg(dst, old0);
    ir.SetVectorReg(dst + 1, old1);
}

void Translator::DS_WRXCHG2_RTN_B64(const GcnInst& inst, bool stride64) {
    const bool is_gds = inst.control.ds.gds;
    const u32 stride = stride64 ? 512u : 8u;
    const IR::U32 address{GetSrc(inst.src[0])};
    const std::array offsets{u32(inst.control.ds.offset0), u32(inst.control.ds.offset1)};
    const std::array data{GetSrc64(inst.src[1]), GetSrc64(inst.src[2])};
    const IR::VectorReg dst{inst.dst[0].code};
    std::array<IR::U64, 2> old;
    for (u32 i = 0; i < 2; ++i) {
        old[i] = SharedAtomic<IR::U64>(
            AtomicOp::Swap, ir.IAdd(address, ir.Imm32(offsets[i] * stride)), data[i], is_gds);
    }
    for (u32 i = 0; i < 4; ++i) {
        ir.SetVectorReg(dst + i,
                        IR::U32{ir.CompositeExtract(ir.UnpackUint2x32(old[i / 2]), i % 2)});
    }
}

void Translator::DS_WRAP_RTN_B32(const GcnInst& inst) {
    const IR::U32 offset =
        ir.Imm32((u32(inst.control.ds.offset1) << 8u) + u32(inst.control.ds.offset0));
    const IR::U32 address = ir.IAdd(GetSrc(inst.src[0]), offset);
    SetDst(inst.dst[0], ir.SharedAtomicWrap(address, GetSrc(inst.src[1]), GetSrc(inst.src[2]),
                                            inst.control.ds.gds));
}

void Translator::DS_CONDXCHG32_RTN(const GcnInst& inst, u32 num_dwords) {
    // Writes the dwords with their highest bit set, without that bit. Split in two like DS_MSKOR.
    const bool is_gds = inst.control.ds.gds;
    const u32 offset = (inst.control.ds.offset1 << 8u) + inst.control.ds.offset0;
    const IR::U32 address{GetSrc(inst.src[0])};
    const IR::VectorReg data{inst.src[1].code};
    const IR::VectorReg dst{inst.dst[0].code};
    boost::container::static_vector<IR::U32, 4> old;
    for (u32 i = 0; i < num_dwords; ++i) {
        const IR::U32 dword_address = ir.IAdd(address, ir.Imm32(offset + i * 4));
        const IR::U32 value = ir.GetVectorReg(data + i);
        const IR::U32 written = ir.ShiftRightArithmetic(value, ir.Imm32(31u));
        old.push_back(
            IR::U32{ir.SharedAtomicAnd(dword_address, IR::U32{ir.BitwiseNot(written)}, is_gds)});
        const IR::U32 bits = ir.BitwiseAnd(ir.BitwiseAnd(value, ir.Imm32(0x7FFFFFFFu)), written);
        static_cast<void>(ir.SharedAtomicOr(dword_address, bits, is_gds));
    }
    for (u32 i = 0; i < num_dwords; ++i) {
        ir.SetVectorReg(dst + i, old[i]);
    }
}

void Translator::DS_READ_B8(const GcnInst& inst, bool is_signed) {
    const bool is_gds = inst.control.ds.gds;
    const u32 offset = (inst.control.ds.offset1 << 8u) + inst.control.ds.offset0;
    const IR::U32 address = ir.IAdd(GetSrc(inst.src[0]), ir.Imm32(offset));
    const IR::U32 word{ir.UConvert(
        32, IR::U16{ir.LoadShared(16, false, ir.BitwiseAnd(address, ir.Imm32(~1u)), is_gds)})};
    const IR::U32 shift = ir.ShiftLeftLogical(ir.BitwiseAnd(address, ir.Imm32(1u)), ir.Imm32(3u));
    SetDst(inst.dst[0], ir.BitFieldExtract(word, shift, ir.Imm32(8u), is_signed));
}

void Translator::DS_WRITE_B8(const GcnInst& inst) {
    // There is no byte sized shared memory. Use atomics to leave the neighbouring bytes, which
    // another thread may be writing, alone.
    const bool is_gds = inst.control.ds.gds;
    const u32 offset = (inst.control.ds.offset1 << 8u) + inst.control.ds.offset0;
    const IR::U32 address = ir.IAdd(GetSrc(inst.src[0]), ir.Imm32(offset));
    const IR::U32 dword = ir.BitwiseAnd(address, ir.Imm32(~3u));
    const IR::U32 shift = ir.ShiftLeftLogical(ir.BitwiseAnd(address, ir.Imm32(3u)), ir.Imm32(3u));
    const IR::U32 mask = ir.ShiftLeftLogical(ir.Imm32(0xFFu), shift);
    const IR::U32 data =
        ir.ShiftLeftLogical(ir.BitwiseAnd(GetSrc(inst.src[1]), ir.Imm32(0xFFu)), shift);
    static_cast<void>(ir.SharedAtomicAnd(dword, ir.BitwiseNot(mask), is_gds));
    static_cast<void>(ir.SharedAtomicOr(dword, data, is_gds));
}

void Translator::DS_READ_DWORDS(u32 num_dwords, const GcnInst& inst) {
    const bool is_gds = inst.control.ds.gds;
    const u32 offset = (inst.control.ds.offset1 << 8u) + inst.control.ds.offset0;
    const IR::U32 address = GetSrc(inst.src[0]);
    const IR::VectorReg dst_reg{inst.dst[0].code};
    boost::container::static_vector<IR::U32, 4> values;
    for (u32 i = 0; i < num_dwords; ++i) {
        const IR::U32 dword_address = ir.IAdd(address, ir.Imm32(offset + i * 4));
        values.push_back(IR::U32{ir.LoadShared(32, false, dword_address, is_gds)});
    }
    for (u32 i = 0; i < num_dwords; ++i) {
        ir.SetVectorReg(dst_reg + i, values[i]);
    }
}

void Translator::DS_WRITE_DWORDS(u32 num_dwords, const GcnInst& inst) {
    const bool is_gds = inst.control.ds.gds;
    const u32 offset = (inst.control.ds.offset1 << 8u) + inst.control.ds.offset0;
    const IR::U32 address = GetSrc(inst.src[0]);
    const IR::VectorReg data{inst.src[1].code};
    for (u32 i = 0; i < num_dwords; ++i) {
        ir.WriteShared(32, ir.GetVectorReg(data + i), ir.IAdd(address, ir.Imm32(offset + i * 4)),
                       is_gds);
    }
}

void Translator::DS_CMPST(int bit_size, bool rtn, const GcnInst& inst) {
    const bool is_gds = inst.control.ds.gds;
    const IR::U32 addr{GetSrc(inst.src[0])};
    const IR::U32 offset =
        ir.Imm32((u32(inst.control.ds.offset1) << 8u) + u32(inst.control.ds.offset0));
    const IR::U32 addr_offset = ir.IAdd(addr, offset);
    if (bit_size == 64) {
        const IR::U64 cmp_value{GetSrc64(inst.src[1])};
        const IR::U64 write_value{GetSrc64(inst.src[2])};
        const IR::U64 original_val =
            ir.SharedAtomicCmpSwap(addr_offset, write_value, cmp_value, is_gds);
        if (rtn) {
            SetDst64(inst.dst[0], original_val);
        }
    } else {
        const IR::U32 cmp_value{GetSrc(inst.src[1])};
        const IR::U32 write_value{GetSrc(inst.src[2])};
        const IR::U32 original_val =
            ir.SharedAtomicCmpSwap(addr_offset, write_value, cmp_value, is_gds);
        if (rtn) {
            SetDst(inst.dst[0], original_val);
        }
    }
}

void Translator::DS_WRITE(int bit_size, bool is_signed, bool is_pair, bool stride64,
                          const GcnInst& inst) {
    const bool is_gds = inst.control.ds.gds;
    const IR::U32 addr{ir.GetVectorReg(IR::VectorReg(inst.src[0].code))};
    const IR::VectorReg data0{inst.src[1].code};
    const IR::VectorReg data1{inst.src[2].code};
    const u32 offset = (inst.control.ds.offset1 << 8u) + inst.control.ds.offset0;
    if (info.hw_stage == HwStage::Fragment) {
        ASSERT_MSG(!is_pair && bit_size == 32 && offset % 256 == 0,
                   "Unexpected shared memory offset alignment: {}", offset);
        ir.SetVectorReg(GetScratchVgpr(offset), ir.GetVectorReg(data0));
        return;
    }
    if (is_pair) {
        const u32 adj = (bit_size == 32 ? 4 : 8) * (stride64 ? 64 : 1);
        const IR::U32 addr0 = ir.IAdd(addr, ir.Imm32(u32(inst.control.ds.offset0 * adj)));
        if (bit_size == 64) {
            ir.WriteShared(64,
                           ir.PackUint2x32(ir.CompositeConstruct(ir.GetVectorReg(data0),
                                                                 ir.GetVectorReg(data0 + 1))),
                           addr0, is_gds);
        } else if (bit_size == 32) {
            ir.WriteShared(32, ir.GetVectorReg(data0), addr0, is_gds);
        } else if (bit_size == 16) {
            ir.WriteShared(16, ir.UConvert(16, ir.GetVectorReg(data0)), addr0, is_gds);
        }
        const IR::U32 addr1 = ir.IAdd(addr, ir.Imm32(u32(inst.control.ds.offset1 * adj)));
        if (bit_size == 64) {
            ir.WriteShared(64,
                           ir.PackUint2x32(ir.CompositeConstruct(ir.GetVectorReg(data1),
                                                                 ir.GetVectorReg(data1 + 1))),
                           addr1, is_gds);
        } else if (bit_size == 32) {
            ir.WriteShared(32, ir.GetVectorReg(data1), addr1, is_gds);
        } else if (bit_size == 16) {
            ir.WriteShared(16, ir.UConvert(16, ir.GetVectorReg(data1)), addr1, is_gds);
        }
    } else {
        const IR::U32 addr0 = ir.IAdd(addr, ir.Imm32(offset));
        if (bit_size == 64) {
            const IR::Value data =
                ir.CompositeConstruct(ir.GetVectorReg(data0), ir.GetVectorReg(data0 + 1));
            ir.WriteShared(bit_size, ir.PackUint2x32(data), addr0, is_gds);
        } else if (bit_size == 32) {
            ir.WriteShared(bit_size, ir.GetVectorReg(data0), addr0, is_gds);
        } else if (bit_size == 16) {
            ir.WriteShared(bit_size, ir.UConvert(16, ir.GetVectorReg(data0)), addr0, is_gds);
        }
    }
}

void Translator::DS_READ(int bit_size, bool is_signed, bool is_pair, bool stride64,
                         const GcnInst& inst) {
    const bool is_gds = inst.control.ds.gds;
    const IR::U32 addr{ir.GetVectorReg(IR::VectorReg(inst.src[0].code))};
    IR::VectorReg dst_reg{inst.dst[0].code};
    const u32 offset = (inst.control.ds.offset1 << 8u) + inst.control.ds.offset0;
    if (info.hw_stage == HwStage::Fragment) {
        ASSERT_MSG(!is_pair && bit_size == 32 && offset % 256 == 0,
                   "Unexpected shared memory offset alignment: {}", offset);
        ir.SetVectorReg(dst_reg, ir.GetVectorReg(GetScratchVgpr(offset)));
        return;
    }
    if (is_pair) {
        // Pair loads are either 32 or 64-bit
        const u32 adj = (bit_size == 32 ? 4 : 8) * (stride64 ? 64 : 1);
        const IR::U32 addr0 = ir.IAdd(addr, ir.Imm32(u32(inst.control.ds.offset0 * adj)));
        const IR::Value data0 = ir.LoadShared(bit_size, is_signed, addr0, is_gds);
        if (bit_size == 64) {
            const auto vector = ir.UnpackUint2x32(IR::U64{data0});
            ir.SetVectorReg(dst_reg++, IR::U32{ir.CompositeExtract(vector, 0)});
            ir.SetVectorReg(dst_reg++, IR::U32{ir.CompositeExtract(vector, 1)});
        } else if (bit_size == 32) {
            ir.SetVectorReg(dst_reg++, IR::U32{data0});
        } else if (bit_size == 16) {
            ir.SetVectorReg(dst_reg++, IR::U32{ir.UConvert(32, IR::U16{data0})});
        }
        const IR::U32 addr1 = ir.IAdd(addr, ir.Imm32(u32(inst.control.ds.offset1 * adj)));
        const IR::Value data1 = ir.LoadShared(bit_size, is_signed, addr1, is_gds);
        if (bit_size == 64) {
            const auto vector = ir.UnpackUint2x32(IR::U64{data1});
            ir.SetVectorReg(dst_reg++, IR::U32{ir.CompositeExtract(vector, 0)});
            ir.SetVectorReg(dst_reg++, IR::U32{ir.CompositeExtract(vector, 1)});
        } else if (bit_size == 32) {
            ir.SetVectorReg(dst_reg++, IR::U32{data1});
        } else if (bit_size == 16) {
            ir.SetVectorReg(dst_reg++, IR::U32{ir.UConvert(32, IR::U16{data1})});
        }
    } else {
        const IR::U32 addr0 = ir.IAdd(addr, ir.Imm32(offset));
        const IR::Value data = ir.LoadShared(bit_size, is_signed, addr0, is_gds);
        if (bit_size == 64) {
            const auto vector = ir.UnpackUint2x32(IR::U64{data});
            ir.SetVectorReg(dst_reg, IR::U32{ir.CompositeExtract(vector, 0)});
            ir.SetVectorReg(dst_reg + 1, IR::U32{ir.CompositeExtract(vector, 1)});
        } else if (bit_size == 32) {
            ir.SetVectorReg(dst_reg, IR::U32{data});
        } else if (bit_size == 16) {
            ir.SetVectorReg(dst_reg, IR::U32{is_signed ? ir.SConvert(32, IR::U16{data})
                                                       : ir.UConvert(32, IR::U16{data})});
        }
    }
}

void Translator::DS_SWIZZLE_B32(const GcnInst& inst) {
    const u8 offset0 = inst.control.ds.offset0;
    const u8 offset1 = inst.control.ds.offset1;
    const IR::U32 src{GetSrc(inst.src[0])};
    if (offset1 & 0x80) {
        if (offset0 == 0x0 || offset0 == 0x55 || offset0 == 0xAA || offset0 == 0xFF) {
            SetDst(inst.dst[0], ir.QuadBroadcast(src, ir.Imm32(offset0 & 3)));
        } else {
            const IR::U32 lane_id = ir.LaneId();
            const IR::U32 id_in_quad = ir.BitwiseAnd(lane_id, ir.Imm32(3));
            const IR::U32 base = ir.ShiftLeftLogical(id_in_quad, ir.Imm32(1));
            const IR::U32 sel = ir.BitFieldExtract(ir.Imm32(offset0), base, ir.Imm32(2));
            const IR::U32 quad_base = ir.BitwiseAnd(lane_id, ir.Imm32(~3u));
            SetDst(inst.dst[0], ir.Shuffle(src, ir.BitwiseOr(quad_base, sel)));
        }
    } else {
        const u8 and_mask = (offset0 & 0x1f) | (~u8{0} << 5);
        const u8 or_mask = (offset0 >> 5) | ((offset1 & 0x3) << 3);
        const u8 xor_mask = offset1 >> 2;
        if (or_mask == 0u && and_mask == 255u) {
            SetDst(inst.dst[0], ir.ShuffleXor(src, ir.Imm32(xor_mask)));
        } else {
            const IR::U32 lane_id = ir.LaneId();
            const IR::U32 local = ir.BitwiseAnd(lane_id, ir.Imm32(31u));
            const IR::U32 half = ir.BitwiseAnd(lane_id, ir.Imm32(~31u));
            const IR::U32 index = ir.BitwiseXor(
                ir.BitwiseOr(ir.BitwiseAnd(local, ir.Imm32(and_mask)), ir.Imm32(or_mask)),
                ir.Imm32(xor_mask));
            SetDst(inst.dst[0], ir.Shuffle(src, ir.BitwiseOr(index, half)));
        }
    }
}

void Translator::DS_APPEND(const GcnInst& inst) {
    const u32 inst_offset = (u32(inst.control.ds.offset1) << 8u) + inst.control.ds.offset0;
    const IR::U32 base = ir.BitFieldExtract(ir.GetM0(), ir.Imm32(16), ir.Imm32(16));
    const IR::U32 gds_offset = ir.IAdd(base, ir.Imm32(inst_offset));
    const IR::U32 prev = ir.DataAppend(ir.ShiftRightLogical(gds_offset, ir.Imm32(2u)));
    SetDst(inst.dst[0], prev);
}

void Translator::DS_CONSUME(const GcnInst& inst) {
    const u32 inst_offset = (u32(inst.control.ds.offset1) << 8u) + inst.control.ds.offset0;
    const IR::U32 base = ir.BitFieldExtract(ir.GetM0(), ir.Imm32(16), ir.Imm32(16));
    const IR::U32 gds_offset = ir.IAdd(base, ir.Imm32(inst_offset));
    const IR::U32 prev = ir.DataConsume(ir.ShiftRightLogical(gds_offset, ir.Imm32(2u)));
    SetDst(inst.dst[0], prev);
}

void Translator::DS_ORDERED_COUNT(const GcnInst& inst) {
    ASSERT_MSG(info.sw_stage == SwStage::Compute, "Only supported in compute");
    LOG_ERROR(Render_Recompiler, "Found DS_ORDERED_COUNT");
    const IR::U32 value{GetSrc(inst.src[0])};
    const u32 offset = (inst.control.ds.offset1 << 8) | inst.control.ds.offset0;
    OrderedCount::Flags flags{.raw = offset};

    ASSERT_MSG(flags.wave_release.Value(), "DS_ORDERED_COUNT has release==0");

    const IR::U1 exec = ir.GetExec();
    // we need to execute the op when no lanes are active to advance counter
    // without performing atomic
    const IR::U1 elected = ir.ElectOrLane0(exec);
    const IR::U32 m0{ir.GetM0()};
    const IR::U32 append_term{ir.BitFieldExtract(m0, ir.Imm32(0u), ir.Imm32(16u))};
    const IR::U32 m0_hi{ir.BitFieldExtract(m0, ir.Imm32(16u), ir.Imm32(16u))};
    const IR::U32 gds_offset{ir.IAdd(m0_hi, ir.Imm32(u32(inst.control.ds.offset0)))};
    const IR::U32 ordered_count_result =
        ir.OrderedCount(value, gds_offset, append_term, elected, exec, flags);
    const IR::U32 broadcast = ir.OrderedCountEpilogue(ordered_count_result, elected);
    SetDst(inst.dst[0], broadcast);
}

} // namespace Shader::Gcn
