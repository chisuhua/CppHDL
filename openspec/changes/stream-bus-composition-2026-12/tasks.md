# Tasks: 通用 stream 路由引擎（一期 Lite + Full）+ 5 条 MODIFIED delta

> **立项**：2026-12-07 · 母 improvement = `.rddf/improvements/stream-bus-composition-2026-12.md`
> **架构依据**：`docs/adr/ADR-087-stream-bus-composition.md`（Accepted）
> **配套 change**：`stream-bus-composition-purpose-2026-12`（Purpose 专用 · skip_specs:true）
> **验证判据**：本 change 的 AC = 母 improvement §3 的 V1a–V21 + 前置门 + 规范面

## 0. 开工前（闸门）

- [ ] T0.1 **架构悬案（已裁定）**：V13 读侧轮转的规范载体 **已由 ADR-087 rev.2 D8 定为第 4 条 MODIFIED**
      （读侧半句改为「事务完成拍握手」，写侧保持原文，+ 新增 1 个读侧判别 Scenario）；
      **rev.3 追加第 5 条 MODIFIED**（改 `:364`「同一 slave MUST 串行」· 消解 `:136` 第 3 点与 `:369` 的冲突）。
      逐字 delta + 机械断言见 `docs/architecture/2026-12-08-adr-087-rev2-d8-delta-handoff.md`。
- [ ] T0.2 核对本 change 的 `.openspec.yaml` **不带** `skip_specs`（MODIFIED 才会合并）；
      change B 的 `.openspec.yaml` 带 `skip_specs: true`。
- [ ] T0.3 核对 **5 条** MODIFIED 标题与主 spec `openspec/specs/axi-interconnect-routing/spec.md` **逐字一致**
      （运行 `bash scripts/verify_openspec_delta.sh` ⇒ R3 通过），并跑下列机械断言
      （R3 只比标题存在性、`validate` 只保护 Scenario ⇒ 编号点/写侧半句/兄弟条款的漏失由下列断言兜）。
      ⚠️ **rev.3 订正（oracle H1）**：rev.2 此处的 `diff` **不是断言** —— 两侧必然不同 ⇒ 退出码恒 1 ⇒
      "期望输出 = 仅读侧半句"只能靠**人眼** ⇒ ⇒ rev.3 改为**退出码驱动**（删除行数 + 逐字匹配）：

      ```bash
      D=openspec/changes/stream-bus-composition-2026-12/specs/axi-interconnect-routing/spec.md
      M=openspec/specs/axi-interconnect-routing/spec.md
      block_of() { awk -v h="$2" 'index($0,h)==1{f=1} f' "$1" \
                   | awk 'NR>1 && /^### Requirement: /{exit} {print}'; }
      H_ARB='### Requirement: AXI 互连层 MUST 为写通道与读通道提供独立的仲裁器'
      H_SER='### Requirement: 同一 slave MUST 串行（写与读各自一套）'
      H_ROT='### Requirement: 仲裁 MUST 每方向独立轮转且未获授权的请求 MUST 保持'
      fail() { echo "FAIL: $*" >&2; exit 1; }

      # ① 段结构：MUST 只有 MODIFIED 段（禁 ADDED）；MUST 5 条 Requirement
      grep -q '^## ADDED Requirements' "$D" && fail "出现 ## ADDED Requirements"
      test "$(grep -c '^### Requirement:' "$D")" = 5 || fail "Requirement 条数 != 5"
      for t in "$H_ARB" "$H_SER" "$H_ROT" \
               '### Requirement: AXI 互连层 MUST 锁存路由目标' \
               '### Requirement: AXI4-Lite 互联的端口面 MUST 是 19 根 Lite 通道'; do
        grep -qxF -e "$t" "$D" || fail "缺少标题: $t"
      done

      # ② 第 4 条：删除行 MUST 恰好 1 行，且逐字 == 原读侧半句
      d=$(diff <(block_of "$M" "$H_ARB") <(block_of "$D" "$H_ARB") || true)
      test "$(printf '%s\n' "$d" | grep -c '^<')" = 1 || fail "第4条：删除行数 != 1"
      printf '%s\n' "$d" | grep '^<' | grep -qxF -e '<    读侧 = **当前 grant 指向的**那个 slave 的 `rvalid && rready`。' \
        || fail "第4条：被删除的行不是原读侧半句"

      # ③ 第 4 条：写侧半句 + 编号点 1/2/3/5 MUST 逐字在块内（编号点压缩 / 写侧被改 ⇒ 必红）
      grep -qxF -e '   写侧 = **当前 grant 指向的**那个 slave 的 `bvalid && bready`；' "$D" || fail "第4条：写侧半句缺失或被改"
      grep -qxF -e '1. AW 通道与 AR 通道 MUST 各有一套独立的 round-robin 仲裁器。' "$D" || fail "第4条：编号点1 缺失"
      grep -qxF -e '2. 仲裁请求 MUST 取自**该通道自己的 valid 信号**' "$D" || fail "第4条：编号点2 缺失"
      grep -qxF -e '3. **仲裁 MUST NOT 出现「所有 grant 恒为 0」的饿死状态**：' "$D" || fail "第4条：编号点3 缺失"
      grep -qxF -e '5. **在途事务的 master MUST 保持授权**，直到其事务完成。' "$D" || fail "第4条：编号点5 缺失"

      # ④ 兄弟条款：删除行 MUST 恰好 1 行，且逐字 == 被替换的那条 bullet
      ds=$(diff <(block_of "$M" "$H_ROT") <(block_of "$D" "$H_ROT") || true)
      test "$(printf '%s\n' "$ds" | grep -c '^<')" = 1 || fail "兄弟条款：删除行数 != 1"
      printf '%s\n' "$ds" | grep '^<' | grep -qxF -e '< - 指针 MUST **只在握手后**推进（MUST NOT 每拍自转）。' \
        || fail "兄弟条款：被删除的行不是那条待收紧 bullet"
      grep -qxF -e '- 指针 MUST 只在该方向**事务完成**后推进（完成判据见「AXI 互连层 MUST 为写通道与读通道提供独立的仲裁器」第 4 点）；' "$D" \
        || fail "兄弟条款：收紧后的 bullet 缺失"

      # ⑤ 第 5 条：原 3 bullet MUST 逐字保留（删除行 MUST 为 0）
      d5=$(diff <(block_of "$M" "$H_SER") <(block_of "$D" "$H_SER") || true)
      test "$(printf '%s\n' "$d5" | grep -c '^<')" = 0 || fail "第5条：原内容被删"
      grep -qxF -e '- 某个 slave 已有在途写时，同方向的**另一笔**请求 MUST 不被接受：' "$D" || fail "第5条：原 bullet1 缺失"
      grep -qxF -e '- 读方向同型，且读写各自独立（一读一写到同一 slave 可并存）。' "$D" || fail "第5条：原 bullet2 缺失"
      grep -qxF -e '- 该限制 MUST 只影响**同一 slave**；不同 slave 的并发事务 MUST NOT 被阻塞。' "$D" || fail "第5条：原 bullet3 缺失"

      echo "PASS: 5 条 MODIFIED 结构 + 第4条/兄弟条款/第5条 的 diff 断言全绿"
      ```

      ⚠️ **判别力自证（已实测 · 2026-12-08）**：该断言对 4 类变异**全部报红** ⇒ 还原后复绿 ——
      ① 编号点 3 被压缩 ② 写侧半句被改写 ③ 兄弟条款的收紧 bullet 漏改 ④ 第 5 条的原 bullet 被删。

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
- [ ] T4.4 5 条 MODIFIED delta 合入本 change 的 `specs/`。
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
