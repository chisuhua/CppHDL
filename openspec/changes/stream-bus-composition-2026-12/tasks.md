# Tasks: 通用 stream 路由引擎（一期 Lite + Full）+ 4 条 MODIFIED delta

> **立项**：2026-12-07 · 母 improvement = `.rddf/improvements/stream-bus-composition-2026-12.md`
> **架构依据**：`docs/adr/ADR-087-stream-bus-composition.md`（Accepted）
> **配套 change**：`stream-bus-composition-purpose-2026-12`（Purpose 专用 · skip_specs:true）
> **验证判据**：本 change 的 AC = 母 improvement §3 的 V1a–V21 + 前置门 + 规范面

## 0. 开工前（闸门）

- [ ] T0.1 **架构悬案（已裁定）**：V13 读侧轮转的规范载体 **已由 ADR-087 rev.2 D8 定为第 4 条 MODIFIED**
      （读侧半句改为「事务完成拍握手」，写侧保持原文，+ 新增 1 个读侧判别 Scenario）。
      逐字 delta + 机械断言见 `docs/architecture/2026-12-08-adr-087-rev2-d8-delta-handoff.md`。
- [ ] T0.2 核对本 change 的 `.openspec.yaml` **不带** `skip_specs`（MODIFIED 才会合并）；
      change B 的 `.openspec.yaml` 带 `skip_specs: true`。
- [ ] T0.3 核对 **4 条** MODIFIED 标题与主 spec `openspec/specs/axi-interconnect-routing/spec.md` **逐字一致**
      （运行 `bash scripts/verify_openspec_delta.sh` ⇒ R3 通过），并跑下列机械断言
      （R3 只比标题存在性、`validate` 只保护 Scenario ⇒ 编号点/写侧半句的漏失由 body-diff 兜）：

      ```bash
      D=openspec/changes/stream-bus-composition-2026-12/specs/axi-interconnect-routing/spec.md
      test "$(grep -c '^### Requirement:' "$D")" = 4
      grep -qxF '### Requirement: AXI 互连层 MUST 为写通道与读通道提供独立的仲裁器' "$D"
      grep -qxF '### Requirement: AXI 互连层 MUST 锁存路由目标' "$D"
      grep -qxF '### Requirement: 仲裁 MUST 每方向独立轮转且未获授权的请求 MUST 保持' "$D"
      grep -qxF '### Requirement: AXI4-Lite 互联的端口面 MUST 是 19 根 Lite 通道' "$D"
      # body-diff：抽出「:136 那条 Requirement 的整块」（到下一个 ### Requirement 之前，不含该标题行）
      block_of() { awk '/^### Requirement: AXI 互连层 MUST 为写通道与读通道提供独立的仲裁器/{f=1} f' "$1" \
                   | awk 'NR>1 && /^### Requirement: /{exit} {print}'; }
      diff <(block_of openspec/specs/axi-interconnect-routing/spec.md) <(block_of "$D")
      ```

      ⚠️ `diff` 的**期望输出** = 仅读侧那半句改写 + 新增的 Scenario ⇒ 其它行 MUST 无差异。

## 1. P0 —— live-until-locked spike（机判 · 未过不得宣称 D2 成立）

- [ ] T1.1 可执行自检（显式 PASS/FAIL + 非 0 退码）：① 空闲态 0 拍等价（AW/AR 转发与 golden 同拍）；
      ② `valid && !ready` 窗口用 `grant_lat` 后从口 payload 逐拍不变；
      ③ `last_grant=0` 复位争用下「全程 live_grant」变异必红。
      观察协议写死（哪根端口 / 第几拍 / 期望值）。
- [ ] T1.2 spike 源码落 `docs/architecture/spikes/`（不进构建）。

## 2. P1 —— 文本护栏扩展（先于引入端口结构体到 product 面）

- [ ] T2.1 `scripts/verify_port_naming.sh`：扩展为 `prefix + ident` 可判形态（后缀 == 成员标识符）；
      `--self-test` 加 struct fixture；**存量棘轮条目逐条不变**（先统一 1432/1452 数字）。
- [ ] T2.2 `scripts/verify_input_port_additions.sh`：结构体形态下增量报告 MUST **非零**列出新增 `ch_in`
      与各实例化点（该脚本设计为「只列不判」⇒ 判据是"报告非零"而非"转红"）；`--self-test` 加 struct fixture。
- [ ] T2.3 `scripts/verify_input_port_required_registry.sh` / `scripts/verify_rst_n_wiring.sh`：registry/驱动维度投毒转红。
- [ ] T2.4 窗口重叠守卫 G1/G4/G5：新引擎/描述符头文本 MUST 含 `Map::windows`（G5 发现式扫描能扫到），
      并登记为窗口表消费者 + 每产品/引擎一条重叠 TU（G1/G4）。
- [ ] T2.5 P1 不变式改口径（`PORT-NAMING-GUIDE.md` / `include/core/AGENTS.md`）：端口名 = 实例前缀 + 成员名；
      `.verif` DSL 标识符 MUST 用端口名。

## 3. P2 —— 产物面前置门

- [ ] T3.1 spike 源码入库（N1：证据文档「4 spike 未入库」结论 MUST 同步撤回）。
- [ ] T3.2 73 位内部 payload（`DATA_WIDTH=64` 的 Full W）+ 端口结构体形态 DUT：
      先过 `--emit-rtl --hierarchical` + `scripts/verify_hierarchical_rtl.sh` R8′ + Verilator lint + 双后端。

## 4. P3 —— 通用引擎 + Full 描述符 + 薄 wrapper（Full）

- [ ] T4.1 通用引擎类模板（`include/axi4/` 新头）：5 平面 stream 组合 + 平面分述 route-lock 策略；
      **MUST NOT** 是 `Component`；窗口 `static_assert` 落**类作用域**。
- [ ] T4.2 端口结构体（master/slave 各一）+ 薄 wrapper `Component`（持有 `__io` + 描述符实例化）。
- [ ] T4.3 交付物清单**文件级枚举**且 **MUST NOT 含 Lite 实例**（顺序机械保证）。
- [ ] T4.4 4 条 MODIFIED delta 合入本 change 的 `specs/`。
- [ ] T4.5 V2 / V16 全绿（Full 多拍路由 + Full golden 等价）。

## 5. P4 —— Lite 回填（前置 = P3 的 V1a/V16 全绿）

- [ ] T5.1 Lite 描述符 + 薄 wrapper（Lite）+ Lite 打包 `last` 恒 1。
- [ ] T5.2 change B（`stream-bus-composition-purpose-2026-12`）归档后手工补 `## Purpose:12-16` 适用对象段。
- [ ] T5.3 V1a / V1b / V1b′ / V1b″ 全绿（Lite 逐拍等价 + 争用契约判据 + 轮转 + 反向）。

## 6. 收口

- [ ] T6.1 既有 3 个互连测试全绿 + 护栏基线零重写（V9）。
- [ ] T6.2 计数锚点按实测更新并写期望值：`CTEST_TOTAL` / `VERILATOR_E2E_TOTAL` /
      `DUAL_BACKEND_PARITY_TOTAL` / `DUAL_BACKEND_PARITY_PAIRS`（examples 下新增测试源才动 `EXAMPLES_TEST_SOURCES`）。
- [ ] T6.3 ADR-082 留可 grep 修订记录（第 4 个互连）。
- [ ] T6.4 头文件卫生：self-contained / ODR / 无 orphan header / 公开符号面登记（V21）。
