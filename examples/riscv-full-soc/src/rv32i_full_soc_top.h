// examples/riscv-full-soc/src/rv32i_full_soc_top.h
//
// **full 产品线的 SoC 级顶层**（ADR-077 D1 两级顶层 · ADR-078 · change
// `rv32i-full-soc-assembly-2026-12` · C3 批）
//
// 两级顶层分工（ADR-077 D1）：
//   · **IP 级**（核复合体）= `examples/riscv-full/src/rv32i_full_core_top.h`
//     （`Rv32iFullPipeline` + I-L1 + 共口 mux + I/D-TCM）
//   · **SoC 级**（本文件）= 把核复合体与观测 IP 装配成 SoC 根
//
// ⚠️ **本文件 MUST NOT 复制任何微架构实现**（ADR-077 D1）⇒ 只做实例化 + 连线。
//
// ⚠️ **根端口面**（ADR-072 D1 / ADR-077 V1）= 框架 2（`default_clock` / `default_reset`）
//   + **根自有 7** = **9**：
//   `ext_rst` · `prog_we` / `prog_addr` / `prog_data`（固件装载后门 · ADR-077 D3）·
//   `store_count` / `writeback_count`（**根自有语义**的两个计数）· `line_id`（产品线身份）
//
// ⚠️ **空壳期已结束**（S4c-0 的 `line_ready` 已删）：`line_ready` 的语义是「空壳就绪」，
//   本批接入真核后它会是**假话** ⇒ ⇒ 删除（而不是保留一根恒 1 的死端口）。
//   ⚠️ 核的诊断面（`dbg_*` / `obs_*`，28 根）**不是**顶层端口 ⇒ ⇒ SoC 级观测只能靠
//   **根自有**的语义（两个计数）—— 与 mini 线同一纪律。
//
// ⚠️ **跨线复用 `SocTraceCounter`**（`examples/riscv-soc/src/soc_trace_counter.h`）：
//   它是**通用 SoC 观测基建**（不是微架构）⇒ ⇒ 用**相对路径**显式复用（**不加**
//   `-I examples/riscv-soc/src` ⇒ 不建立跨线 include 路径耦合）。
//   若将来出现**第二处**复用 ⇒ MUST 上移到 `include/chlib/`（不在本批）。

#pragma once

#include "ch.hpp"
#include "component.h"

#include <cstdint>
#include <string>
#include <vector>

// 核复合体住在 `examples/riscv-full/src/`（ADR-078 D14 的 fork 落点）
// ⇒ ⇒ CMake 侧以 target_include_directories 注入该目录（本文件不带 examples/ 前缀）。
#include "rv32i_full_core_top.h"
// 通用 SoC 观测基建（见文件头「跨线复用」）
#include "../../riscv-soc/src/soc_trace_counter.h"

namespace riscv_full_soc {

using namespace ch::core;

/// **产品线序号**（本线的稳定标识 · 根端口 `line_id` 的值）
///
/// ⚠️ `riscv-mini` 线 = 1 · `riscv-full` 线 = 2 ⇒ ⇒ 序号是**产品线身份**的一部分 ⇒ ⇒
/// 未来新增产品线时 MUST 取**未用过的**序号（不得复用）。
inline constexpr uint32_t kFullLineId = 2u;

/// **顶层端口数** = 框架 2（`default_clock` / `default_reset`）+ 根自有 **7** = **9**
///
/// ⚠️ 框架 2 **不在** `__io` 里（由框架提供）⇒ ⇒ 根端口面 = 框架 2 + 本类的 `__io`。
inline constexpr std::size_t kFullSocTopPorts = 9;

/// 根的**实例名**（≠ 产物 module 名 `top` —— 后者由发射入口配置决定）。
inline constexpr const char *kFullSocRootName = "top";

/// **full 产品线的 SoC 级顶层**（两级顶层的 SoC 层 · ADR-077 D1 形态）
class Rv32iFullSocTop : public ch::Component {
public:
    __io(
        /// 核自有复位（**高有效** · 与核顶层同极性）
        ch_in<ch_bool>      ext_rst{"ext_rst"};
        /// 固件装载后门（**字地址** · ADR-077 D3：长期保留）
        ch_in<ch_bool>      prog_we{"prog_we"};
        ch_in<ch_uint<32>>  prog_addr{"prog_addr"};
        ch_in<ch_uint<32>>  prog_data{"prog_data"};
        /// 根自有语义：store 提交事件计数（16 bit 饱和）
        ch_out<ch_uint<16>> store_count{"store_count"};
        /// 根自有语义：写回（退休且写寄存器）计数（16 bit 饱和）
        ch_out<ch_uint<16>> writeback_count{"writeback_count"};
        /// 产品线标识（常量 · 见 `kFullLineId`）
        ch_out<ch_uint<32>> line_id{"line_id"};
    )

    /// ⚠️ **固件初值透传**（路线 A · 与 mini 同型）：走构造参数 ⇒ 核复合体的
    ///    `ch_mem::init_data` ⇒ **零端口变更**；空（默认）⇒ 与无初值**逐字节等价**。
    explicit Rv32iFullSocTop(ch::Component *parent = nullptr,
                             const std::string &name = kFullSocRootName,
                             const std::vector<uint32_t> &itcm_init = {},
                             const std::vector<uint32_t> &dtcm_init = {})
        : ch::Component(parent, name),
          itcm_init_(itcm_init),
          dtcm_init_(dtcm_init) {}

    /// 初值字镜像（**空 = 无初值** ⇒ 零行为变化）
    std::vector<uint32_t> itcm_init_;
    std::vector<uint32_t> dtcm_init_;

    void create_ports() override { new (io_storage_) io_type; }

    void describe() override {
        // ── 两个成层 IP（实例处给模块类型名 ⇒ 层次化产物里可辨识）──
        // ⚠️ **初值透传**：`ch_layer<T, Args…>` 的 `Args…` MUST **显式**给出
        //    （类模板参数不对构造函数实参做推导）⇒ ⇒ 只写 `ch_layer<T>` = 零参。
        ch::ch_layer<riscv_full::Rv32iFullCoreTop, const std::vector<uint32_t> &,
                     const std::vector<uint32_t> &>
            core{"core", "Rv32iFullCoreTop", itcm_init_, dtcm_init_};
        ch::ch_layer<riscv_soc::SocTraceCounter> trace{"trace", "SocTraceCounter"};

        // ── 核自有输入 ──
        core.io().ext_rst   <<= io().ext_rst;
        core.io().prog_we   <<= io().prog_we;
        core.io().prog_addr <<= io().prog_addr;
        core.io().prog_data <<= io().prog_data;

        // ── 核的 AXI4-Lite 主口（C4 批新增的 8 根输入）**本批 tie 0** ──
        //   ⚠️ C5 批（装配）改为接 `AxiLiteCrossbar` 的 m0 面；本批 SoC 还没有互联
        //   ⇒ ⇒ 核级程序 MUST NOT 做 MMIO 访问（未接 ⇒ 读到 0 ⇒ 完成）⇒ ⇒ 不是死端口：
        //   这几根在 C5 当批就会被真实驱动（`tasks.md` C5 批的 T5.2）。
        core.io().axil_awready <<= ch_bool(false);
        core.io().axil_wready  <<= ch_bool(false);
        core.io().axil_bresp   <<= ch_uint<2>(0_d);
        core.io().axil_bvalid  <<= ch_bool(false);
        core.io().axil_arready <<= ch_bool(false);
        core.io().axil_rdata   <<= ch_uint<32>(0_d);
        core.io().axil_rresp   <<= ch_uint<2>(0_d);
        core.io().axil_rvalid  <<= ch_bool(false);

        // ── 根自有语义：两个计数（**不是** 后代信号直通）──
        // ⚠️ `obs_data_write_en` 是**单拍脉冲**（store 提交事件 ·
        //    `rv32i-commit-event-pulse-2026-11` 的口径）⇒ ⇒ 计数 == store 条数
        trace.io().store_event  <<= core.io().obs_data_write_en;
        trace.io().retire_event <<= core.io().dbg_wb_write_en;
        io().store_count     <<= trace.io().store_count;
        io().writeback_count <<= trace.io().writeback_count;

        // ── 产品线标识 ──
        io().line_id <<= ch_uint<32>(kFullLineId);
    }
};

} // namespace riscv_full_soc
