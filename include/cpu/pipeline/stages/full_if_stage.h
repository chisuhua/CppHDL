/**
 * @file full_if_stage.h
 * @brief RISC-V **full 线**取指级（`FullIfStage`）—— 总线化取指的真反压 fork
 *
 * **为什么 fork**（ADR-079 D1 / ADR-078 D14）：
 *   共享 `IfStage`（`stages/if_stage.h`）的前提是「imem = 1 拍 `sread` + `instr_ready` 恒 1」
 *   ⇒ ⇒ `instr_ready` 不参与 `pc_update_en` / `if_id_update_en`
 *   ⇒ ⇒ 拉低它 = **PC 继续前进 + 指令被丢**（不是停顿）。
 *   full 线接 I-L1（miss 要 4 beat burst）⇒ 必须有**真反压**
 *   ⇒ ⇒ 共享件一字不改（AC-1 零 diff）⇒ 只能 fork（复制，ADR-079 §13 P0-1 实测结论）。
 *
 * **与共享件的唯一语义差**（design.md §4.3 的五个站点，`// [full-fetch]` 标记锚定）：
 *   ① `if_id_update_en` **+ `fetch_stall`**
 *   ② `skid_valid` 清零 **不变**（排空后清零是正常语义）
 *   ③ `skid_fill_en` 换成**完整合取**（design.md §4.4）
 *   ④ `if_id_valid_reg` 内层 kill 集 **+ `(fetch_stall & !hazard_stall)`**（**条件式** kill）
 *   ⑤ `pc_update_en` **+ `fetch_stall`**（与 `stall` 同权；redirect 仍压过）
 *   另加：`ready_d1` / `stall_d1` 两个 1 拍延迟寄存器（与 `fetch_pc_reg` 同住，不新增端口）。
 *
 * **端口面与共享 `IfStage` 逐字一致**（`instr_ready` 在 full 线的语义 = I-L1 的
 * 「该请求已被接受」，`data` = `ready` + 1 —— ADR-080 D3）⇒ ⇒ 无新增端口。
 *
 * ⚠️ C++ 类名 MUST ≠ `IfStage`（ODR）。层次化产物里的模块类型名仍写回 `"IfStage"`
 * （`ch_layer` 的第二参数）—— capability `rtl-hierarchical-output` 的 module 面要求
 * 「8 个 module 且含 `IfStage`」，而**模块类型名不是契约**（ADR-077 D2）。
 */

#pragma once

#include "ch.hpp"
#include "cpu/riscv/rv32i_mem_map.h"
#include "component.h"
// ⚠️ **include 路径 MUST 是 `include/` 相对的**（2026-11-03 修「头文件自包含」）
//    —— `rv32i_tcm.h` 在**上一级**目录（`include/cpu/pipeline/`）⇒ ⇒
//    写 `"rv32i_tcm.h"` 只能靠「`-I include/cpu/pipeline`」才找得到
//    ⇒ ⇒ **单独 include 本头会编译失败**（违反根 AGENTS.md 的
//    「Headers self-contained」）⇒ ⇒ 改成 `include/` 相对路径。
#include "cpu/pipeline/rv32i_tcm.h"

namespace riscv {

using namespace ch::core;

/**
 * @brief full 线 IF 级（取指级 · 真反压）
 *
 * 从 I-L1 取指令（`ready` 可拉低 = 真停顿），并传递给 ID 级
 */
class FullIfStage : public ch::Component {
public:
    __io(
        // 控制信号
        ch_in<ch_bool>      stall;          // 流水线停顿
        ch_in<ch_bool>      flush;          // 冲刷流水线 (分支预测错误)
        ch_in<ch_bool>      rst;            // 复位
        
        // 分支控制
        ch_in<ch_uint<32>>  branch_target;  // 分支目标地址
        ch_in<ch_bool>      branch_valid;   // 分支有效
        
        // 输出到 ID 级
        ch_out<ch_uint<32>> pc;             // 当前 PC
        ch_out<ch_uint<32>> instruction;    // 取出的指令
        ch_out<ch_bool>     valid;          // 有效信号
        
        // 指令存储器接口
        ch_out<ch_uint<32>> instr_addr;     // 指令地址输出
        ch_in<ch_uint<32>>  instr_data;     // 指令数据输入
        ch_in<ch_bool>      instr_ready;    // 指令存储器就绪
        // ⚠️ **陷阱重定向**（2026-11-26 · P6-3 · change `rv32i-trap-entry-2026-11`）
        //    ⇒ ⇒ 架构依据 = `docs/adr/ADR-048-rv32i-fetch-skid-buffer.md` **§8**
        //        （dated addendum v1.1 · **DA1 / DA2 / DA3 / DA4**）
        //    ⇒ ⇒ **追加在端口组的最后** ⇒ ⇒ 既有端口的**编号不位移**（C1 同款纪律）
        ch_in<ch_uint<32>>  trap_target;    // 陷阱目标 PC（= mtvec 基址 · P6-5 后含 mepc）
        ch_in<ch_bool>      trap_flush;     // 陷阱重定向有效（**kill 域仅 IF/ID**）
    )
    
    FullIfStage(ch::Component* parent = nullptr, const std::string& name = "if_stage")
        : ch::Component(parent, name) {}
    
    void create_ports() override {
        new (io_storage_) io_type;
    }
    
    void describe() override {
        // ========================================================================
        // PC 寄存器 (32 位)
        // PC 寄存器存储当前指令地址
        // 复位值: I-TCM 基地址（riscv-tests 入口点）
        // ⚠️ **2026-11-14 · L1**：改为**派生**自 `rv32i_mem_map.h` 的
        //    `riscv::kPcReset`（= `kItcm.base`）⇒ ⇒ **消掉第二个字面量**
        //    ⇒ ⇒ **值不变**（仍是 0x80000000）⇒ ⇒ **既有期望值零漂移** ✓
        ch_reg<ch_uint<32>> pc_reg(ch_uint<32>(riscv::kPcReset), "pc_reg");
        
        // ========================================================================
        // PC 更新逻辑
        // ========================================================================
        // 计算 PC+4 (RISC-V 指令固定 4 字节)
        auto pc_plus_4 = pc_reg + ch_uint<32>(4_d);
        
        // 选择下一个 PC 值：
        // - 分支有效时：使用分支目标地址
        // - 正常情况：使用 PC+4
        // ⚠️ **PC 选择器 = 三路**（ADR-048 §8 DA1）：**trap > branch > PC+4**
        //    ⇒ ⇒ 「flush 唯一来源」被取代为「**来源互斥 + 优先级写死**」
        //    ⇒ ⇒ ⚠️ `trap` 这一路的**目标**由**父层** mux 好（trap / mret 内部 mux
        //        归 P6-5 ⇒ 本项 `mret_valid` 恒 0）⇒ ⇒ 本组件只接受**一个**陷阱输入
        ch_uint<32> next_pc_target = select(
            io().trap_flush,
            io().trap_target,
            select(
                io().branch_valid,
                io().branch_target,
                pc_plus_4
            )
        );
        
        // PC 更新使能信号：
        // - 不复位 且 不 stall 时更新（**flush 不在此列** —— 见下方说明）
        //
        // ⚠️⚠️⚠️ **2026-11-26 · P6-3 · ADR-048 §8（dated addendum v1.1 · DA1/DA2）**
        //    —— **本注释块已被修订**（「flush 唯一来源」这条**实现层不变量被取代**）：
        //
        //    **旧不变量（已作废）**：`flush` 的**唯一**来源是
        //    `hazard.io().flush = ex_branch & ex_branch_taken` ⇒ ⇒ `pc_update_en`
        //    「不看 flush」（flush 为真时 `next_pc_target` 已经是重定向目标）。
        //
        //    **新不变量（现行）**：取指级 PC 重定向有**两类**来源 ——
        //    ① **控制流重定向**（taken 分支 / `JAL` / `JALR`）⇒ 由 `flush` 承载；
        //    ② **陷阱重定向**（trap / mret）⇒ 由 **`trap_flush`** 承载。
        //    ⇒ ⇒ 「来源唯一」被取代为「**同一拍至多一个重定向生效 + 优先级写死**」
        //    （`trap > branch > PC+4`）⇒ ⇒ **不变量更强**（显式优先级 vs 依赖
        //    「flush 只来自 EX 分支」的**隐式耦合前提**）。
        //    ⇒ ⇒ `pc_update_en` 的形态 MUST 是
        //    `!rst & !(stall & !(flush_redirect | trap_redirect))`
        //    （**任何确实发生的重定向都压过 stall** ⇒ ⇒ 否则 redirect 被丢掉）。
        //
        //    ⚠️ **既有组件级契约逐字不变**：`stall=1 ∧ flush=1 ∧ branch_valid=0`
        //    （既无 `flush_redirect` 也无 `trap_redirect`）⇒ ⇒ **PC 仍冻结**
        //    ⇒ ⇒ `tests/test_rv32i_pipeline_behavior.cpp` 的 Batch 4-a **MUST NOT**
        //    被破坏。
        //
        //    ⚠️ **判别力 MUST 落组件级**（ADR-048 **D9.4**）：流水线上两类重定向
        //    由「trap 触发 MUST 排除 `flush`」**互斥** ⇒ ⇒ 优先级在流水线级
        //    **不可观测** ⇒ ⇒ 组件级 MUST 覆盖「`trap_flush=1 ∧ branch_valid=1`」。
        //
        //    ⇒ ⇒ 架构依据 = `docs/adr/ADR-048-rv32i-fetch-skid-buffer.md` **§8**；
        //    ⇒ ⇒ 审稿报告 = `.rddf/reviews/ADR-048-pc-redirect-second-path-review-2026-11.md`。
        //
        // ⚠️⚠️ **flush 与 stall 现在 CAN 同拍**（2026-11-15 · ADR-071 审稿修正）：
        //    **第二个 stall 来源** = 「未知 opcode 冻结」
        //    （`rv32i_pipeline.h`：`stall = hazard.stall | illegal_active`）
        //    ⇒ ⇒ 旧的互斥论证（「flush 由 EX 产生 ⇒ 那拍 EX 不是 load ⇒
        //    load-use 不可能同拍」）**只覆盖 hazard.stall** ⇒ ⇒ 冻结 stall
        //    可与 flush 同拍 ⇒ ⇒ 原实现（`!rst & !stall`）会让 **stall 压过
        //    redirect** ⇒ ⇒ **重定向被丢掉**（实测轨迹：taken 分支的
        //    fall-through 槽放一条非法字 ⇒ flush 与冻结同拍 ⇒ PC 被冻住 ⇒
        //    redirect 丢失 ⇒ 下一拍 `valid=0` ⇒ **冻结只活 1 拍** ⇒ 非法字被
        //    静默跳过 ⇒ `illegal_reason` 回落到 0 ⇒ ⇒ **「跑飞零信号」被
        //    自己造出来** ⇒ ⇒ 结构性缺陷（两后端同构 ⇒ parity 必然失明））。
        //
        //    ⇒ ⇒ **优先级 = flush 优先**，但**仅当确有重定向**（`flush & branch_valid`）：
        //    ① **与 ID 级对齐**：`id_stage` 的 `idex_bubble = flush | stall`
        //       ⇒ flush 本来就优先造气泡（ID 级指令被 flush 杀掉）⇒ ⇒
        //       PC 也 MUST 跟随 flush ⇒ ⇒ 否则「ID 已被杀、PC 却不动」⇒
        //       ⇒ 指令流与 PC **失步**。
        //    ② **语义正确性**：flush 只来自 **EX 级**的分支/跳转 ⇒ ⇒ 同拍
        //       ID 级持有的是该分支的 **fall-through**（= **错误路径**）指令
        //       ⇒ ⇒ 「错误路径上的非法字」被 flush 杀掉是**正确**的
        //       （那本就不该被执行）⇒ ⇒ **不是**「放过非法指令」。
        //    ③ **冻结域不受影响**：**正确路径**上的非法字 **不可能**与 flush
        //       同拍（flush ⇒ ID 必在错误路径上）⇒ ⇒ ⇒ 冻结（PC 不前进 +
        //       ID/EX 气泡 ⇒ 永不退休）在**正确路径**上仍是**终态**。
        //    ④ **必须有重定向才让 flush 优先**（`flush & branch_valid`）：
        //       本仓 flush 的唯一来源 = `hazard.io().flush = ex_branch &
        //       ex_branch_taken`，而 `branch_valid` 接的正是同一个
        //       `ex_stage.io().branch_taken` ⇒ ⇒ **流水线内 flush ⇒
        //       `branch_valid` 恒为 1** ⇒ ⇒ ④ 在流水线内**恒等于 flush**。
        //       而「flush 但无重定向」（`branch_valid = 0`）在流水线内**不可达**
        //       ⇒ ⇒ 组件级场景（`tests/test_rv32i_pipeline_behavior.cpp` 的
        //       Batch 4-a：`stall=1 ∧ flush=1 ∧ branch_valid=0`）仍保持
        //       「PC 冻结」的旧契约 ⇒ ⇒ **不改动既有钉住的判据**。
        //
        //    ⚠️ **取指 skid buffer 不受该修正影响**（ADR-048）：skid 的
        //    填充条件已排除 `flush | flush_d1`，且在写 `skid_valid` 时被
        //    flush 清空 ⇒ 「flush ∥ skid 非空」在**本微架构**下不可达
        //    （ADR-048 D5；组件级负向对照见
        //    `tests/test_rv32i_pipeline_behavior.cpp`）。
        // ====================================================================
        // [full-fetch] 真反压的派生量（design.md §4.1）
        // ====================================================================
        // `fetch_stall` ≡ ¬ready（I-L1 当拍**未**接受请求）
        // `advance_d1` ≡ 上一拍有请求被接受且未被 hazard 冻结
        //              ⇒ 本拍到达的 `(instr_data, fetch_pc_reg)` 与上一拍请求**同源**
        // ⚠️ 两个延迟寄存器 MUST 与 `fetch_pc_reg` **同住本组件**（不新增 I-L1 端口）
        ch_reg<ch_bool> ready_d1(false, "full_ready_d1");
        ch_reg<ch_bool> stall_d1(false, "full_stall_d1");
        ready_d1->next = io().instr_ready;
        stall_d1->next = io().stall;

        auto hazard_stall = io().stall;              // 共享件的 `stall` = hazard / 冻结
        auto fetch_stall  = !io().instr_ready;       // full 线：真反压
        auto advance_d1   = ready_d1 & !stall_d1;

        auto flush_redirect = io().flush & io().branch_valid;
        // ⚠️ **陷阱重定向**（ADR-048 §8 DA2）：`trap_redirect ≡ trap_flush`
        //    ⇒ ⇒ **任何确实发生的重定向都压过 stall**（否则 redirect 被丢掉 ⇒
        //        ⇒ 陷阱目标永远去不了）
        //    ⚠️ **既有组件级契约逐字不变**：`stall=1 ∧ flush=1 ∧ branch_valid=0`
        //        （既无 flush_redirect 也无 trap_redirect）⇒ ⇒ **PC 仍冻结**
        auto trap_redirect = io().trap_flush;
        // [full-fetch] 站点 ⑤（design.md §4.3）：`fetch_stall` 与 `stall` **同权**
        //   （共享件里 `instr_ready` 不参与 PC 更新 ⇒ 不补 = 丢指令而不是停顿）
        //   ⚠️ redirect 仍压过两者（`!(...)` 保留）
        auto pc_update_en = select(
            io().rst,
            ch_bool(false),
            select((io().stall | fetch_stall) & !(flush_redirect | trap_redirect),
                   ch_bool(false),
                   ch_bool(true))
        );
        
        // ⚠️ 历史注释「flush 时 PC 重置为 0 (简化处理，实际应该是分支目标)」是一个
        //    **占位实现**，它让每一次 flush 都把 PC 打回 0 ⇒ 程序每几拍就从头重启
        //    （SoC 级实测：41 条固件 200 拍只退休 18 条，`perf_branch_mispredict`
        //    与重启次数同步增长）。flush 的唯一来源是 `hazard.io().flush =
        //    is_branch & branch_taken`（`hazard_unit.h`），而 `branch_valid` 接的
        //    正是同一个 `ex_stage.branch_taken` ⇒ flush 时 `next_pc_target`
        //    已经是分支目标 ⇒ **不需要**任何 flush 覆盖。
        //
        // PC 寄存器更新
        pc_reg->next = select(
            pc_update_en,
            next_pc_target,
            pc_reg
        );
        
        // ========================================================================
        // 指令存储器接口
        // ========================================================================
        // 输出当前 PC 作为指令地址
        io().instr_addr = pc_reg;
        
        // 从指令存储器读取的指令 (组合逻辑)
        ch_uint<32> fetched_instr(0_d, "fetched_instr");
        fetched_instr = io().instr_data;
        
        // ========================================================================
        // 流水线寄存器 (IF 级到 ID 级的输出)
        // ========================================================================
        // IF/ID 流水线寄存器
        ch_reg<ch_uint<32>> if_id_pc_reg(0_d, "if_id_pc");
        ch_reg<ch_uint<32>> if_id_instr_reg(0_d, "if_id_instr");
        ch_reg<ch_bool>     if_id_valid_reg(false, "if_id_valid");

        // ⚠️⚠️ **flush MUST 多杀一拍**（2026-10-25，第 16 轮 critic BLOCKER B1）：
        //    imem 是 **1-cycle `sread`** ⇒ flush 那一拍（T）`pc_reg` 已经指向
        //    「分支 + 12 字节」处 ⇒ **该地址在 T 拍已经提交给 imem** ⇒
        //    T+1 拍数据才返回。
        //    ⇒ 只在 T 拍门控 IF/ID 装载**不够**：T+1 拍那条「错误路径」的
        //      指令会**正常锁存进 IF/ID** ⇒ 它被执行了（且在分支目标**之前**，
        //      顺序也乱）。
        //    ⇒ 用 `flush_d1`（flush 延迟一拍）把 T+1 拍的 IF/ID 装载**也**门掉。
        //    ⚠️ 代价：分支目标的指令要到 T+2 才进 ID ⇒ 冲刷气泡多 1 拍。
        ch_reg<ch_bool>     flush_d1(false, "flush_d1");
        // ⚠️ **陷阱重定向也 MUST 多杀一拍**（ADR-048 §8 DA3 · 与 `flush_d1` **逐字同构**）
        //    ⇒ ⇒ 理由同 `flush_d1`：imem 是 **1 拍 `sread`** ⇒ ⇒ 只杀一拍会让
        //    **在途**指令正常进 ID
        ch_reg<ch_bool>     trap_flush_d1(false, "trap_flush_d1");

        // ⚠️ **pc 必须与指令同拍进 ID**（实测缺陷，见下）
        //
        // imem 是 **1-cycle `sread`**（ADR-041 强制：RV32I imem MUST sread）。
        // 时序：周期 T 提交地址 word W_T ⇒ 周期 T+1 `instr_data` = word W_T
        //       ⇒ 周期 T+2 `if_id_instr_reg` 装 word W_T。
        // 而 `pc_reg` 已在 T→T+1 边沿前进 ⇒ 直接锁存 `pc_reg` 会让
        // `if_id_pc_reg`(T+2) = pc_reg(T+1) = **word W_{T+1}** ⇒ 比它译码的
        // 指令**晚一个字**（实测：ID 解码 word T-1 而 dbg_id_pc 是 word T）。
        // ⇒ 分支目标 `pc + imm` 会算在错误的 pc 上（差 4 字节）。
        //
        // ⇒ pc 必须与指令**同样延迟一拍**：这里加一个 `fetch_pc_reg` 把 pc
        //    推迟一拍，再由 IF/ID 寄存器锁存它。
        ch_reg<ch_uint<32>> fetch_pc_reg(0_d, "fetch_pc");
        
        // flush 延迟一拍（见 `flush_d1` 的说明）
        flush_d1->next = io().flush;
        // 陷阱重定向同样延迟一拍（见 `trap_flush_d1` 的说明）
        trap_flush_d1->next = io().trap_flush;

        // IF/ID 寄存器更新使能：
        // - 指令存储器就绪
        // - 不复位
        // - 不 stall
        // - 不 flush（**也不在 flush 的下一拍** —— 见 `flush_d1`）
        // [full-fetch] 站点 ①（design.md §4.3）：**+ `fetch_stall`**
        //   真反压期间不得装载流上指令（现状落点是 skid，见站点 ③）
        // ⚠️⚠️ **C2 批（core 装配）实测补充：**MUST 再 **+ `!ready_d1`**：
        //    I-L1（ε 形态）的契约是 `data` = `ready` + 1（ADR-080 D3）⇒ ⇒
        //    `ready` **上升沿那一拍** `instr_data` 仍是**上一条 line 的陈旧值**
        //    （fill_complete 那拍 `hit_r` 被屏蔽、`miss_data_r` 要到下一拍才有效）。
        //    ⇒ 若在上升沿也装载 ⇒ 把**陈旧指令**塞进 IF/ID ⇒ 实测：取到 `0x0000_0000`
        //    ⇒ 解码成未知 opcode ⇒ 伪 trap ⇒ PC 跑飞（core 端到端 smoke 抓到的）。
        //    ⇒ 而 `ready_d1` 恰是「上一拍请求被接受 ⇒ 本拍 data 与它同源」的判据。
        //    ⚠️ 与站点 ③ 的 `advance_d1` **不同**：后者还含 `!stall_d1`（排除重复对），
        //    而**流上装载**在 hazard 释放那一拍 MUST 能装（`!stall_d1` 会多插一拍气泡）
        //    ⇒ ⇒ 这里只加 `!ready_d1`。
        auto if_id_update_en = select(
            io().rst,
            ch_bool(false),
            select(
                // ⚠️ **四个 kill 站点之 ①**（ADR-048 §8 DA3）：在途指令不得进 ID
                io().stall | fetch_stall | !ready_d1 |
                io().flush | flush_d1 |
                io().trap_flush | trap_flush_d1,
                ch_bool(false),
                ch_bool(true)
            )
        );
        
        // fetch_pc_reg：把 pc 推迟一拍（与 imem 的 1-cycle sread 对齐）
        fetch_pc_reg->next = pc_reg;

        // ========================================================================
        // 取指 skid buffer（1 级）—— ADR-048 D1/D2，change
        // `rv32i-fetch-skid-buffer-2026-10`
        // ========================================================================
        // 为什么需要它（缺陷 A）：imem 是 1-cycle `sread` ⇒ 停顿首拍
        // `fetched_instr` / `fetch_pc_reg` 恰好给出「**已到达但 IF/ID 装不进**」
        // 的那一对；而 `pc_reg` 已越过它 ⇒ 其地址**不会**再次提交
        // ⇒ 没有存放点就等于**永久丢弃**（实测：既有固件 word 22 / 45 从未进 ID）。
        //
        // 逐拍（停顿窗口 T..T+d-1，ID 持有消费者 A_c，`pc_reg` 冻结在 A_c+8）：
        //   T      : stall ⇒ **填充** skid ← (fetched_instr = mem[A_c+4], fetch_pc_reg = A_c+4)
        //   T+1..  : skid 已满 ⇒ 不再填充（流上是 A_c+8，pc 冻结 ⇒ 可重读）
        //   T+d    : stall 释放 ⇒ **排空** IF/ID ← skid（= A_c+4）；流上数据被丢弃
        //   T+d+1  : 正常流（A_c+8）⇒ 下一拍 A_c+12
        //   ⇒ 序列 A_c → **A_c+4** → A_c+8 ⇒ 无丢失、无重复
        //
        // ⚠️ **不做 PC 回退**（ADR-048 D3）：停顿已让 `pc_reg` 冻结 ⇒ 地址流自我
        //    重复 ⇒ 落在 PC 之后的在途数据**至多一条**（D4）⇒ 1 级足够。
        //    `PC ← skid_pc` 会把已排空的指令**再取一次**（制造双装）；
        //    `PC ← skid_pc + 4` 恒等于冻结的 `pc_reg`（空操作）。
        ch_reg<ch_uint<32>> skid_instr(0_d, "skid_instr");
        ch_reg<ch_uint<32>> skid_pc(0_d, "skid_pc");
        ch_reg<ch_bool>     skid_valid(false, "skid_valid");

        // [full-fetch] 排空条件 **MUST 独立表达**（design.md §4.3 末段）：
        //   MUST NOT 继承站点 ① 的 `!fetch_stall` —— 否则 `fetch_stall` 期间
        //   skid 永远排不空 ⇒ 滞留 ⇒ 与「在途至多一条」冲突。
        //   ⇒ 只排除 hazard stall 与 flush 域（与共享件的 `if_id_update_en` 同形，但不含 fetch_stall）。
        auto skid_drain_en = skid_valid & !io().stall & !io().rst &
                             !(io().flush | flush_d1 | io().trap_flush | trap_flush_d1);

        // [full-fetch] 站点 ③（design.md §4.4 的**完整合取**，缺一不可）：
        //   (hazard_stall ∨ fetch_stall)   ← 本拍 IF/ID 装不进
        //   ∧ advance_d1                   ← 到达的这一对是**新鲜的**
        //   ∧ ¬skid_valid
        //   ∧ ¬(flush ∨ flush_d1 ∨ trap_flush ∨ trap_flush_d1)
        //   ⚠️ 只写 `advance_d1` ⇒ 少了「本拍装不进」门 ⇒ 重复装载
        //   ⚠️ 保留共享件的 `io().stall` 单项 ⇒ `fetch_stall & !hazard_stall` 行
        //      `io().stall = 0` ⇒ 该行**永不成立**（miss 冻结窗首拍丢一条指令）
        auto skid_fill_en = select(
            io().rst,
            ch_bool(false),
            select(
                // ⚠️ **四个 kill 站点之 ③**（ADR-048 §8 DA3）：填充 MUST **排除**
                //    陷阱重定向（否则把「trap 重定向后的错误路径指令」存进 skid）
                (hazard_stall | fetch_stall) & advance_d1 & !skid_valid &
                    !(io().flush | flush_d1 | io().trap_flush | trap_flush_d1),
                ch_bool(true),
                ch_bool(false)
            )
        );

        skid_instr->next = select(skid_fill_en, fetched_instr, skid_instr);
        // ⚠️ `skid_pc` MUST 取 `fetch_pc_reg`（**不是** `pc_reg`，两者差 4 字节 ——
        //    ADR-048 D2.1）⇒ 否则 skid 里的指令与它的 pc 错开一个字，
        //    分支目标会算错（与 `flush_d1` 缺陷同型）。
        skid_pc->next = select(skid_fill_en, fetch_pc_reg, skid_pc);
        // 排空优先于填充且**同拍互斥**（排空要求 `!stall`、填充要求 `stall`）；
        // flush（含 `flush_d1`）与 `rst` 一律清空（防御性契约，见上）
        skid_valid->next = select(
            skid_fill_en,
            ch_bool(true),
            select(
                // ⚠️ **四个 kill 站点之 ②**（ADR-048 §8 DA3 · 扩展 D5 的防御性契约）
                skid_drain_en | io().flush | flush_d1 |
                io().trap_flush | trap_flush_d1 | io().rst,
                ch_bool(false),
                skid_valid
            )
        );

        // IF/ID 寄存器的取数源：`skid_valid ? skid : 流上`（pc 同理）
        auto if_id_instr_src = select(skid_valid, skid_instr, fetched_instr);
        auto if_id_pc_src    = select(skid_valid, skid_pc, fetch_pc_reg);

        // IF/ID 寄存器更新（pc 取**延迟一拍**的值，与指令同拍）
        // [full-fetch] **装载使能 = 正常装载 ∨ 排空**：
        //   排空发生在 `fetch_stall` 期间（`if_id_update_en = 0`）⇒ 若只用
        //   `if_id_update_en`，`valid` 会被置 1（外层直置）而 **pc / instruction 不装**
        //   ⇒ ⇒ 有效位与数据**错配**（A4-5 的判据就是抓这个）。
        //   ⚠️ 这也是 design.md §4.3「排空 MUST 与 IF/ID 的实际装载**同拍原子**」的实现。
        auto if_id_load_en = if_id_update_en | skid_drain_en;

        if_id_pc_reg->next = select(
            if_id_load_en,
            if_id_pc_src,
            if_id_pc_reg
        );
        
        if_id_instr_reg->next = select(
            if_id_load_en,
            if_id_instr_src,
            if_id_instr_reg
        );
        
        // 有效信号在 flush 时清零（**含 flush 的下一拍** —— 见 `flush_d1`）
        //
        // ⚠️ **`primed` 门控**（ADR-048 D6，change `rv32i-fetch-skid-buffer-2026-10`
        //    的 C2）：取指填充期的「同一条指令被装两次」（缺陷 B）。
        //
        // 机制（实测，ADR-048 §1.3.3）：`load_firmware` 的**加载拍**（每 word 一拍，
        // `ext_rst=1`）让 imem 的 **sync 读端口**在复位期就照常采样 —— 解释器
        // **无 reset 意识**，Verilog 的 reset 分支只对框架 `default_reset` 生效
        // 而 `ext_rst` 是 fabric 端口 ⇒ **两后端对称**地把 proxy 预填成 word 0。
        // ⇒ 复位撤除后的**第 0 拍**，IF/ID 就会装进 word 0（幻影），
        //    第 1 拍再装一次真取指的 word 0 ⇒ 同一指令进流水线**两次**。
        //
        // ⇒ 判据 MUST **内生于 IfStage**：`instr_ready` **恒为 1**
        //    （`rv32i_tcm.h:58`）⇒ 不能由它导出「已就绪」。
        //
        // ⚠️ 默认只门控 **`valid`**（ADR-048 D6 方案 1）：幻影装载的 `pc` / `instruction`
        //    仍会装入（其 `pc` = 0x80000000、指令 = word 0，与下一拍的真取指
        //    **逐字相同**）⇒ `dbg_id_pc` 观测序列**零变化**；只有 `valid = 0`
        //    ⇒ `idex_update_en = io().valid`（`id_stage.h:248`）⇒ 幻影不进 EX
        //    ⇒ **退休数 −1**，且消除「自依赖首条指令 + 前推 ⇒ 非幂等」的正确性地雷。
        ch_reg<ch_bool>     primed(false, "primed");

        // 复位后**首个非复位周期**结束即置 1 ⇒ 第 0 拍的幻影装载 `primed = 0`
        primed->next = select(io().rst, ch_bool(false), ch_bool(true));

        if_id_valid_reg->next = select(
            // [full-fetch] 排空拍 MUST **直接置 1**：外层取值是 `instr_ready`，
            //   而排空发生在 `fetch_stall` 期间（`ready = 0`）⇒ 走同一 select 会被
            //   写成 0 ⇒ **排空进来的指令被丢**（design.md §4.3 末段的「排空路径的 valid」）
            skid_drain_en,
            ch_bool(true),
            select(
                if_id_update_en & primed,
                io().instr_ready,
                select(
                    // ⚠️ `!primed` 也清零（不只是 flush）：复位后的首个周期
                    // MUST 是**气泡** —— 否则「`valid` 保持复位前的旧值 1」而
                    // `pc` / `instruction` 已装进幻影 ⇒ 有效位与数据**错配**。
                    // ⚠️ **四个 kill 站点之 ④**（ADR-048 §8 DA3 · **承重件**）：
                    //    本 select 是**两级**的 —— `if_id_update_en = 0` 时走 else 分支，
                    //    由**内层**条件决定「清零」还是「**保持**」⇒ ⇒ 漏掉本项
                    //    ⇒ ⇒ `valid` **永不清零** ⇒ ⇒ 触发指令留在 IF/ID ⇒ ⇒
                    //    trap **每拍重触发** ⇒ ⇒ **活锁**（`mtvec` 处的指令永不进 ID）
                    // [full-fetch] 站点 ④：**条件式** kill —— `fetch_stall & hazard_stall`
                    //   MUST **保持** `valid`（否则指令既未进 ID 又不再有效 ⇒ 永久丢失）
                    io().flush | flush_d1 | io().trap_flush | trap_flush_d1 | !primed |
                        (fetch_stall & !hazard_stall),
                    ch_bool(false),
                    if_id_valid_reg
                )
            )
        );
        
        // ========================================================================
        // 输出到 ID 级
        // ========================================================================
        io().pc = if_id_pc_reg;
        io().instruction = if_id_instr_reg;
        io().valid = if_id_valid_reg;
    }
};

} // namespace riscv
