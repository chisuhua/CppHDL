# Tasks: stream-bus-compose-full-soc-cutover-2026-12

> 判据 = improvement §3 AC1–AC6。硬前置（change A / mapped-fixes / compliance）均已归档。

## b1 —— EngineMS wrapper + 窗口表（预留 → ERR）

- [ ] b1.1 新增 full SoC 的 EngineMS 薄 wrapper（`__io` FullMasterPorts m0/m1 + FullSlavePorts s0/s1 + `rst_n`；
      `describe` 内 `EngineMS<2,S,…>::build(m,s,desc,rst_n)`）。
- [ ] b1.2 `FullSocInterconnectMap` 缩为 I/D-TCM 两窗口（预留 w2/w3 移出 ⇒ 未映射 ⇒ DECERR）；同步其编译期断言。
- [ ] b1.3 判据 AC2：`0xF000_0000`/`0xF001_0000`/MMIO/未映射 ⇒ AW/AR 接受 + DECERR（非挂死）；无真实 slave 见。

## b2 —— 接线 + 复位

- [ ] b2.1 core D-L1（m0，22 端口，无 B ⇒ bready tie 1）/ I-L1（m1）→ master 端口；I/D-TCM → slave 端口。
- [ ] b2.2 `rst_n <<= !ext_rst`（低有效，与 TCM slave 同窗口）。判据 AC4：复位后事务正常、无陈旧路由。

## b3 —— 产物面 / parity / 收口

- [ ] b3.1 判据 AC1：full SoC 顶层不再实例化 `AxiInterconnect4x4`（grep 为 0）、用 EngineMS。
- [ ] b3.2 判据 AC3/AC5：`tb_riscv_full_soc`（`--emit-rtl` / `--hierarchical`）生成 + Verilator lint + 跑通（checks 不降）；
      现有 full SoC 测试 + 双后端 parity 绿。
- [ ] b3.3 判据 AC6：计数锚点按实测更新并写期望值；`verify_openspec_delta`（skip_specs）/ docs-links / 产物面护栏全绿。
