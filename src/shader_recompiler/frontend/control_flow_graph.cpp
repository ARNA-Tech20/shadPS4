// SPDX-FileCopyrightText: Copyright 2024-2026 shadPS4 Emulator Project
// SPDX-License-Identifier: GPL-2.0-or-later

#include <algorithm>
#include <bitset>
#include <optional>
#include <unordered_map>
#include <unordered_set>
#include <vector>
#include "common/assert.h"
#include "common/logging/log.h"
#include "shader_recompiler/frontend/control_flow_graph.h"
#include "shader_recompiler/ir/condition.h"

namespace Shader::Gcn {

struct Compare {
    bool operator()(const Block& lhs, u32 rhs) const noexcept {
        return lhs.begin < rhs;
    }

    bool operator()(u32 lhs, const Block& rhs) const noexcept {
        return lhs < rhs.begin;
    }

    bool operator()(const Block& lhs, const Block& rhs) const noexcept {
        return lhs.begin < rhs.begin;
    }
};

static IR::Condition MakeCondition(const GcnInst& inst) {
    if (inst.IsCmpx()) {
        return IR::Condition::Execnz;
    }

    switch (inst.opcode) {
    case Opcode::S_CBRANCH_SCC0:
        return IR::Condition::Scc0;
    case Opcode::S_CBRANCH_SCC1:
        return IR::Condition::Scc1;
    case Opcode::S_CBRANCH_VCCZ:
        return IR::Condition::Vccz;
    case Opcode::S_CBRANCH_VCCNZ:
        return IR::Condition::Vccnz;
    case Opcode::S_CBRANCH_EXECZ:
        return IR::Condition::Execz;
    case Opcode::S_CBRANCH_EXECNZ:
        return IR::Condition::Execnz;
    default:
        return IR::Condition::True;
    }
}

static bool IsSaveExec(const GcnInst& inst) {
    switch (inst.opcode) {
    case Opcode::S_AND_SAVEEXEC_B64:
    case Opcode::S_OR_SAVEEXEC_B64:
    case Opcode::S_XOR_SAVEEXEC_B64:
    case Opcode::S_ANDN2_SAVEEXEC_B64:
    case Opcode::S_ORN2_SAVEEXEC_B64:
    case Opcode::S_NAND_SAVEEXEC_B64:
    case Opcode::S_NOR_SAVEEXEC_B64:
    case Opcode::S_XNOR_SAVEEXEC_B64:
        return true;
    default:
        return false;
    }
}

static bool IsExecMaskOp(const GcnInst& inst) {
    if (inst.dst[0].field != OperandField::ExecLo) {
        return false;
    }
    switch (inst.opcode) {
    case Opcode::S_AND_B64:
    case Opcode::S_OR_B64:
    case Opcode::S_XOR_B64:
    case Opcode::S_ANDN2_B64:
    case Opcode::S_ORN2_B64:
    case Opcode::S_NAND_B64:
    case Opcode::S_NOR_B64:
    case Opcode::S_XNOR_B64:
        return true;
    default:
        return false;
    }
}

static bool IgnoresExecMask(const GcnInst& inst) {
    // EXEC mask does not affect scalar instructions or branches.
    switch (inst.category) {
    case InstCategory::ScalarALU:
    case InstCategory::ScalarMemory:
    case InstCategory::FlowControl:
        return true;
    default:
        break;
    }
    if (inst.category == InstCategory::Export && inst.control.exp.vm) {
        return true;
    }
    // Read/Write Lane instructions are not affected either.
    switch (inst.opcode) {
    case Opcode::V_READLANE_B32:
    case Opcode::V_WRITELANE_B32:
    case Opcode::V_READFIRSTLANE_B32:
    case Opcode::DS_ORDERED_COUNT:
        return true;
    default:
        break;
    }
    return false;
}

static std::optional<u32> ResolveSetPcTarget(std::span<const GcnInst> list, u32 setpc_index,
                                             std::span<const u32> pc_map) {
    if (setpc_index < 3) {
        return std::nullopt;
    }

    const auto& getpc = list[setpc_index - 3];
    const auto& arith = list[setpc_index - 2];
    const auto& setpc = list[setpc_index];

    if (getpc.opcode != Opcode::S_GETPC_B64 ||
        !(arith.opcode == Opcode::S_ADD_U32 || arith.opcode == Opcode::S_SUB_U32) ||
        setpc.opcode != Opcode::S_SETPC_B64)
        return std::nullopt;

    if (getpc.dst[0].code != setpc.src[0].code || arith.dst[0].code != setpc.src[0].code)
        return std::nullopt;

    if (arith.src_count < 2 || arith.src[1].field != OperandField::LiteralConst)
        return std::nullopt;

    const u32 imm = arith.src[1].code;

    const s32 signed_offset =
        (arith.opcode == Opcode::S_ADD_U32) ? static_cast<s32>(imm) : -static_cast<s32>(imm);

    const u32 base_pc = pc_map[setpc_index - 3] + getpc.length;

    const u32 result_pc = static_cast<u32>(static_cast<s32>(base_pc) + signed_offset);
    LOG_DEBUG(Render_Recompiler, "SetPC target: {} + {} = {}", base_pc, signed_offset, result_pc);
    return result_pc & ~0x3u;
}

static constexpr size_t LabelReserveSize = 32;

CFG::CFG(Common::ObjectPool<Block>& block_pool_, std::span<const GcnInst> inst_list_,
         bool is_compute_)
    : block_pool{block_pool_}, inst_list{inst_list_}, is_compute{is_compute_} {
    index_to_pc.resize(inst_list.size() + 1);
    labels.reserve(LabelReserveSize);
    EmitLabels();
    EmitBlocks();
    LinkBlocks();
    SplitDivergenceScopes();
    RemoveUnreachableBlocks();
}

void CFG::EmitLabels() {
    // Always set a label at entry point.
    u32 pc = 0;
    AddLabel(pc);

    // Iterate instruction list and add labels to branch targets.
    for (u32 i = 0; i < inst_list.size(); i++) {
        index_to_pc[i] = pc;
        const GcnInst inst = inst_list[i];
        if (inst.IsUnconditionalBranch()) {
            u32 target = inst.BranchTarget(pc);
            if (inst.opcode == Opcode::S_SETPC_B64) {
                if (auto t = ResolveSetPcTarget(inst_list, i, index_to_pc)) {
                    target = *t;
                } else {
                    ASSERT_MSG(
                        false,
                        "S_SETPC_B64 without a resolvable offset at PC {:#x} (Index {}): Involved "
                        "instructions not recognized or invalid pattern",
                        pc, i);
                }
            }
            AddLabel(target);
            // Emit this label so that the block ends with the branching instruction
            AddLabel(pc + inst.length);
        } else if (inst.IsConditionalBranch()) {
            const u32 true_label = inst.BranchTarget(pc);
            const u32 false_label = pc + inst.length;
            if (true_label != false_label) {
                AddLabel(true_label);
                AddLabel(false_label);
            }
        } else if (inst.opcode == Opcode::S_ENDPGM) {
            const u32 next_label = pc + inst.length;
            AddLabel(next_label);
        }

        pc += inst.length;
    }
    index_to_pc[inst_list.size()] = pc;

    // Sort labels to make sure block insertion is correct.
    std::ranges::sort(labels);
}

namespace {

/// Follows EXEC through the program to tell where it may leave out threads that are still running
/// the code. Instructions have no other way to know that they must not touch these threads.
class ExecTracker {
public:
    explicit ExecTracker(bool is_compute_) : is_compute{is_compute_} {}

    /// Returns true if the instruction changes the set of active threads.
    [[nodiscard]] bool ChangesExec(const GcnInst& inst) const {
        if (inst.IsCmpx() || IsSaveExec(inst)) {
            return true;
        }
        if (inst.dst[0].field != OperandField::ExecLo) {
            return false;
        }
        // Other stages leave the threads masked by other instructions running, these are often
        // helper threads which are needed for derivatives.
        return is_compute ? inst.category == InstCategory::ScalarALU
                          : inst.opcode == Opcode::S_MOV_B64 || IsExecMaskOp(inst);
    }

    /// Returns true if threads may be left out by EXEC after the instruction.
    [[nodiscard]] bool IsMaskedAfter(const GcnInst& inst) const {
        if (inst.IsCmpx() || IsSaveExec(inst)) {
            return true;
        }
        if (inst.opcode == Opcode::S_CBRANCH_EXECZ) {
            // Threads that are left out took the branch.
            return false;
        }
        if (!ChangesExec(inst)) {
            return is_masked;
        }
        const auto& src0 = inst.src[0];
        const auto& src1 = inst.src[1];
        switch (inst.opcode) {
        case Opcode::S_MOV_B64:
            if (src0.field == OperandField::SignedConstIntNeg) {
                return false; // -1
            }
            return FindSaved(src0).value_or(is_compute);
        case Opcode::S_OR_B64: {
            // Brings back the threads that were active when either of the operands was saved.
            const auto saved0 = FindSaved(src0);
            const auto saved1 = FindSaved(src1);
            if (saved0 || saved1) {
                return saved0.value_or(true) && saved1.value_or(true);
            }
            return is_masked;
        }
        case Opcode::S_ANDN2_B64:
            return true;
        default:
            return is_compute || is_masked;
        }
    }

    [[nodiscard]] bool IsMasked() const {
        return is_masked;
    }

    void Advance(const GcnInst& inst) {
        const bool was_masked = is_masked;
        is_masked = IsMaskedAfter(inst);
        const auto& dst = inst.dst[0];
        if (dst.field != OperandField::ScalarGPR && dst.field != OperandField::VccLo) {
            return;
        }
        const u32 reg = RegIndex(dst);
        const bool saves_exec = IsSaveExec(inst) || (inst.opcode == Opcode::S_MOV_B64 &&
                                                     inst.src[0].field == OperandField::ExecLo);
        const auto copied =
            inst.opcode == Opcode::S_MOV_B64 ? FindSaved(inst.src[0]) : std::optional<bool>{};
        saved.erase(reg - 1);
        saved.erase(reg);
        saved.erase(reg + 1);
        if (saves_exec) {
            saved[reg] = was_masked;
        } else if (copied) {
            saved[reg] = *copied;
        }
    }

private:
    static u32 RegIndex(const InstOperand& operand) {
        return operand.field == OperandField::VccLo ? static_cast<u32>(OperandField::VccLo)
                                                    : operand.code;
    }

    [[nodiscard]] std::optional<bool> FindSaved(const InstOperand& operand) const {
        if (operand.field == OperandField::ExecLo) {
            return std::nullopt;
        }
        if (operand.field != OperandField::ScalarGPR && operand.field != OperandField::VccLo) {
            return std::nullopt;
        }
        const auto it = saved.find(RegIndex(operand));
        return it != saved.end() ? std::optional{it->second} : std::nullopt;
    }

    bool is_compute;
    bool is_masked{};
    /// Registers that hold a copy of EXEC, and whether threads were left out at that time.
    std::unordered_map<u32, bool> saved;
};

/// Scalar state of the guest, indexed by operand encoding.
using ScalarSet = std::bitset<256>;

constexpr u32 SccIndex = static_cast<u32>(OperandField::Scc);
constexpr u32 VccIndex = static_cast<u32>(OperandField::VccLo);
constexpr u32 M0Index = static_cast<u32>(OperandField::M0);

void AddRange(ScalarSet& set, u32 first, u32 count) {
    for (u32 i = first; i < first + count && i <= static_cast<u32>(OperandField::ExecHi); ++i) {
        set.set(i);
    }
}

bool IsVectorCompare(const GcnInst& inst) {
    // The SDWA form of the instructions is not told apart here, it writes the same operand.
    return inst.dst[1].field != OperandField::Undefined && !inst.IsCmpx() &&
           inst.opcode >= Opcode::V_CMP_F_F32 && inst.opcode <= Opcode::V_CMPX_T_U64;
}

/// Scalar registers written by a scalar instruction or a vector comparison.
ScalarSet ScalarWrites(const GcnInst& inst) {
    ScalarSet result;
    if (IsVectorCompare(inst)) {
        AddRange(result, inst.dst[1].code, 2);
        return result;
    }
    if (inst.category == InstCategory::ScalarMemory) {
        AddRange(result, inst.dst[0].code, std::max<u32>(inst.control.smrd.count, 1));
        return result;
    }
    if (inst.category != InstCategory::ScalarALU) {
        return result;
    }
    switch (inst.opcode) {
    case Opcode::S_MOV_B32:
    case Opcode::S_MOV_B64:
    case Opcode::S_MOVK_I32:
    case Opcode::S_CMOV_B32:
    case Opcode::S_CMOV_B64:
    case Opcode::S_CMOVK_I32:
    case Opcode::S_CSELECT_B32:
    case Opcode::S_CSELECT_B64:
    case Opcode::S_BREV_B32:
    case Opcode::S_BREV_B64:
    case Opcode::S_FF0_I32_B32:
    case Opcode::S_FF0_I32_B64:
    case Opcode::S_FF1_I32_B32:
    case Opcode::S_FF1_I32_B64:
    case Opcode::S_FLBIT_I32_B32:
    case Opcode::S_FLBIT_I32_B64:
    case Opcode::S_FLBIT_I32:
    case Opcode::S_FLBIT_I32_I64:
    case Opcode::S_SEXT_I32_I8:
    case Opcode::S_SEXT_I32_I16:
    case Opcode::S_BITSET0_B32:
    case Opcode::S_BITSET0_B64:
    case Opcode::S_BITSET1_B32:
    case Opcode::S_BITSET1_B64:
    case Opcode::S_GETPC_B64:
    case Opcode::S_MUL_I32:
    case Opcode::S_BFM_B32:
    case Opcode::S_BFM_B64:
        break;
    default:
        result.set(SccIndex);
        break;
    }
    const auto& dst = inst.dst[0];
    if (dst.field != OperandField::Undefined && dst.code != 0xFFFFFFFF) {
        const bool is_64 = dst.type == ScalarType::Uint64 || dst.type == ScalarType::Sint64;
        AddRange(result, dst.code, is_64 ? 2 : 1);
    }
    return result;
}

/// Scalar registers an instruction may read, this can be more than it does.
ScalarSet ScalarReads(const GcnInst& inst) {
    ScalarSet result;
    const auto add_operand = [&](const InstOperand& operand, u32 count) {
        if (operand.field == OperandField::VectorGPR || operand.code > 255) {
            return;
        }
        if (operand.code == SccIndex) {
            result.set(SccIndex);
        }
        AddRange(result, operand.code, count);
    };
    switch (inst.category) {
    case InstCategory::ScalarMemory:
        AddRange(result, inst.src[0].code * 2, 4);
        add_operand(inst.src[1], 1);
        return result;
    case InstCategory::ScalarALU:
        for (const auto& src : inst.src) {
            add_operand(src, 2);
        }
        // Some instructions keep a part of the destination.
        if (inst.src_count == 0 || !ScalarWrites(inst).test(SccIndex)) {
            add_operand(inst.dst[0], 2);
        }
        result.set(M0Index);
        switch (inst.opcode) {
        case Opcode::S_ADDC_U32:
        case Opcode::S_SUBB_U32:
        case Opcode::S_CSELECT_B32:
        case Opcode::S_CSELECT_B64:
        case Opcode::S_CMOV_B32:
        case Opcode::S_CMOV_B64:
        case Opcode::S_CMOVK_I32:
            result.set(SccIndex);
            break;
        default:
            break;
        }
        return result;
    case InstCategory::FlowControl:
        for (const auto& src : inst.src) {
            add_operand(src, 2);
        }
        result.set(M0Index);
        if (inst.opcode == Opcode::S_CBRANCH_SCC0 || inst.opcode == Opcode::S_CBRANCH_SCC1) {
            result.set(SccIndex);
        }
        if (inst.opcode == Opcode::S_CBRANCH_VCCZ || inst.opcode == Opcode::S_CBRANCH_VCCNZ) {
            AddRange(result, VccIndex, 2);
        }
        return result;
    case InstCategory::VectorMemory:
        // Descriptors are encoded by their first register divided by four.
        for (const u32 i : {2U, 3U}) {
            if (inst.src[i].field == OperandField::ScalarGPR) {
                AddRange(result, inst.src[i].code, 1);
                AddRange(result, inst.src[i].code * 4, 8);
            } else {
                add_operand(inst.src[i], 1);
            }
        }
        result.set(M0Index);
        return result;
    default:
        for (const auto& src : inst.src) {
            add_operand(src, 2);
        }
        result.set(M0Index);
        // Conditions of V_CNDMASK, V_ADDC, V_DIV_FMAS and others are often implicit.
        if (inst.encoding == InstEncoding::VOP2 || inst.encoding == InstEncoding::VOP3) {
            switch (inst.opcode) {
            case Opcode::V_CNDMASK_B32:
            case Opcode::V_ADDC_U32:
            case Opcode::V_SUBB_U32:
            case Opcode::V_SUBBREV_U32:
            case Opcode::V_DIV_FMAS_F32:
            case Opcode::V_DIV_FMAS_F64:
                AddRange(result, VccIndex, 2);
                break;
            default:
                break;
            }
        }
        return result;
    }
}

} // Anonymous namespace

void CFG::SplitDivergenceScopes() {
    ExecTracker tracker{is_compute};
    const auto is_close_scope = [&tracker](const GcnInst& inst) {
        // A scope ends where EXEC changes, usually to restore the backup made when entering it.
        return tracker.ChangesExec(inst) ||
               // Sometimes compiler might insert instructions between the SAVEEXEC and the branch.
               // Those instructions need to be wrapped in the condition as well so allow branch
               // as end scope instruction.
               inst.opcode == Opcode::S_CBRANCH_EXECZ || inst.opcode == Opcode::S_ENDPGM;
    };

    // Scalar registers are shared by all threads and scalar instructions run no matter what EXEC
    // is. If the result is used after the scope, threads that skip the scope need it too, so these
    // instructions must stay out of it. The same goes for comparisons, which write a zero for the
    // threads that are left out. Start by finding what is live at the end of each block.
    std::unordered_map<const Block*, ScalarSet> live_in;
    std::unordered_map<const Block*, ScalarSet> live_out;
    for (bool changed = true; changed;) {
        changed = false;
        for (auto blk = blocks.rbegin(); blk != blocks.rend(); blk++) {
            ScalarSet live;
            for (const Block* successor : {blk->branch_true, blk->branch_false}) {
                if (successor) {
                    live |= live_in[successor];
                }
            }
            live_out[&*blk] = live;
            for (size_t index = blk->end_index + 1; index-- > blk->begin_index;) {
                live &= ~ScalarWrites(inst_list[index]);
                live |= ScalarReads(inst_list[index]);
            }
            auto& previous = live_in[&*blk];
            changed |= previous != live;
            previous = live;
        }
    }
    std::vector<bool> escapes_scope(inst_list.size());
    for (const auto& blk : blocks) {
        // Go backwards. Outside of the instructions between two changes of EXEC everything that is
        // read keeps a register alive, inside only what is read by an instruction that has to run
        // for all threads.
        ScalarSet live = live_out[&blk];
        ScalarSet escaping = live;
        for (size_t index = blk.end_index + 1; index-- > blk.begin_index;) {
            const auto& inst = inst_list[index];
            const auto writes = ScalarWrites(inst);
            const auto reads = ScalarReads(inst);
            live &= ~writes;
            live |= reads;
            if (is_close_scope(inst)) {
                escaping = live;
                continue;
            }
            if ((writes & escaping).any()) {
                escapes_scope[index] = true;
                escaping &= ~writes;
                escaping |= reads;
            }
        }
    }

    for (auto blk = blocks.begin(); blk != blocks.end(); blk++) {
        auto next_blk = std::next(blk);
        s32 curr_begin = -1;
        for (size_t index = blk->begin_index; index <= blk->end_index; index++) {
            const auto& inst = inst_list[index];
            // A scope starts where EXEC changes and leaves out threads. It is interrupted by
            // instructions that have to run for all threads.
            const bool interrupts = escapes_scope[index] && tracker.IsMasked();
            const bool is_close = is_close_scope(inst) || interrupts;
            const bool is_open =
                (tracker.ChangesExec(inst) && tracker.IsMaskedAfter(inst)) || interrupts;
            if ((is_close || index == blk->end_index) && curr_begin != -1) {
                // If there are no instructions inside scope don't do anything.
                if (index - curr_begin == 1 && is_close) {
                    curr_begin = is_open ? static_cast<s32>(index) : -1;
                    tracker.Advance(inst);
                    continue;
                }
                // If all instructions in the scope ignore exec masking, we shouldn't insert a
                // scope.
                const auto start = inst_list.begin() + curr_begin + 1;
                if (!std::ranges::all_of(start, inst_list.begin() + index + !is_close,
                                         IgnoresExecMask)) {
                    // Determine the first instruction affected by the exec mask.
                    do {
                        ++curr_begin;
                    } while (IgnoresExecMask(inst_list[curr_begin]));

                    // Determine the last instruction affected by the exec mask. An instruction that
                    // closes the scope is not part of it.
                    s32 curr_end = is_close ? index - 1 : index;
                    while (IgnoresExecMask(inst_list[curr_end])) {
                        --curr_end;
                    }

                    // Create a new block for the divergence scope.
                    Block* block = block_pool.Create();
                    block->begin = index_to_pc[curr_begin];
                    block->end = index_to_pc[curr_end];
                    block->begin_index = curr_begin;
                    block->end_index = curr_end;
                    block->end_inst = inst_list[curr_end];
                    block->num_predecessors = 1;
                    blocks.insert_before(next_blk, *block);

                    // If we are inside the parent block, make an epilogue block and jump to it.
                    if (curr_end != blk->end_index) {
                        Block* epi_block = block_pool.Create();
                        epi_block->begin = index_to_pc[curr_end + 1];
                        epi_block->end = blk->end;
                        epi_block->begin_index = curr_end + 1;
                        epi_block->end_index = blk->end_index;
                        epi_block->end_inst = blk->end_inst;
                        epi_block->cond = blk->cond;
                        epi_block->end_class = blk->end_class;
                        epi_block->branch_true = blk->branch_true;
                        epi_block->branch_false = blk->branch_false;
                        epi_block->num_predecessors = 2;
                        blocks.insert_before(next_blk, *epi_block);

                        // Have divergence block always jump to epilogue block.
                        block->cond = IR::Condition::True;
                        block->branch_true = epi_block;
                        block->branch_false = nullptr;

                        // If the parent block fails to enter divergence block make it jump to
                        // epilogue too
                        blk->branch_false = epi_block;
                    } else {
                        // No epilogue block is needed since the divergence block
                        // also ends the parent block. Inherit the end condition.
                        auto& parent_blk = *blk;
                        ASSERT(blk->cond == IR::Condition::True && blk->branch_true);
                        block->cond = IR::Condition::True;
                        block->branch_true = blk->branch_true;
                        block->branch_false = nullptr;

                        // If the parent block didn't enter the divergence scope
                        // have it jump directly to the next one
                        blk->branch_false = blk->branch_true;
                        blk->branch_true->num_predecessors++;
                    }

                    // Shrink parent block to end right before curr_begin
                    // and make it jump to divergence block
                    --curr_begin;
                    blk->end = index_to_pc[curr_begin];
                    blk->end_index = curr_begin;
                    blk->end_inst = inst_list[curr_begin];
                    blk->cond = IR::Condition::Execnz;
                    blk->end_class = EndClass::Branch;
                    blk->branch_true = block;
                    // The remaining instructions are visited as part of the new blocks.
                    break;
                }
                // Reset scope begin.
                curr_begin = -1;
            }
            // Mark a potential start of an exec scope.
            if (is_open) {
                curr_begin = index;
            }
            tracker.Advance(inst);
        }
    }
}

void CFG::EmitBlocks() {
    for (auto it = labels.cbegin(); it != labels.cend(); ++it) {
        const Label start = *it;
        const auto next_it = std::next(it);
        const bool is_last = (next_it == labels.cend());
        if (is_last) {
            // Last label is special.
            return;
        }
        // The end label is the start instruction of next block.
        // The end instruction of this block is the previous one.
        const Label end = *next_it;
        const size_t end_index = GetIndex(end) - 1;
        const auto& end_inst = inst_list[end_index];

        // Insert block between the labels using the last instruction
        // as an indicator for branching type.
        Block* block = block_pool.Create();
        block->begin = start;
        block->end = end;
        block->begin_index = GetIndex(start);
        block->end_index = end_index;
        block->end_inst = end_inst;
        block->cond = MakeCondition(end_inst);
        blocks.insert(*block);
    }
}

void CFG::LinkBlocks() {
    const auto get_block = [this](u32 address) {
        auto it = blocks.find(address, Compare{});
        ASSERT_MSG(it != blocks.cend() && it->begin == address);
        return &*it;
    };

    for (auto it = blocks.begin(); it != blocks.end(); it++) {
        auto& block = *it;
        const auto end_inst{block.end_inst};

        // If the block doesn't end with a branch we simply
        // need to link with the next block.
        if (!end_inst.IsTerminateInstruction()) {
            auto* next_block = get_block(block.end);
            block.cond = IR::Condition::True;
            block.branch_true = next_block;
            block.end_class = EndClass::Branch;
            next_block->num_predecessors++;
            continue;
        }

        // Find the branch targets from the instruction and link the blocks.
        // Note: Block end address is one instruction after end_inst.
        const u32 branch_pc = block.end - end_inst.length;
        u32 target_pc = 0;
        if (end_inst.opcode == Opcode::S_SETPC_B64) {
            auto tgt = ResolveSetPcTarget(inst_list, block.end_index, index_to_pc);
            ASSERT_MSG(tgt,
                       "S_SETPC_B64 without a resolvable offset at PC {:#x} (Index {}): Involved "
                       "instructions not recognized or invalid pattern",
                       branch_pc, block.end_index);
            target_pc = *tgt;
        } else {
            target_pc = end_inst.BranchTarget(branch_pc);
        }

        if (end_inst.IsUnconditionalBranch()) {
            auto* target_block = get_block(target_pc);
            block.branch_true = target_block;
            block.end_class = EndClass::Branch;
            target_block->num_predecessors++;
        } else if (end_inst.IsConditionalBranch()) {
            auto* end_block = get_block(block.end);
            block.end_class = EndClass::Branch;
            if (target_pc != block.end) {
                auto* target_block = get_block(target_pc);
                block.branch_true = target_block;
                block.branch_false = end_block;
                target_block->num_predecessors++;
            } else {
                block.branch_true = end_block;
                block.cond = IR::Condition::True;
            }
            end_block->num_predecessors++;
        } else if (end_inst.opcode == Opcode::S_ENDPGM) {
            block.end_class = EndClass::Exit;
        } else {
            UNREACHABLE();
        }
    }
}

void CFG::RemoveUnreachableBlocks() {
    ASSERT_MSG(!blocks.empty(), "Program without an end");
    // Dead code can branch too: a block that only dead blocks lead to is as unreachable as they
    // are.
    std::unordered_set<const Block*> reached;
    std::vector<const Block*> worklist{&*blocks.begin()};
    while (!worklist.empty()) {
        const Block* const block = worklist.back();
        worklist.pop_back();
        if (!block || !reached.insert(block).second) {
            continue;
        }
        worklist.push_back(block->branch_true);
        worklist.push_back(block->branch_false);
    }
    for (auto it = blocks.begin(); it != blocks.end();) {
        if (reached.contains(&*it)) {
            it++;
            continue;
        }
        LOG_WARNING(Render_Recompiler, "Removing unreachable block begin={:#x}", it->begin);
        for (Block* const target : {it->branch_true, it->branch_false}) {
            if (target) {
                target->num_predecessors--;
            }
        }
        it = blocks.erase(it);
    }
}

std::string CFG::Dot() const {
    int node_uid{0};

    const auto name_of = [](const Block& block) { return fmt::format("\"{:#x}\"", block.begin); };

    std::string dot{"digraph shader {\n"};
    dot += fmt::format("\tsubgraph cluster_{} {{\n", 0);
    dot += fmt::format("\t\tnode [style=filled];\n");
    for (const Block& block : blocks) {
        const std::string name{name_of(block)};
        const auto add_branch = [&](Block* branch, bool add_label) {
            dot += fmt::format("\t\t{}->{}", name, name_of(*branch));
            if (add_label && block.cond != IR::Condition::True &&
                block.cond != IR::Condition::False) {
                dot += fmt::format(" [label=\"{}\"]", block.cond);
            }
            dot += '\n';
        };
        dot += fmt::format("\t\t{};\n", name);
        switch (block.end_class) {
        case EndClass::Branch:
            if (block.cond != IR::Condition::False) {
                add_branch(block.branch_true, true);
            }
            if (block.cond != IR::Condition::True) {
                add_branch(block.branch_false, false);
            }
            break;
        case EndClass::Exit:
            dot += fmt::format("\t\t{}->N{};\n", name, node_uid);
            dot +=
                fmt::format("\t\tN{} [label=\"Exit\"][shape=square][style=stripped];\n", node_uid);
            ++node_uid;
            break;
        }
    }
    dot += "\t\tlabel = \"main\";\n\t}\n";
    if (blocks.empty()) {
        dot += "Start;\n";
    } else {
        dot += fmt::format("\tStart -> {};\n", name_of(*blocks.begin()));
    }
    dot += fmt::format("\tStart [shape=diamond];\n");
    dot += "}\n";
    return dot;
}

} // namespace Shader::Gcn
