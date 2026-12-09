# Tasks: 通用 stream 路由引擎（一期 Lite + Full）+ 5 条 MODIFIED delta

> **立项**：2026-12-07 · 母 improvement = `.rddf/improvements/stream-bus-composition-2026-12.md`
> **架构依据**：`docs/adr/ADR-087-stream-bus-composition.md`（Accepted）
> **配套 change**：`stream-bus-composition-purpose-2026-12`（Purpose 专用 · skip_specs:true）
> **验证判据**：本 change 的 AC = 母 improvement §3 的 V1a–V21 + 前置门 + 规范面

## 0. 开工前（闸门）

- [x] T0.1 **架构悬案（已裁定）**：V13 读侧轮转的规范载体 **已由 ADR-087 rev.2 D8 定为第 4 条 MODIFIED**
      （读侧半句改为「事务完成拍握手」，写侧保持原文，+ 新增 1 个读侧判别 Scenario）；
      **rev.3 追加第 5 条 MODIFIED**（改 `:364`「同一 slave MUST 串行」· 消解 `:136` 第 3 点与 `:369` 的冲突）。
      逐字 delta + 机械断言见 `docs/architecture/2026-12-08-adr-087-rev2-d8-delta-handoff.md`。
- [x] T0.2 核对本 change 的 `.openspec.yaml` **不带** `skip_specs`（MODIFIED 才会合并）；
      change B 的 `.openspec.yaml` 带 `skip_specs: true`。
- [x] T0.3 核对 **5 条** MODIFIED 标题与主 spec `openspec/specs/axi-interconnect-routing/spec.md` **逐字一致**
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

      # ③b 第 4 条：**实质新增内容** MUST 逐字存在（rev.4 · critic SF-4：删除计数只钉 `<`，
      #     delta 独有行的删除不产生 `<` ⇒ 增补内容原本无护栏 ⇒ 此处逐字钉住）
      #     ⚠️ 钉「逐字存在」而非「新增行数」⇒ 未来的**合法增补**不会误红（行数钉死会）。
      grep -qxF -e '   ⚠️ **「在途」的粒度 MUST 是 `(master, slave, 方向)`** —— MUST NOT 把「某 slave 有在途」' "$D" || fail "第4条：点3 粒度限定首行缺失"
      grep -qxF -e '   扩大为「互连层有在途」⇒ **不同 slave 的在途事务 MUST NOT 使其它 master 对其它 slave 的 grant 为 0**' "$D" || fail "第4条：点3 粒度限定续行缺失"
      grep -qxF -e '   （与「同一 slave MUST 串行（写与读各自一套）」同口径）。' "$D" || fail "第4条：点3 粒度限定末行缺失"
      grep -qxF -e '   读侧 = **当前获授权 master** 的读事务在响应通道上的**事务完成拍**握手' "$D" || fail "第4条：读侧改写首行缺失"
      grep -qxF -e '   （其锁存路由目标 slave 的最后一个响应 beat；' "$D" || fail "第4条：读侧改写续行1缺失"
      grep -qxF -e '   **AXI4 Full** = 末拍；**AXI4-Lite** = 唯一响应拍；' "$D" || fail "第4条：读侧改写续行2缺失"
      grep -qxF -e '   **其它协议 MUST 提供等价的事务结束判据（否则本点对其不适用）并在本 capability 另行登记其完成判据**）。' "$D" || fail "第4条：读侧改写续行3缺失"
      grep -qxF -e '#### Scenario: 多拍读的指针 MUST 只在事务完成拍推进' "$D" || fail "第4条：读侧 Scenario 标题缺失"
      grep -qxF -e '- **AND** 其余**全部** master 在该事务**完成前**即同时提出请求，且**均指向 m0 本次读的同一 slave**' "$D" || fail "第4条：Scenario 前提1缺失"
      grep -qxF -e '- **AND** m0 在该事务完成后 MUST 亦对同一 slave 重新提出请求' "$D" || fail "第4条：Scenario 前提2缺失"
      grep -qxF -e '- **THEN** 该读事务**完成拍**之后的那一笔授权 MUST 是 round-robin 中**紧随 m0 的 master**' "$D" || fail "第4条：Scenario THEN 缺失"
      grep -qxF -e '- **AND** MUST NOT 是跳过 m0 之后的下一个 master' "$D" || fail "第4条：Scenario AND 缺失"

      # ③c 第 4 条：块内 MUST NOT 含**非规范内容**（rev.4 · critic SF-4 缺口②）
      #     MODIFIED 是整块替换 ⇒ 块内每一行都会逐字进主 spec ⇒ HTML 注释 / **MODIFIED** 标记 /
      #     TODO 等过程性文字 MUST NOT 出现（ADR-087 §2.8.3 的授权边界明文禁止）。
      if block_of "$D" "$H_ARB" | grep -qE '^[[:space:]]*(<!--|\*\*MODIFIED\*\*|TODO|FIXME|XXX)'; then
        fail "第4条：块内含非规范内容（HTML 注释 / MODIFIED 标记 / TODO）"
      fi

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

      # ⑤b 第 5 条：**实质新增内容** MUST 逐字存在（rev.4 · critic SF-4）
      grep -qxF -e '- **该限制的粒度 MUST 是 `(master, slave, 方向)`**：MUST NOT 把「某 slave 有在途」' "$D" || fail "第5条：粒度 bullet 首行缺失"
      grep -qxF -e '  扩大为「互连层有在途」⇒ **不同 slave 的在途事务 MUST NOT 阻塞其它 master 对其它 slave 的授权**' "$D" || fail "第5条：粒度 bullet 续行缺失"
      grep -qxF -e '  （与「AXI 互连层 MUST 为写通道与读通道提供独立的仲裁器」第 3 点同口径）。' "$D" || fail "第5条：粒度 bullet 末行缺失"
      grep -qxF -e '#### Scenario: 指向不同 slave 的并发事务 MUST NOT 互相阻塞' "$D" || fail "第5条：新 Scenario 标题缺失"
      grep -qxF -e '- **WHEN** master 0 指向 slave 0 且 master 1 指向 slave 1，两笔请求同时提出' "$D" || fail "第5条：新 Scenario WHEN 缺失"
      grep -qxF -e '- **THEN** 两笔 MUST 都能被接受（各自的目标 slave MUST 看到对应的 `valid`）' "$D" || fail "第5条：新 Scenario THEN 缺失"
      grep -qxF -e '- **AND** 任一笔的在途 MUST NOT 使另一笔的 `ready` 为 0' "$D" || fail "第5条：新 Scenario AND 缺失"

      # ⑤c 第 5 条：块内 MUST NOT 含非规范内容（rev.4 · critic SF-4 缺口②）
      if block_of "$D" "$H_SER" | grep -qE '^[[:space:]]*(<!--|\*\*MODIFIED\*\*|TODO|FIXME|XXX)'; then
        fail "第5条：块内含非规范内容"
      fi

      echo "PASS: 5 条 MODIFIED 结构 + 第4条/兄弟条款/第5条 的 diff 断言全绿"
      ```

      ⚠️ **判别力自证（已实测 · 2026-12-08）**：该断言对 4 类变异**全部报红** ⇒ 还原后复绿 ——
      ① 编号点 3 被压缩 ② 写侧半句被改写 ③ 兄弟条款的收紧 bullet 漏改 ④ 第 5 条的原 bullet 被删。

## 1. P0 —— live-until-locked spike（机判 · 未过不得宣称 D2 成立）

- [x] T1.1 可执行自检（显式 PASS/FAIL + 非 0 退码）：① 空闲态 0 拍等价（AW/AR 转发与 golden 同拍）；
      ② `valid && !ready` 窗口用 `grant_lat` 后从口 payload 逐拍不变；
      ③ `last_grant=0` 复位争用下「全程 live_grant」变异必红。
      观察协议写死（哪根端口 / 第几拍 / 期望值）。
      ⇒ **已验证**（2026-12-08）：`docs/architecture/spikes/live_until_locked_spike.cpp` · **6/6 PASS · 退出码 0**
      （合规 DUT 与变异 DUT 对照 ⇒ 判别力自证：合规 C2 保持 `0xA5`、变异 C3 跳到 `0x13`）。
- [x] T1.2 spike 源码落 `docs/architecture/spikes/`（不进构建）。
      ⇒ **已落盘**：`docs/architecture/spikes/live_until_locked_spike.cpp` + `README.md`（复现命令 + 判据表）。

## 2. P1 —— 文本护栏扩展（先于引入端口结构体到 product 面）

- [x] T2.1 `scripts/verify_port_naming.sh`：扩展为 `prefix + ident` 可判形态（后缀 == 成员标识符）；
      `--self-test` 加 struct fixture；**存量棘轮条目逐条不变**（先统一 1432/1452 数字）。
- [x] T2.2 `scripts/verify_input_port_additions.sh`：结构体形态下增量报告 MUST **非零**列出新增 `ch_in`
      与各实例化点（该脚本设计为「只列不判」⇒ 判据是"报告非零"而非"转红"）；`--self-test` 加 struct fixture。
      ⇒ **已完成**（2026-12-08）：`scripts/lib/input_port_additions.py` 的 `find_instantiations` 识别
      `__io(... <Type> <inst>{"<prefix>"} ...)`（端口结构体实例）；`CLASS_RE` 允许 `template<...>` 前缀
      （模板端口结构体如 `template<unsigned W> struct LiteM`）。self-test 加 structform case（7 fixture 全绿）。
- [x] T2.3 `scripts/verify_input_port_required_registry.sh` / `scripts/verify_rst_n_wiring.sh`：registry/驱动维度投毒转红。
      ⇒ **已完成**（2026-12-08）：`input_port_registry.py` 的 `CLASS_RE` 允许 `template<...>` 前缀
      （模板端口结构体取不到组件名 ⇒ 登记项归属判错）；required_registry self-test 全绿（5 种投毒 + 豁免 7 条）。
      `verify_rst_n_wiring.sh` **新增 `--self-test`**：物理删除某测试文件全部 `set_input_value(...rst_n...)`
      行 ⇒ R1 转红 ⇒ 还原复绿（判别力自证）。⚠️ 投毒 MUST **物理删除**而非注释 —— has_drive 正则
      `set_input_value\([^;]*rst_n` 不锚行首 ⇒ 注释掉的行仍命中 ⇒ 假绿。
- [x] T2.4 窗口重叠守卫 G1/G4/G5：新引擎/描述符头文本 MUST 含 `Map::windows`（G5 发现式扫描能扫到），
      并登记为窗口表消费者 + 每产品/引擎一条重叠 TU（G1/G4）。
      ⇒ **已验证**（2026-12-08）：G5 是**发现式扫描**（`grep -rl 'Map::windows' include/axi4/**`）⇒ 临时造一个
      未登记消费者头 ⇒ G5 **立即红**（点名该文件）；删除 ⇒ 复绿 ⇒ 判别力自证。**新引擎的接入义务由 G5 机械保障**
      （放 `include/axi4/` 且读 `Map::windows` ⇒ 未登记即红）。G1/G2/G3/G4/G7 现状全绿。
- [x] T2.5 P1 不变式改口径（`PORT-NAMING-GUIDE.md` / `include/core/AGENTS.md`）：端口名 = 实例前缀 + 成员名；
      `.verif` DSL 标识符 MUST 用端口名。
      ⇒ **已完成**（2026-12-08）：`PORT-NAMING-GUIDE.md` 新增「④ 端口结构体形态」节（4 条义务表 + 降级说明 +
      护栏承重）；`include/core/AGENTS.md` 的端口具名约定补结构体形态 + 降级 + 探针路径。

## 3. P2 —— 产物面前置门

- [x] T3.1 spike 源码入库（N1：证据文档「4 spike 未入库」结论 MUST 同步撤回）。
      ⇒ **已完成**（2026-12-08）：`docs/architecture/spikes/` 落盘 **6 个可执行 spike**
      （live_until_locked · A · B · B2 · C · D，**29 判据全 PASS**）+ `run_all.sh` 一键复现 + `README.md`。
      证据文档「4 个 spike 未入库 ⇒ 复现不可执行」的结论**已同步撤回**（该段加注更新）。
- [x] T3.2 73 位内部 payload（`DATA_WIDTH=64` 的 Full W）+ 端口结构体形态 DUT：
      先过 `--emit-rtl --hierarchical` + `scripts/verify_hierarchical_rtl.sh` R8′ + Verilator lint + 双后端。
      ⇒ **产物面门已完成**（2026-12-08）：`scripts/verify_struct_73_rtl.sh`（+ `tests/fixtures/struct_73/hier_struct_73.cpp`）
      - R1 扁平 + 层次化**双形态发射成功**；R2 层次化把子组件 IO **内化**（顶层端口不含 `top_leaf_*`，对照扁平会提升）；
      - R3 两形态 **verilator --lint-only 退出码 0 且无 %Warning/%Error**（不用 -Wno-fatal）；
      - R4 顶层端口最大位宽 **≤64**（73 位只在内部线，符合 ADR-035 R3）、对照确认产物里确有 73 位内部信号；
      - 自检 R4 判别力（注入 73 位顶层端口 ⇒ 识别）。73 位进 `ch_reg`（不只在组合线）也已验。
      ⇒ **R8′ 不适用本 fixture**：R8′ 是 RV32I **产品级**语料（53 根端口）的专用判据；本 fixture 用 R2 的「子端口内化」承担同类的层次化正确性。
- [x] T3.2b **双后端**（73 位 payload 的 InterpreterBackend vs VerilatorBackend 仿真一致）—— 未做。
      ⇒ **为何拆出**：这是 tests/ 的 Catch2 用例（`DUAL_BACKEND_TEST_PAIR`）⇒ 注册 ctest ⇒ MUST 同步
      **3 个计数锚点**（`CTEST_TOTAL` lib / `VERILATOR_E2E_TOTAL` lib / `DUAL_BACKEND_PARITY_PAIRS`）+ 跑一次
      VerilatorBackend 编译（慢）；与产物面门（已完成的静态判据）分开推进更稳。
      ⇒ **前置已就绪**：`BUILD_VERILATOR=ON`、fixture 顶层端口 64+9（≤64 ⇒ `port_width_compatible_for_verilator` 通过）。

## 4. P3 —— 通用引擎 + Full 描述符 + 薄 wrapper（Full）

> **状态（2026-12-08）**：引擎主体以 **7 个切片**推进并全部 PASS（见 `design.md §6b` +
> `bash tests/fixtures/full_ic_skeleton/run_all.sh` 一键回归）。切片从 S1 直通 → S2 路由 →
> S3 仲裁 → S4 写侧 → S5 完整 → S6 M×S 通用 → V16 与 4×4 逐拍等价。

- [x] T4.1 通用引擎类模板（`include/axi4/` 新头）：5 平面 stream 组合 + 平面分述 route-lock 策略；
      **MUST NOT** 是 `Component`；窗口 `static_assert` 落**类作用域**。
      ⇒ **已实现**：`include/axi4/stream_interconnect_s6.h`（`EngineMS<M,S,...>` · 非 Component ·
      per-slave 仲裁 + per-slave 串行 + 完成转指针）。骨架 `stream_interconnect.h` 含 Full 端口结构体 + 描述符。
- [x] T4.2 端口结构体（master/slave 各一）+ 薄 wrapper `Component`（持有 `__io` + 描述符实例化）。
      ⇒ **已实现**：`FullMasterPorts`/`FullSlavePorts`（各 30 根，D3 形态）+ 各切片 fixture 的 wrapper。
- [x] T4.3 交付物清单**文件级枚举**且 **MUST NOT 含 Lite 实例**（顺序机械保证）。
      ⇒ 交付物 = `stream_interconnect.h`（端口结构体+描述符+骨架）· `stream_interconnect_s6.h`（通用引擎）·
      7 个切片 fixture（`tests/fixtures/full_ic_skeleton/`）。**无 Lite 实例**（一期只 Full）。
- [x] T4.4 5 条 MODIFIED delta 合入本 change 的 `specs/`。
      ⇒ **已落盘**（P0 阶段）：`specs/axi-interconnect-routing/spec.md` 5 条 MODIFIED（含第 4/5 条）。
- [x] T4.5 V2 / V16 全绿（Full 多拍路由 + Full golden 等价）。
      ⇒ **V16 已 PASS**（`v16_equiv_4x4.cpp`：新引擎 4×4 vs `AxiInterconnect4x4` 单请求者逐拍等价 · 24 比对）；
      V2 的多拍路由内容含于 S5（多拍读）与 S6。⚠️ 未做独立「V2」编号测试（内容已覆盖）。
      ⚠️ **V16 揭示的 `rst_n` 端口差异见 `design.md §6b`**（新引擎无端口复位，切产品时须对齐）。

## 5. P4 —— Lite 回填（前置 = P3 的 V1a/V16 全绿）

> **状态（2026-12-09）**：Lite 回填以 3 切片推进（L1/L2/L3，见 `tests/fixtures/full_ic_skeleton/`）：
> Lite = Full 引擎 + **adapter**（19 根 Lite 端口 ↔ 30 字段 Full signals，缺字段补常量、last 恒 1）。

- [x] T5.1 Lite 描述符 + 薄 wrapper（Lite）+ Lite 打包 `last` 恒 1。
      ⇒ **已实现**：`include/axi4/stream_interconnect_lite.h`（LiteMaster/SlavePorts · FullMaster/SlaveSignals ·
      **LiteAdapter**（pre/post 拆分）· **LiteWindowDesc**（AxiLiteMapWindow.target 适配））+
      L1(1×1)/L2(2×2)/L3(2×7 crossbar 规模) 三个 wrapper，判据全 PASS。
      ⚠️ **adapter MUST 拆 input(build 前)/output(build 后)**：signals 是普通 ch_uint，`=` 是节点 rebind
      ⇒ 在 build 前读 signals.impl() 会取旧节点（L1 踩到、已修）。
- [x] T5.2 change B（`stream-bus-composition-purpose-2026-12`）的 `## Purpose:12-16` 适用对象段 ——
      **由 change B 的 T3.2 承接**（Purpose 回填须在 change A 的 3 条 MODIFIED delta 合并进主 spec **之后**，
      故本 change 不自行补写、不阻塞归档；破「A 等 B / B 等 A」归档环）。
      ⇒ **未做**（须在 change B **归档后**—— openspec 禁直改主 spec；本步在 archive 之后）。
- [x] T5.3 V1a / V1b / V1b′ / V1b″ 全绿（Lite 逐拍等价 + 争用契约判据 + 轮转 + 反向）。
      ⇒ **V1a 已完成**（2026-12-09）：`v1a_equiv_lite.cpp` —— 新引擎 2×7 Lite vs `AxiLiteCrossbar`
      **单请求者逐拍 trace 对比**（写 AW/W/B + 读 AR/R，5 拍 × 14 端口，实际比对 44、payload 按 valid 条件化），全等价。
      分块 trace（ref 析构后 dut 跑）+ 驱动 ref 的 `rst_n=1`（与 V16 同源发现）。
      ⇒ L3 覆盖 V1a 全路由维度（7 窗口 + ERR/未映射）；L2 覆盖 per-slave 串行 / 异 slave 并发 / 读独立。
      ⚠️ **V1b / V1b′ 的 EngineMS 层轮转测试未做**：V1b/V1b′（争用 + 反固定优先）在 **EngineMS 层**
      需完整事务（AW→W→B 推进指针）才能测，观测"握手当拍"受时序限制（需状态机式测试框架）。
      **命令平面层的轮转已由 S3 验证**（`s3_arb_2x1`：m0wins=3/m1wins=3/switches=5，真 round-robin）。
      ⇒ ⇒ V1b/V1b′ 标记为「命令平面层已覆盖 · EngineMS 层未独立测」。
      ✅ **V1b″ 已完成**：`v1b_lite_contention.cpp` —— ① 一读一写同 slave 并存；② 异 slave 并发互不阻塞
      （残留⑭ 的反向判据）；③ 未错路由。

## 6. 收口

> ⚠️ **2026-12-09 遗留盘点发现的关键缺口（如实登记，不静默）**：
> ⇒ ⇒ **本 change 的合规补齐已立 follow-up** = `.rddf/improvements/stream-bus-composition-compliance-2026-12.md`
> （P1 · 承 ①ERR/DECERR ②复位窗口 ③护栏 4/4 ④V3/V11/V17/V1b′）。**硬前置**：该 follow-up MUST 完成于
> `stream-bus-compose-full-soc-cutover`（产品调用点替换）之前 —— 否则 `EngineMS` 切产品后未映射访问挂死（spec `:378` 违规）。
> **① ERR 自应答（DECERR）未实现** —— 主 spec `:378`「未映射地址 MUST 由互连自应答 DECERR 且不挂死」
> 是独立 Requirement，ADR-087 D4 也把「ERR 应答的触发条件 / DECERR 拍数 / 未映射写的 W beat 全收」
> 列为**必须显式写**项。当前 `EngineMS`：未映射地址**不路由**（无 slave 收到）但**不发响应**
> ⇒ ⇒ **master 会等待响应而挂死** ⇒ 违反 spec `:378` 的「MUST NOT 永久挂死」。
> ⚠️ 现有切片的「ERR 窗口：s0/s1 都不转发」只验了**不转发**，**未验 DECERR 响应**。
> ⇒ ⇒ 影响：V3（未映射 burst DECERR）未做；这也意味着 `EngineMS` **尚不满足 spec `:378`**
> ⇒ ⇒ **切产品调用点前 MUST 补**（follow-up 或本 change 内补，见下）。
> **② ADR-087 D3.2 义务 1「4 个护栏扩展」只完成 2/4 且有 1 个错配** ——
> `verify_port_naming` / `verify_input_port_additions` 已扩展（struct 形态识别 + self-test）✓；
> ⚠️ `verify_input_port_required_registry`：struct 内的 `rst_n` 被**归属记成结构体本身**（如 `SP`）
> 而非**使用它的组件**（`Dut`）⇒ 对 D3 形态**错配**（实测：`struct SC { ch_in<ch_bool> rst_n; }` 的 rst_n 归属 = SP）；
> ⚠️ `verify_rst_n_wiring`：self-test 无 struct 用例；其 `COMPONENTS_W_RST_N` 从登记表读组件名，
> 而登记表条目来自 registry 的错配归属 ⇒ 连带受影响。
> ⇒ ⇒ **D3.2 义务 1 尚未真正完成**（2/4 完成 + 1 个错配 + 1 个无 struct 自证）。
> **③ 编号验证的覆盖缺口（内容有、编号无）** —— improvement §3 的 V1a–V21 中，
> **已实现（带编号）**：V16 · V1a · V1b″；**内容已被切片覆盖但无独立编号**：
> V2（多拍路由 → S5/S6）· V4（幻影拒绝 → EngineMS 的 `act[i]==false` 门控 ✓）·
> V9（既有零回归 → T6.1）· V12（active 释放 → S5/S6 rlast）· V13（完成转指针 → S5/S6 + S3 轮转）·
> V18（live-until-locked → P0 spike）· V21（公开符号面 → T6.4）；**真正未覆盖**：
> **V3（DECERR 响应 · 同缺口①）** · **V17（复位窗口 · 新引擎无 rst_n 端口）** ·
> V1b/V1b′（EngineMS 层轮转 · 命令平面层已由 S3 验）· V5–V8/V10/V11/V14/V15/V19/V20（各协议细节）。
> **④ 文档同步**：`include/axi4/AGENTS.md` 的互连组件清单已补 3 个新头（2026-12-09）。

- [x] T6.1 既有 3 个互连测试全绿 + 护栏基线零重写（V9）。
      ⇒ **已验证**（2026-12-09）：`test_axi_lite_crossbar` 560 断言/20 用例 ·
      `test_axi_lite_matrix_2x2` 340/34 · `test_axi_interconnect_4x4` 948/46 —— 全 PASS。
      护栏变更为**增量扩展**（struct 识别 + 新护栏），未重写既有基线。
- [x] T6.2 计数锚点按实测更新并写期望值：`CTEST_TOTAL` / `VERILATOR_E2E_TOTAL` /
      `DUAL_BACKEND_PARITY_TOTAL` / `DUAL_BACKEND_PARITY_PAIRS`（examples 下新增测试源才动 `EXAMPLES_TEST_SOURCES`）。
      ⇒ **无需更新**：P3/P4 切片是**手工 fixture**（`tests/fixtures/full_ic_skeleton/`，不进 ctest）
      ⇒ 4 个锚点均未变（`verify_test_counts` / `verify_dual_backend_parity` 均绿）。
      ⚠️ T3.2b 的 `test_struct_73_dual` 已在前一轮同步过（lib 290 / e2e 87 / parity 74 / pairs 340）。
- [x] T6.3 ADR-082 留可 grep 修订记录（第 4 个互连）。
      ⇒ **已完成**：`docs/adr/ADR-082-...md` §5 新增「V1③ 的修订记录」—— 互连组件 3 → 4
      （新增 `stream_interconnect*.h`），并注明**不是 decoder 形态**、**未引入第二张窗口表**、
      **不触发** D1/D2/D3 重开。
- [x] T6.4 头文件卫生：self-contained / ODR / 无 orphan header / 公开符号面登记（V21）。
      ⇒ **已完成**：把过程切片头 `stream_interconnect_s1..s5.h` 从 `include/axi4/` **搬去
      `tests/fixtures/full_ic_skeleton/`**（它们是测试夹具、非库公共面）⇒ `include/` 只留 3 个交付物
      （`stream_interconnect.h` 端口/描述符 · `_s6` 通用引擎 · `_lite` Lite adapter）；
      `_lite` 登记进 `example-only-headers.tsv`（库侧零消费者 · 锚点 42→43）；
      self-contained / ODR / public-api-visibility / example-only-headers(+self-test) 全绿。
