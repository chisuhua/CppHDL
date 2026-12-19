#pragma once
// include/ch-cpu/ch_data_unit.h —— stream 版访存单元（D 腿 A/DW/R）
// ADR-096 D4 / D7 R3/R5/R6：
//   · 外部 D 腿 = canonical ch_stream<PacketChannelPayload>（扁平端口）
//   · 请求/响应接口（MEM 级）：req_valid/req_ready 握手（一次性）+ rsp_valid 单拍
//   · 写：A + DW（opcode = mask==0xF ? PutFull : PutPartial）；读：A（Get）
//   · data_err = 寄存单拍脉冲 & rst_n；错误事务按「完成、数据无效」由 MEM 处理
//   · next_tag 上电初值 1、每腿独立、不随 rst_n 清零
#include "ch.hpp"
#include "component.h"
#include "core/bool.h"
#include "core/uint.h"
#include "core/operators.h"
#include "bundle/stream_bundle.h"
#include "ch-cpu/ch_cpu_ports.h"
#include "ch-cpu/ch_cpu_payloads.h"
#include "ch-cpu/ch_cpu_mem_map.h"
#include "ch-cpu/ch_cpu_pack.h"
#include <string>

namespace ch::ch_cpu {

using ch::core::ch_in;
using ch::core::ch_out;

using ch::core::ch_bool;
using ch::core::select;
using ch::core::get_bundle_width;
using ch::core::ch_reg;
using ch::core::ch_uint;

template <unsigned AW, unsigned IDW, unsigned DW, unsigned SW>
class ChDataUnit : public ch::Component {
    static_assert(SW == 4, "ch_cpu_core_sw4_violation: RV32I core / ChDataUnit require SW == 4");
    using PA = ChCpuAddrPayload<AW, IDW, SW>;
    using PDW = ChCpuDataPayload<DW, SW, IDW>;
    using PR = ChCpuRspPayload<DW, SW, IDW>;
    static_assert(DW == 32, "ch_cpu_core_sw4_violation: RV32I D leg requires DW == 32");

public:
    __io(
        ch_in<ch_bool> rst_n{"rst_n"};
        // MEM 级请求/响应
        ch_in<ch_bool> req_valid{"req_valid"};
        ch_out<ch_bool> req_ready{"req_ready"};
        ch_in<ch_bool> req_write{"req_write"};
        ch_in<ch_uint<32>> req_addr{"req_addr"};
        ch_in<ch_uint<32>> req_wdata{"req_wdata"};
        ch_in<ch_uint<4>> req_mask{"req_mask"};
        ch_out<ch_bool> rsp_valid{"rsp_valid"};
        ch_out<ch_uint<32>> rsp_rdata{"rsp_rdata"};
        ch_out<ch_bool> rsp_err{"rsp_err"};
        // 外部 D 腿
        StreamOutPorts<PA> a_out{"a_"};
        StreamOutPorts<PDW> dw_out{"dw_"};
        StreamInPorts<PR> r_in{"r_"};
        // 观测
        ch_out<ch_bool> data_err{"data_err"};
        ch_out<ch_bool> opcode_err{"opcode_err"};
    )

    ChDataUnit(ch::Component *parent = nullptr, const std::string &name = "ch_data_unit")
        : ch::Component(parent, name) {}
    void create_ports() override { new (io_storage_) io_type; }

    void describe() override {
        constexpr uint64_t kIDLE = 0, kSendA = 1, kSendDW = 2, kWaitR = 3;
        ch_reg<ch_uint<2>> st(ch_uint<2>(kIDLE), "st");
        ch_reg<ch_bool> is_write(false, "is_write");
        ch_reg<ch_uint<32>> addr(ch_uint<32>(0_d), "addr");
        ch_reg<ch_uint<32>> wdata(ch_uint<32>(0_d), "wdata");
        ch_reg<ch_uint<4>> mask(ch_uint<4>(0_d), "mask");
        ch_reg<ch_uint<IDW>> next_tag(ch_uint<IDW>(1_d), "next_tag");
        ch_reg<ch_uint<IDW>> inflight_tag(ch_uint<IDW>(0_d), "inflight_tag");
        ch_reg<ch_bool> rsp_valid_r(false, "rsp_valid_r");
        ch_reg<ch_uint<32>> rsp_data_r(ch_uint<32>(0_d), "rsp_data_r");
        ch_reg<ch_bool> rsp_err_r(false, "rsp_err_r");
        ch_reg<ch_bool> err_reg(false, "err_reg");

        const ch_bool rst_n = ch_bool(io().rst_n.impl());
        const ch_bool st_idle = st == ch_uint<2>(kIDLE);
        const ch_bool st_send_a = st == ch_uint<2>(kSendA);
        const ch_bool st_send_dw = st == ch_uint<2>(kSendDW);
        const ch_bool st_wait = st == ch_uint<2>(kWaitR);

        io().req_ready <<= st_idle;
        const ch_bool accept_req = st_idle & ch_bool(io().req_valid.impl());

        // 写 opcode：mask 全 1 ⇒ PutFull，否则 PutPartial（D2）
        const ch_bool full = mask == ch_uint<4>(0xF_h);
        const ch_uint<ch::interconnect::canonical::kOpcodeWidth> w_op =
            select(full, ch_uint<ch::interconnect::canonical::kOpcodeWidth>(static_cast<uint64_t>(kChCpuOpPutFull)),
                   ch_uint<ch::interconnect::canonical::kOpcodeWidth>(static_cast<uint64_t>(kChCpuOpPutPartial)));
        const ch_uint<ch::interconnect::canonical::kOpcodeWidth> a_op =
            select(is_write, w_op,
                   ch_uint<ch::interconnect::canonical::kOpcodeWidth>(static_cast<uint64_t>(kChCpuOpGet)));

        PA pa;
        pa.fields.addr = addr;
        pa.fields.size = ch_uint<ch::interconnect::canonical::kSizeWidth>(2_d);
        pa.fields.len = ch_uint<ch::interconnect::canonical::kLenWidth>(0_d);
        pa.fields.mask = select(is_write, mask, ch_uint<4>(0xF_h));
        pa.fields.tag = inflight_tag;
        pa.dst = ch_uint<kChCpuDstWidth>(0_d);
        pa.opcode = a_op;
        pa.last = ch_bool(true);
        io().a_out.payload <<= ch_cpu_pack(pa);
        io().a_out.valid <<= st_send_a;

        PDW pdw;
        pdw.fields.data = wdata;
        pdw.fields.mask = mask;
        pdw.fields.tag = inflight_tag;
        pdw.dst = ch_uint<kChCpuDstWidth>(0_d);
        pdw.opcode = w_op;
        pdw.last = ch_bool(true);
        io().dw_out.payload <<= ch_cpu_pack(pdw);
        io().dw_out.valid <<= st_send_dw;

        const ch_bool a_fire = st_send_a & ch_bool(io().a_out.ready.impl());
        const ch_bool dw_fire = st_send_dw & ch_bool(io().dw_out.ready.impl());

        io().r_in.ready <<= ch_bool(true);
        const auto r_bundle = ch_cpu_unpack<PR>(ch_uint<get_bundle_width<PR>()>(io().r_in.payload.impl()));
        const ch_bool r_valid = ch_bool(io().r_in.valid.impl());
        const ch_bool tag_match = r_bundle.fields.tag == inflight_tag;
        const ch_bool r_event = st_wait & r_valid & tag_match;
        const ch_bool r_bad = r_bundle.fields.bad |
            (r_bundle.fields.status != ch_uint<ch::interconnect::canonical::kRespWidth>(0_d));

        ch_uint<2> st_next = st;
        st_next = select(accept_req, ch_uint<2>(kSendA), st_next);
        st_next = select(a_fire, select(is_write, ch_uint<2>(kSendDW), ch_uint<2>(kWaitR)), st_next);
        st_next = select(dw_fire, ch_uint<2>(kWaitR), st_next);
        st_next = select(r_event, ch_uint<2>(kIDLE), st_next);
        st->next = select(!rst_n, ch_uint<2>(kIDLE), st_next);

        is_write->next = select(!rst_n, ch_bool(false),
                                select(accept_req, ch_bool(io().req_write.impl()), is_write));
        addr->next = select(!rst_n, ch_uint<32>(0_d),
                            select(accept_req, ch_uint<32>(io().req_addr.impl()), addr));
        wdata->next = select(!rst_n, ch_uint<32>(0_d),
                             select(accept_req, ch_uint<32>(io().req_wdata.impl()), wdata));
        mask->next = select(!rst_n, ch_uint<4>(0_d),
                            select(accept_req, ch_uint<4>(io().req_mask.impl()), mask));
        // 事务 tag：上电初值 1，不随 rst_n 清零（D4/R3）
        next_tag->next = select(accept_req, next_tag + ch_uint<IDW>(1_d), next_tag);
        inflight_tag->next = select(!rst_n, ch_uint<IDW>(0_d),
                                    select(accept_req, next_tag, inflight_tag));

        rsp_valid_r->next = select(!rst_n, ch_bool(false), r_event);
        err_reg->next = select(!rst_n, ch_bool(false), r_event & r_bad);
        rsp_data_r->next = select(!rst_n, ch_uint<32>(0_d),
                                  select(r_event, ch_uint<32>(r_bundle.fields.data.impl()), rsp_data_r));
        rsp_err_r->next = select(!rst_n, ch_bool(false),
                                 select(r_event, r_bad, rsp_err_r));

        io().rsp_valid <<= rsp_valid_r;
        io().rsp_rdata <<= rsp_data_r;
        io().rsp_err <<= rsp_err_r;
        io().data_err <<= err_reg & rst_n;
        io().opcode_err <<= ch_bool(false);
    }
};

} // namespace ch::ch_cpu
