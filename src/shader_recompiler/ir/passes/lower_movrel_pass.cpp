// SPDX-FileCopyrightText: Copyright 2026 shadPS4 Emulator Project
// SPDX-License-Identifier: GPL-2.0-or-later

#include <algorithm>
#include <optional>
#include <span>
#include <unordered_map>
#include <unordered_set>
#include <vector>

#include "shader_recompiler/ir/basic_block.h"
#include "shader_recompiler/ir/dominance.h"
#include "shader_recompiler/ir/ir_emitter.h"
#include "shader_recompiler/ir/opcodes.h"
#include "shader_recompiler/ir/passes/ir_passes.h"
#include "shader_recompiler/ir/program.h"
#include "shader_recompiler/runtime_info.h"

namespace Shader::Optimization {

namespace {

std::optional<u32> AnalyzeLoopInduction(const IR::Inst* phi) {
    const IR::Block* header = phi->GetParent();
    if (!header || phi->NumArgs() != 2) {
        return std::nullopt;
    }

    const IR::Block* latch = nullptr;
    size_t latch_idx = 0;
    size_t back_edges = 0;

    for (size_t i = 0; i < 2; ++i) {
        const IR::Block* pred = phi->PhiBlock(i);
        if (IR::Dominates(const_cast<IR::Block*>(header), const_cast<IR::Block*>(pred))) {
            latch = pred;
            latch_idx = i;
            back_edges++;
        }
    }

    if (back_edges != 1 || !latch) {
        return std::nullopt;
    }

    // Step must be an increment by a positive constant along the loop back-edge
    const IR::Value& step_val = phi->Arg(latch_idx);
    const IR::Inst* step_inst = step_val.TryInst();
    if (!step_inst || step_inst->GetOpcode() != IR::Opcode::IAdd32) {
        return std::nullopt;
    }

    u32 step_k = 0;
    if (step_inst->Arg(0).TryInst() == phi && step_inst->Arg(1).IsImmediate()) {
        step_k = step_inst->Arg(1).U32();
    } else if (step_inst->Arg(1).TryInst() == phi && step_inst->Arg(0).IsImmediate()) {
        step_k = step_inst->Arg(0).U32();
    } else {
        return std::nullopt;
    }

    if (step_k == 0) {
        return std::nullopt;
    }

    auto is_target = [&](const IR::Value& v) {
        return v.TryInst() == phi || v.TryInst() == step_inst;
    };

    auto check_inst_bound = [&](const IR::Inst* cond_inst) -> std::optional<u32> {
        while (cond_inst) {
            if (cond_inst->GetOpcode() == IR::Opcode::ConditionRef ||
                cond_inst->GetOpcode() == IR::Opcode::LogicalNot) {
                cond_inst = cond_inst->Arg(0).TryInst();
            } else {
                break;
            }
        }
        if (!cond_inst) {
            return std::nullopt;
        }

        const auto op = cond_inst->GetOpcode();
        if (op == IR::Opcode::ULessThan32 || op == IR::Opcode::SLessThan32) {
            if (is_target(cond_inst->Arg(0)) && cond_inst->Arg(1).IsImmediate()) {
                const u32 lim = cond_inst->Arg(1).U32();
                if (lim > 0) {
                    return lim - 1;
                }
            }
        } else if (op == IR::Opcode::ULessThanEqual32 || op == IR::Opcode::SLessThanEqual32) {
            if (is_target(cond_inst->Arg(0)) && cond_inst->Arg(1).IsImmediate()) {
                return cond_inst->Arg(1).U32();
            }
        } else if (op == IR::Opcode::UGreaterThan32 || op == IR::Opcode::SGreaterThan32) {
            if (is_target(cond_inst->Arg(1)) && cond_inst->Arg(0).IsImmediate()) {
                const u32 lim = cond_inst->Arg(0).U32();
                if (lim > 0) {
                    return lim - 1;
                }
            }
        } else if (op == IR::Opcode::UGreaterThanEqual32 || op == IR::Opcode::SGreaterThanEqual32) {
            if (is_target(cond_inst->Arg(1)) && cond_inst->Arg(0).IsImmediate()) {
                return cond_inst->Arg(0).U32();
            }
        }
        return std::nullopt;
    };

    auto check_block_bound = [&](const IR::Block* b) -> std::optional<u32> {
        if (!b) {
            return std::nullopt;
        }
        return check_inst_bound(b->branch_cond.TryInst());
    };

    if (auto bound = check_block_bound(header)) {
        return bound;
    }
    if (auto bound = check_block_bound(latch)) {
        return bound;
    }
    if (auto bound = check_block_bound(step_inst->GetParent())) {
        return bound;
    }
    for (const IR::Block* pred : latch->imm_predecessors) {
        if (auto bound = check_block_bound(pred)) {
            return bound;
        }
    }

    auto check_uses = [&](const IR::Inst* target) -> std::optional<u32> {
        for (const auto& use : target->Uses()) {
            if (const IR::Inst* user = use.user) {
                if (auto bound = check_inst_bound(user)) {
                    return bound;
                }
            }
        }
        return std::nullopt;
    };

    if (auto bound = check_uses(step_inst)) {
        return bound;
    }
    if (auto bound = check_uses(phi)) {
        return bound;
    }

    return std::nullopt;
}

u32 FindUpperBound(const IR::Value& val, u32 unbounded,
                   std::unordered_set<const IR::Inst*>& active_stack,
                   std::unordered_map<const IR::Inst*, u32>& memo, u32 depth = 0) {
    if (depth > 24 || val.IsEmpty()) {
        return unbounded;
    }
    if (val.IsImmediate()) {
        return val.U32();
    }
    const IR::Inst* inst = val.TryInst();
    if (!inst) {
        return unbounded;
    }
    if (active_stack.contains(inst)) {
        return unbounded;
    }
    if (const auto it = memo.find(inst); it != memo.end()) {
        return it->second;
    }

    active_stack.insert(inst);

    auto compute = [&]() -> u32 {
        switch (inst->GetOpcode()) {
        case IR::Opcode::BitCastU32F32:
        case IR::Opcode::ReadFirstLane:
            return FindUpperBound(inst->Arg(0), unbounded, active_stack, memo, depth + 1);
        case IR::Opcode::BitwiseAnd32: {
            const u32 b0 = FindUpperBound(inst->Arg(0), unbounded, active_stack, memo, depth + 1);
            const u32 b1 = FindUpperBound(inst->Arg(1), unbounded, active_stack, memo, depth + 1);
            return std::min(b0, b1);
        }
        case IR::Opcode::UMin32: {
            const u32 b0 = FindUpperBound(inst->Arg(0), unbounded, active_stack, memo, depth + 1);
            const u32 b1 = FindUpperBound(inst->Arg(1), unbounded, active_stack, memo, depth + 1);
            return std::min(b0, b1);
        }
        case IR::Opcode::UMax32: {
            const u32 b0 = FindUpperBound(inst->Arg(0), unbounded, active_stack, memo, depth + 1);
            const u32 b1 = FindUpperBound(inst->Arg(1), unbounded, active_stack, memo, depth + 1);
            return (b0 < unbounded && b1 < unbounded) ? std::max(b0, b1) : unbounded;
        }
        case IR::Opcode::SelectU32: {
            const u32 b0 = FindUpperBound(inst->Arg(1), unbounded, active_stack, memo, depth + 1);
            const u32 b1 = FindUpperBound(inst->Arg(2), unbounded, active_stack, memo, depth + 1);
            return (b0 < unbounded && b1 < unbounded) ? std::max(b0, b1) : unbounded;
        }
        case IR::Opcode::ShiftLeftLogical32: {
            if (inst->Arg(1).IsImmediate()) {
                const u32 shift = inst->Arg(1).U32();
                if (shift < 32) {
                    const u64 b = static_cast<u64>(FindUpperBound(inst->Arg(0), unbounded,
                                                                  active_stack, memo, depth + 1))
                                  << shift;
                    return b < unbounded ? static_cast<u32>(b) : unbounded;
                }
            }
            return unbounded;
        }
        case IR::Opcode::ShiftRightLogical32: {
            if (inst->Arg(1).IsImmediate()) {
                const u32 shift = inst->Arg(1).U32();
                if (shift < 32) {
                    const u32 b =
                        FindUpperBound(inst->Arg(0), unbounded, active_stack, memo, depth + 1);
                    return b < unbounded ? (b >> shift) : unbounded;
                }
            }
            return unbounded;
        }
        case IR::Opcode::IMul32: {
            const u32 b0 = FindUpperBound(inst->Arg(0), unbounded, active_stack, memo, depth + 1);
            const u32 b1 = FindUpperBound(inst->Arg(1), unbounded, active_stack, memo, depth + 1);
            if (b0 < unbounded && b1 < unbounded) {
                const u64 p = static_cast<u64>(b0) * b1;
                return p < unbounded ? static_cast<u32>(p) : unbounded;
            }
            return unbounded;
        }
        case IR::Opcode::IAdd32: {
            const u32 b0 = FindUpperBound(inst->Arg(0), unbounded, active_stack, memo, depth + 1);
            const u32 b1 = FindUpperBound(inst->Arg(1), unbounded, active_stack, memo, depth + 1);
            if (b0 < unbounded && b1 < unbounded) {
                const u64 s = static_cast<u64>(b0) + b1;
                return s < unbounded ? static_cast<u32>(s) : unbounded;
            }
            return unbounded;
        }
        case IR::Opcode::Phi: {
            if (const auto bound = AnalyzeLoopInduction(inst)) {
                return *bound;
            }

            u32 max_arg = 0;
            bool has_valid_arg = false;
            for (size_t i = 0; i < inst->NumArgs(); ++i) {
                const auto& arg = inst->Arg(i);
                if (const auto* arg_inst = arg.TryInst()) {
                    if (active_stack.contains(arg_inst)) {
                        continue;
                    }
                }
                const u32 arg_b = FindUpperBound(arg, unbounded, active_stack, memo, depth + 1);
                if (arg_b >= unbounded) {
                    return unbounded;
                }
                has_valid_arg = true;
                max_arg = std::max(max_arg, arg_b);
            }
            return has_valid_arg ? max_arg : unbounded;
        }
        default:
            return unbounded;
        }
    };

    const u32 result = compute();
    active_stack.erase(inst);
    memo[inst] = result;
    return result;
}

/// What a relative move names: its first register and how many the index can reach.
struct MovRel {
    MovRel(const IR::Inst& inst, const RuntimeInfo& runtime_info) {
        switch (inst.GetOpcode()) {
        case IR::Opcode::VMovRelS:
        case IR::Opcode::VMovRelD:
            first = static_cast<u32>(inst.Arg(0).VectorReg());
            limit = runtime_info.props.num_allocated_vgprs;
            break;
        case IR::Opcode::SMovRelS:
        case IR::Opcode::SMovRelD:
            first = static_cast<u32>(inst.Arg(0).ScalarReg());
            limit = NumIndexedScalarRegs;
            is_scalar = true;
            break;
        default:
            return;
        }
        is_source =
            inst.GetOpcode() == IR::Opcode::VMovRelS || inst.GetOpcode() == IR::Opcode::SMovRelS;
        index = IR::U32{inst.Arg(is_source ? 1 : 2)};
        max_index = limit > first ? limit - first - 1 : 0;
        is_valid = true;
    }

    // S0 to S103. The special registers after them cannot be indexed.
    static constexpr u32 NumIndexedScalarRegs = 104;

    bool is_valid{};
    bool is_scalar{};
    bool is_source{};
    u32 first{};
    u32 limit{};
    u32 max_index{};
    IR::U32 index;
};

} // Anonymous namespace

std::vector<u32> AnalyzeMovRelBounds(const IR::Program& program, const RuntimeInfo& runtime_info) {
    IR::ComputeDominators(program.post_order_blocks);

    std::vector<u32> bounds;
    std::unordered_set<const IR::Inst*> active_stack;
    std::unordered_map<const IR::Inst*, u32> memo;

    for (const auto* block : program.blocks) {
        for (const IR::Inst& inst : block->Instructions()) {
            if (const MovRel movrel{inst, runtime_info}; movrel.is_valid) {
                // A bound is only remembered up to the largest index of the move it was found for.
                memo.clear();
                bounds.push_back(
                    FindUpperBound(movrel.index, movrel.max_index, active_stack, memo, 0));
            }
        }
    }
    return bounds;
}

void LowerMovRelPass(IR::Program& program, const RuntimeInfo& runtime_info,
                     std::span<const u32> bounds) {
    size_t bound_idx = 0;

    for (auto* block : program.blocks) {
        for (auto it = block->begin(); it != block->end();) {
            IR::Inst& inst = *it;
            const auto next_it = std::next(it);
            const MovRel movrel{inst, runtime_info};
            if (!movrel.is_valid) {
                it = next_it;
                continue;
            }

            const u32 max_index =
                bound_idx < bounds.size() ? bounds[bound_idx++] : movrel.max_index;
            const u32 end =
                static_cast<u32>(std::min<u64>(u64{movrel.first} + max_index + 1, movrel.limit));

            IR::IREmitter ir{*block, it};
            const auto get = [&](u32 reg) {
                return movrel.is_scalar ? ir.GetScalarReg(IR::ScalarReg::S0 + reg)
                                        : ir.GetVectorReg(IR::VectorReg::V0 + reg);
            };
            if (movrel.is_source) {
                // An index out of range reads the first register.
                IR::U32 result = get(0);
                for (u32 i = movrel.first; i < end; ++i) {
                    const IR::U1 cond = ir.IEqual(movrel.index, ir.Imm32(i - movrel.first));
                    result = IR::U32{ir.Select(cond, get(i), result)};
                }
                inst.ReplaceUsesWithAndRemove(result);
            } else {
                const IR::U32 value{inst.Arg(1)};
                for (u32 i = movrel.first; i < end; ++i) {
                    const IR::U1 cond = ir.IEqual(movrel.index, ir.Imm32(i - movrel.first));
                    const IR::U32 result{ir.Select(cond, value, get(i))};
                    if (movrel.is_scalar) {
                        ir.SetScalarReg(IR::ScalarReg::S0 + i, result);
                    } else {
                        ir.SetVectorReg(IR::VectorReg::V0 + i, result);
                    }
                }
                inst.Invalidate();
            }
            it = next_it;
        }
    }
}

} // namespace Shader::Optimization
