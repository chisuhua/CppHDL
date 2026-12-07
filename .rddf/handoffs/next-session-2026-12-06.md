# 新一轮会话提示词 —— 修 C-B6 的 L2 写通路缺陷（F1）+ 收口 b4（**rev2**）

> **落点**：`.rddf/handoffs/next-session-2026-12-06.md` · 生成于 2026-12-06 · **rev2（2026-12-07 全面重写）**
> **生成者**：build agent（builder 面）
> **上下文来源**：验收报告 `.rddf/reviews/rv32i-full-l2-dram-2026-12-verify.md`（轮次 1/3 · **FAIL**）·
> 架构面审稿（critic · profile=build · **REJECT** · 1 BLOCKER + 3 SHOULD_FIX + 3 NITS · 对 `de8a77e3`）
>
> ⚠️ **rev1 已被 critic 判 REJECT**（4 BLOCKER + 4 SHOULD_FIX + 5 NIT）⇒ **不可再按 rev1 执行**。
> **rev2 = 按三段审查链（metis → oracle → critic）全面重写** ⇒ 逐条闭合见 **§附录 A 自证闭合表（19 条）**。
> ⚠️ **critic 预算已用尽（2/2）** ⇒ rev2 **未再送审** ⇒ 靠 §附录 A 自证 + 用户复核收口。
> ⚠️ **探针源码在 `/tmp/opencode/`**（本机仍在 · 但属**会话作用域**）⇒ ⇒ 判据形态的**规格**已完整写在 §三
>   （**规格自足** ⇒ 探针仅作参考，MUST NOT 依赖）。
> ⚠️ **执行方式**：用户裁决（2026-12-07）= **本会话继续**（Q3）⇒ 本件同时作为**跨会话兜底契约**。

---

## 提示词正文（复制这一段）

```
【任务】修 C-B6（rv32i-full-l2-dram-2026-12）的 L2 写通路缺陷 F1，并补齐 store 方向的判据，
         随后交 verifier 复验（轮次 2），最后归档 b4。
【仓库】本仓根目录（`git rev-parse --show-toplevel` · main · HEAD = de8a77e3）
【角色】builder 开工（改实现 + 改判据）；要动 ADR ⇒ 先请用户切 architect；
         判据补齐后切 **verifier** 出轮次 2 报告。

═══════════════════════════════════════════════════════════════
一、已完成 · 不要重做
═══════════════════════════════════════════════════════════════
· C-B6 的 b1 批（地址表扩段 + 窗口表派生）+ b2/b3 批（SoC 级 L2 + 私有 DRAM 接入 s3）
  已落地并提交：HEAD = `de8a77e3`。
  · L2 = `examples/riscv-full-soc/src/full_soc_l2.h`（example-local ⇒ 公开面零增长）
  · 组件级判据 `examples/riscv-full-soc/tests/test_full_soc_l2.cpp`（J1–J6 · 3 用例）
  · SoC 级双后端判据 `examples/riscv-full-soc/tests/test_full_soc_dual_parity.cpp`
    新用例 `DramL2ReadbackDualParity`（**每后端 310 断言**；「620 断言 / 2 用例」是**文件总数**，
    不是新用例 ⇒ 登记面 MUST NOT 抄 620/2）
  · 架构面 = `docs/adr/ADR-086-full-line-l2-dram-address-semantics.md`（Accepted · 拓扑/写策略/行大小）
· **验收已做（轮次 1/3）**：`.rddf/reviews/rv32i-full-l2-dram-2026-12-verify.md`
  ⇒ 结论 **FAIL**（1 项实现缺口 F1 ⇒ 路由回 builder）· AC0/AC1/AC2/AC6/AC7 PASS ·
  AC3 FAIL · AC4/AC5/AC8 PARTIAL。
· **架构面审稿已做**：critic（profile=build）= **REJECT**
  ⇒ 1 BLOCKER（= 同一个 F1）· 3 SHOULD_FIX（判据形态缺口 / tasks.md 措辞 / 缺 static_assert）· 3 NITS。
· **当前全绿基线**（改动前务必确认仍绿）：`ctest --test-dir build -LE perf` = **288/288** ·
  `bash scripts/verify_examples_rtl_sim.sh` = **PASS(20)** · verify_test_counts /
  verify_openspec_delta / verify_openspec_purpose / verify_port_naming / verify_rst_n_wiring /
  verify_docs_links / verify_runtime_budget_registry 全 exit 0 · mini TB `tb_rv32i_soc` = checks=24 fails=0。
· ⚠️ **登记面尚未订正**（§四 R1–R8）⇒ `tasks.md:208` 的 **T4.1 勾选不成立**（它声称「登记面…全绿」）。
· ✅ **b4 批已实施（2026-12-07 · builder · 本会话）**：F1 **已修**（改**唯一源** `full_soc_l2.h` 的
  `w_addr->next` · 18 行 diff）· 组件级新增 **J7 / J8**（**65 断言 / 5 用例**）· SoC 级新增
  **`Rv32iFullSoc - DramStoreDualParity`**（**930 断言 / 3 用例**）· 变异 ⓐ/ⓑ/ⓒ 各自实测转红 ·
  登记面 **9 处**订正（§附录 A′）· 全量 `ctest -LE perf` **288/288** + 13 条护栏全绿
  ⇒ ⇒ **剩余**：verifier 轮次 2 报告（**需切 verifier 角色**）+ 归档批回填 + **ADR-086 补审**
  （**需切 architect 角色** · 归档前必须闭）。

═══════════════════════════════════════════════════════════════
二、F1（唯一未闭项 · 实现缺口 · 必须修）
═══════════════════════════════════════════════════════════════
【现象】CPU 经 L2 的每一次 store 都落到**错误地址**：首笔落 DRAM 段首（0xF001_0000），
        之后每笔 +4 顺序漂移 ⇒ 程序侧 store 不可见（D-L1 miss 后回 L2/DRAM 取到旧值）。

【机制 · 唯一源 = `w_addr`】
  ⚠️ **本节行号 = 修复前（`de8a77e3`）** 的 `full_soc_l2.h` ⇒ ⇒ 修复后（b4 批）因**新增注释行**
     位移 **+13**（`w_beat_off` :184→:187 · `w_addr->next` :189-190→:199-204 · `w_index` :196→:210 ·
     `stamp.write` :197→:211 · `mem_addr` :284→:298 · `busy` :168（不变）· `aw_ready` :169（不变）·
     `ar_ready` :212→:226）。
  `examples/riscv-full-soc/src/full_soc_l2.h`
    :148  `ch_reg<ch_uint<32>> w_addr{0_d, "w_addr"};`   ///< 当前写 beat 的段内字节偏移
    :184  `const auto w_beat_off = select(aw_fire, aw_off, w_addr);`
          ⇒ 只有「AW 与首拍 W **同拍**」才用 `aw_off`；否则用 `w_addr`（**陈旧值**）
    :189-190 `w_addr->next = select(!io().rst_n, 0, select(w_fire, w_beat_off + 4, w_addr));`
          ⇒ **只在 `w_fire` 时前进 · 没有 `aw_fire` 项** ⇒ AW 握手时**不锁存** AW 偏移
    :196  `const auto w_index = bits<...>(bits<...>(w_beat_off));`
    :197  `stamp.write(w_index, ch_uint<16>(0_d), w_fire);`   ← **写失效**（作废被写的行）
    :284  `io().mem_addr <<= select(w_fire, w_beat_off, ...)`  ← **下游 DRAM 地址**
  ⇒ ⇒ **数据流（本批唯一需要理解的一件事）**：
        `w_addr`(:148) ──► `:184 w_beat_off` ──┬──► `:196 w_index` ──► `:197 stamp.write`（写失效）
                                              └──► `:284 mem_addr`（下游 DRAM 地址）
        `w_addr` 的**唯一消费者**就是 `:184`（`grep w_addr` 全文件只有 :148/:172/:182/:184/:189/:190）。
  ⇒ ⇒ **后果**：AW 偏移从未进入状态 ⇒ 异拍时 `w_beat_off` = 陈旧 `w_addr`（复位后 = 0）
        ⇒ 写落到**段首** ⇒ 且**作废的是错的行** ⇒ 目标行**永不作废** ⇒ 后续读命中**陈旧副本**（真陈旧读）。
  ⇒ ⇒ **同源修的正确含义**：修**唯一源** `:189-190` ⇒ `:184`/`:196`/`:284` 自动全部正确。
        ⚠️ **MUST NOT** 只改 `:284`（mem_addr）或 `:196`（w_index）的表达式 —— 那只治标，
           且会造成「地址对但失效错」的**真陈旧读**（该半修形态 MUST 有判据发现 ⇒ 见 §三 3.1-B / 3.3ⓐ）。

【为什么生产链路必是异拍】（静态可核 · 这就是缺陷不可达同拍的原因）
  `include/cpu/cache/d_cache_sync.h`
      :299-302  `w_hold` 是 `ch_reg` ⇒ `io().w_valid <<= w_hold`
      :307-308  `w_hold->next = select(aw_fire, true, select(w_fire, false, w_hold))`
      ⇒ ⇒ **W 最早在 `aw_fire` 的下一拍才 valid**（`aw_fire` 与 `w_fire` 永不重合）。
  直连链路全程无重定时：
      `examples/riscv-full/src/rv32i_full_core_top.h:451-452`（d_wvalid ← dcache.w_valid）
        → `examples/riscv-full-soc/src/rv32i_full_soc_top.h:452`（m0_wvalid ← d_wvalid）
        → `include/axi4/axi_interconnect_4x4.h:579-580`（s3_wvalid 组合转发）
        → `examples/riscv-full-soc/src/rv32i_full_soc_top.h:640`（l2.w_valid ← s3_wvalid）
  ⇒ ⇒ L2 侧 `aw_fire`（拍 N）与 `w_fire`（≥ 拍 N+1）**永不重合** ⇒ `w_beat_off` 恒等于陈旧 `w_addr`。
  ⚠️ **L2 侧两种形态都被接受**：`full_soc_l2.h:175` `w_ready = (w_active | aw_fire) & !b_valid`
     ⇒ 同拍（`aw_fire` 项）与异拍（`w_active` 项）**都能收 W** ⇒ 判据必须覆盖**两种**形态。

【实测证据（3 个独立探针 · 仓外 /tmp/opencode/ · 规格见 §三）】
  ① 组件级：AW/W **同拍** ⇒ 落点 0x40（正确）· AW/W **异拍** ⇒ 落点 **0x0**（错误）。
  ② SoC 级端到端（真实 D-L1 → m0 → s3 → L2 → DRAM）：写 DRAM+0x40
     ⇒ 读 **DRAM+0x40** 得哨兵 **不成立** · 读 **DRAM+0x00** 得哨兵 **成立** ⇒ 写落在段首。
  ③ verifier 独立判别探针：生产形态（AW/W 异拍）写 AW=0x40 ⇒ DRAM 侧观测落点 = **0x0** ⇒ FAILED。

【违反的契约（判据来源）】
  · spec delta `openspec/changes/rv32i-full-l2-dram-2026-12/specs/rv32i-full-memory-bus/spec.md`
    「**WHEN** 一次写经 L2 **THEN** 该写 MUST 在**下一级**（DRAM）可见」
  · `docs/adr/ADR-086-full-line-l2-dram-address-semantics.md:66`（D3「每次写**同步写穿**到 DRAM」）
  · 组件自身头注释 `full_soc_l2.h:43`（「**写**：AW 握手后**逐拍**收 W ⇒ **逐拍写穿**到 DRAM」）
    ⇒ 该注释**本身就承诺了异拍形态** ⇒ 现状与自身契约不符。
  · `include/axi4/AGENTS.md:55-57`（「地址锁存」约定）⇒ L2 违反该约定。

【修法 = **不变量 + 形态矩阵**（不是「写法」）】
  ⚠️ 旧件给的是字面写法（`aw_fire` 时直接 = `aw_off`）⇒ **实测会让既有 J1 转红**（见下）。
     ⇒ 本批 MUST 给**相位无关的判据**，写法由执行者选。

  ▸ 不变量（MUST 对**全部**形态成立）：
      「`w_beat_off`（本拍被接受的写 beat 的段内字节偏移）
        == 本事务 AW 偏移 + 4 × 本事务**已接受**的 beat 数」
      ⇒ 对「同拍首拍 / 异拍首拍 / 同拍多 beat / 异拍多 beat / 单 beat」**同时**成立。

  ▸ 形态矩阵（**四格 MUST 全绿**；`off` = 本事务 AW 偏移）：
      | 形态 | AW 拍 | 首拍 W | DRAM 侧期望落点序列 |
      |------|-------|--------|--------------------|
      | M-A 同拍 4-beat | N | N | off, off+4, off+8, off+12 |
      | M-B 异拍 4-beat | N | N+1 | off, off+4, off+8, off+12 |
      | M-C 同拍单 beat | N | N | off |
      | M-D 异拍单 beat | N | N+1 | off |
      M-A = **既有 J1**（已覆盖）· M-B/M-D = §三 3.1 新增 · M-C = 既有 J4 的写段（已覆盖）。

  ▸ 两条禁令（**MUST 逐字写进交付物**）：
      禁令① **M-A MUST NOT 回归** —— 既有 J1 的期望值 `kWriteOff + 4*i`
            （`test_full_soc_l2.cpp:372`）**逐字不变**（AC6）。
      禁令② **任何既有判据转红 ⇒ 判【实现改错】，MUST NOT 改判据期望值。**
            改期望值 = 违反 AC6（`proposal.md:68-69`「既有判据的断言期望值 MUST 逐字未变」）
            + 构成 `design.md` §4 判定的 **plan_drift**。
      ⚠️ 旧件**全文没有**禁令② ⇒ 新会话最省力动作会是改期望值 ⇒ 本批必须显式禁止。

  ▸ 参考实现（**可采纳**，也可换等价写法；但 MUST 满足形态矩阵 ⇒ **判据优先于写法**）：
      // 只改**唯一源** `:189-190`：
      w_addr->next = select(!io().rst_n, ch_uint<32>(0_d),
                            select(aw_fire,
                                   aw_off + select(w_fire, ch_uint<32>(4_d), ch_uint<32>(0_d)),
                                   select(w_fire, w_beat_off + ch_uint<32>(4_d), w_addr)));
      ⇒ 另有两种等价写法：「独立基址寄存器 + beat 计数器」「锁存下一 beat 地址」⇒ 三者对
        四格形态矩阵**等效** ⇒ **MUST NOT** 绑定某一种写法。
      ⚠️ 已排除的写法：「`aw_fire` 时直接 = `aw_off`」⇒ 实测同拍 4-beat 落点变成
        **0x40, 0x40, 0x44, 0x48** ⇒ **打红既有 J1** ⇒ **MUST NOT** 采用。

═══════════════════════════════════════════════════════════════
三、同批 MUST 补的判据（否则新判据可能恒绿）
═══════════════════════════════════════════════════════════════
【3.1-A】组件级：J1 加「异拍 4-beat」形态（M-B）⇒ **落为新 TEST_CASE `J7`**
  文件：`examples/riscv-full-soc/tests/test_full_soc_l2.cpp`（**追加在文件末尾** ⇒ 既有行号不变）
  驱动（与既有 J1 **同参**，只改 AW/W 的**拍关系**）：
    · 复位 4 拍 ⇒ `rst_n = 1`
    · 拍 N：`aw_valid=1`（`aw_addr = riscv::kDram.base + kWriteOff` · `aw_len=3` · `aw_size=2` ·
      `aw_burst=1`）且 **`w_valid=0`** ⇒ AW 握手
    · 拍 N+1：`aw_valid=0` 且 `w_valid=1`（`w_data = kWriteDataBase + 0` · `w_strb=0xF` ·
      `w_last=0`）；其后 beat 1/2/3 按既有 J1 的 `:353-361` 推进（beat 3 的 `w_last=1`）
  期望（**手推**）：DRAM 侧 **4 笔**写 · 落点 = `kWriteOff + 4*i`（i=0..3）·
    数据 = `kWriteDataBase + i`
  ⚠️ **采样纪律（照抄既有 J1，MUST NOT 省略）**：
     · 每拍**先** `sim.eval_combinational()`（`:335`）再采样
       `obs_wr_now` / `obs_wr_addr` / `obs_wr_data`（`:338-343`）
     · 拍号判据用**组合**观测面（`:89-93` 的注释明写「组合脉冲 ⇒ 不受寄存器滞后一拍影响」）
     · 循环内**先采样、后 `tick`**（`:343` → `:349`）
     · 首拍驱动要放在循环**之前**（既有 J1 `:321-325` 的做法）
  ⇒ 当前实现 ⇒ 落点 **0x00** ⇒ **红**

【3.1-B】组件级：J4 加「异拍 + **非零偏移**」形态（M-D · **双向判别**）⇒ **落为新 TEST_CASE `J8`**
  文件：同文件（**追加在末尾** ⇒ 既有 J1–J6 的行号与期望值**逐字不变**）
  规格（**三步 · 顺序固定**）：
    ① `read_line(sim, io, beats, rd_count, 0x40)` ⇒ 把 0x40 行填成 valid
       手推：DRAM 字内容 = `0xA000_0000 + 字下标`（`:16` / `:60` / `:106`）⇒ 0x40 = 字 16..19
       ⇒ beats = `0xA0000010..13` · `rd_count == 4`
    ② **异拍**单 beat 写 0x40：
       · 拍 N：`aw_valid=1`（`aw_addr = base + 0x40` · `aw_len=0` · `aw_size=2` · `aw_burst=1`）·
         **`w_valid=0`**
       · 拍 N+1：`aw_valid=0` · `w_valid=1`（`w_data = 0x1234'5678` · `w_strb=0xF` · `w_last=1`）
       · 等 `bvalid`（既有 J4 `:427-436` 的等待循环可复用）
    ③ `read_line(sim, io, beats, rd_count, 0x40)` 再读
  期望（**手推**）：
    · `beats[0] == 0x1234'5678`（写后的新值）
    · `beats[1..3] == 0xA0000011..13`（只写了 beat 0）
    · **`rd_count == 4`** ⇒ 该行 MUST 被**作废** ⇒ 必须回 DRAM 重取
  ⚠️ **偏移 MUST 非 0 · MUST NOT 复用 `kReadOff`（= 0x00 · `:72`）**：
     · 偏移 0 ⇒ 正确值与「F1 未修」的陈旧 `w_addr`（复位值 0 · `:148`）**逐字相同** ⇒ **恒绿**
     · 偏移 0 ⇒ 「只修地址不修失效」作废的恰是**正确行** ⇒ 对半修**恒绿**
  ⇒ 三种实现的判别力（**必须全部验证**）：
     · F1 未修（地址面坏）      ⇒ 落点 0x00 ⇒ `beats[0]` ≠ 新值 ⇒ **红**
     · 只修地址不修失效（半修） ⇒ 落点 0x40 对 · 但 0x40 行未作废 ⇒ `rd_count == 0` ⇒ **红**
     · 正确修复                  ⇒ 三条期望全满足 ⇒ **绿**

【3.2】SoC 级：store-to-DRAM 判据（store 方向目前**零覆盖**）
  ⇒ ⇒ **已实施（2026-12-07 · b4 批）**：新固件头
     `examples/riscv-full-soc/tests/full_soc_dram_store_program.h`
     （命名空间 `riscv_full_soc::dram_store_e2e` · **8 字**）+
     `examples/riscv-full-soc/tests/test_full_soc_dual_parity.cpp` 新增 TEST_CASE
     **`Rv32iFullSoc - DramStoreDualParity`**（**310 断言**）
  ⚠️ **新固件 MUST 独立写**（MUST NOT 改既有固件）：
     · 既有固件含两条 `bne … +12` 分支（`:23` / `:27`）⇒ 插入新指令会改**所有**分支偏移
       ⇒ ⇒ MUST NOT 改既有固件（且 AC6 要求既有断言期望值**逐字未变**）
     · 新固件 MUST **另起**（新 TEST_CASE 内另起一段）· 且 MUST **保留** D-TCM 侧的既有判据
       （既有固件两个 store 都打 D-TCM（`:25` / `:29`，x2 = `kDtcm.base`）⇒ store-to-DRAM 零覆盖）
  规格（**判据口径** —— 本件**不**给固件字序列，由执行者按此编写并**手推**期望值）：
    ① **非零偏移**：store 目标 = DRAM 基址 + **0x40**（MUST NOT 取 0 —— 理由同 3.1-B：
       偏移 0 ⇒ 正确值与错误值逐字相同 ⇒ 恒绿）
    ② ⚠️⚠️ **SoC 级固件 MUST NOT 预载同一行**（**执行期实测发现的订正** ⇒ rev2 初稿此处**写错了**）：
       D-L1 在**写命中**时更新自己的副本（`include/cpu/cache/d_cache_sync.h:312-314`
       `ch_bool do_write = aw_fire & hit;` ⇒ `data_mem_way*.write(...)`）⇒ ⇒ 若固件先 `lw`
       再 `sw` 同一地址 ⇒ ⇒ 随后的读回**命中 D-L1**（拿到**新**值）⇒ ⇒ **L2 的写穿缺陷被
       完全掩盖** ⇒ ⇒ 判据**恒绿** ⇒ ⇒ 零判别力。
       ⇒ ⇒ SoC 级固件 MUST 是「**store → 读回**」**两步**（**无** `lw` 预载）。
       ⇒ ⇒ 「**预载 → store → 再读**」的三步形态**只**适用于**组件级**（J8 · 那里**无 D-L1**
         参与）⇒ ⇒ **两级判据分工互补**：**组件级**抓「地址 + 作废」两面，**SoC 级**抓
         「地址面 + 路由」。
    ③ **控制流判定**：读回值 MUST 经 `bne` **接进控制流**（命中侧 / 未命中侧走**不同**写回路径）
       ⇒ 沿用既有固件的形态（`:23` bne / `:24` 命中侧写回 / `:37-38` 手推失败路径终值）
    ④ **终值断言**：断言**终值写回计数 == 手推值**（既有形态：`:34-35` 写回 8 / store 2；
       失败路径终值 `:37-38` = 7）⇒ 新固件 MUST **手推**「正确终值」与「失败终值」**两个不同的值**
       ⚠️ 若两者相同 ⇒ **判别力不成立** ⇒ MUST 改设计（换偏移 / 换分支形态）直到二者不同
    ⑤ **parity 只作跨后端一致性**：新用例 SHOULD 保留双后端逐拍全等，但**判别力来源**是 ④ 的
       终值计数 ⇒ **MUST NOT** 以 parity 充当 F1 的判别力
       （F1 是 **C++ 源级**缺陷 ⇒ 两后端由**同一份 C++** 生成 ⇒ 同构缺陷一致地错 ⇒ parity **恒绿**）
    ⑥ **观测面限制（如实登记 · MUST NOT 越界主张）**：
       · AC3 的判据形态**仍归组件级**（`ADR-086:103-104`：「写穿可见性**只能在组件级观测**
         （SoC 根无总线口，DRAM 私有于 L2）⇒ AC3 的判据形态 = 组件级，**不是** SoC 端到端」）
       · AC3 后半句「上游应答 MUST 在 DRAM 写完成之后」在 SoC 级**结构性不可观测**
         （`rv32i_full_soc_top.h:453` `m0_bready <<= ch_bool(true)` 丢弃写响应
         + `rv32i_full_core_top.h:453-457` 核边界丢弃 B 通道 + 核端口面**无 B 通道**）
       ⇒ ⇒ 本批**只**收紧 **AC5 的 store 方向**（w3 写 ⇒ s3 ⇒ L2 ⇒ DRAM 路由）
         + 为 **AC3 前半句**（write-through 语义）补**组件级**证据（§三 3.1）
       ⇒ ⇒ 任何交付物 **MUST NOT** 出现「AC3 已端到端验收」类表述
       ⇒ ⇒ `ADR-086:137` §6 残留①（写穿可见性无 SoC 端到端判据）**仍然成立** ⇒ 归档时如实保留

【3.3】变异自证（**拆分 + 生产形态**）
  ⓐ **半修负向对照**（MUST 做）：只改 `:284`（mem_addr）不改 `:189-190`（唯一源的推进）
     ⇒ 3.1-B 的「读 → 异拍写 → 再读 @0x40」MUST **转红**（`beats[0]` 仍是旧 pattern /
     `rd_count == 0`）⇒ 还原 ⇒ 全量重建 ⇒ 复绿
  ⓑ **M1**（去掉写失效）：`:197` `stamp.write(w_index, 0, w_fire)` ⇒ `false`
     ⇒ 3.1-B MUST **转红**（行未作废 ⇒ 再读命中 ⇒ `rd_count == 0`）
  ⓒ **M7**（**F1 回归变异** · 新增）：把 `:189-190` 的推进逻辑**去掉 `aw_fire` 项**
     （退回「异拍用陈旧 `w_addr`」的语义）⇒ 3.1-A（异拍 4-beat）MUST **转红**
  ⚠️ 每条变异 MUST：① 先确认**仍能编译**（编译失败 ⇒ 跑的是**旧二进制** ⇒ 假绿）
     ② 红 ⇒ ③ 还原 ⇒ ④ **全量重建**（`build_targets` MUST 覆盖**每一个**被观测的测试）
     ⇒ ⑤ 复绿（根 `AGENTS.md` §变异纪律 ②③④）。
  ⚠️ 旧件 §三 3.3 把 **M1** 与「F1 回归变异」**混为一谈** ⇒ 台账失真 ⇒ 本节拆成 ⓐ/ⓑ/ⓒ 三条独立记录。

═══════════════════════════════════════════════════════════════
四、必须同批订正的登记面（AC8 未闭项 · **8 处**）
═══════════════════════════════════════════════════════════════
  编号用 **R1–R8**（**不**用 G1–G4）：roadmap 自身已占用 G0/G1/G2/G3/G4/G6/G7/G8
  （`.rddf/roadmap/full-line-acceptance-track-2026-12.md:57-65`）⇒ 沿用 G 前缀会**撞名**。

  R1 `docs/CHANGELOG.md:17-19`「J1–J5 · 35 断言 · 4+1 条变异」
     ⇒ 实际 **J1–J6**；断言数 / 变异条数 = **修后实测**
  R2 `AGENTS.md:480` 与 `:556` 同样写「J1–J5」⇒ ⇒ 应为 J1–J6；其余数字同理以修后实测为准
  R3 `.rddf/checks/runtime-budget-registry.tsv:50`「J1–J5 · 实测 0.265 s」
     ⇒ 实测 = **修后实测**（⚠️ 旧件的 0.52 s 是**修前**值 · §三 加判据后**必然失效**）
  R4 `.rddf/roadmap/full-line-acceptance-track-2026-12.md:97`「已提交 `48934cdb`」
     ⇒ `git merge-base --is-ancestor 48934cdb HEAD` = **NO**（**已独立复核**；该 commit 是 amend
       前版本 · dangling）⇒ 真实 HEAD = **`de8a77e3`** ⇒ ⇒ 跟踪文档指向了**不存在的提交**
  R5 `openspec/changes/rv32i-full-l2-dram-2026-12/tasks.md:167`「4 条变异各自转红 …（35 断言）」
     ⇒ 变异条数 / 断言数 = **修后实测**
  R6 同上 `:172`「（35 断言）」⇒ **修后实测**
  R7 同上 `:201` 标题写「**5 条**必红」但列了 **6** 条（M1–M6）⇒ 标题与列表 MUST 一致
  R8 同上 `:208` **T4.1 已 `[x]`**「登记面同批重算且全绿」⇒ 该勾选**不成立**（R1–R7 未订正）
     ⇒ MUST **撤销勾选**并在 b4 批重做

  ⚠️ **所有数值 MUST 写【修后实测】**（修实现 + 加判据 + **全量重建**后重新测）
     ⇒ **MUST NOT 照抄**本件给出的任何修前值（41 断言 / 0.52 s / 35 断言 / 0.265 s / 620÷2）。

═══════════════════════════════════════════════════════════════
五、建议推进顺序 + **完成门**
═══════════════════════════════════════════════════════════════
  0. **旁线（architect 面 · 可与 1–5 并行 · 但 MUST 在第 7 步归档前闭合）**：
     **ADR-086 的审查补做** —— `ADR-086:3-6` 与 `:145-153`（§7）登记「本 ADR **未取得**独立的
     oracle / critic 判定（2026-12-05 两次 oracle 调用均 `Model unavailable`）⇒ ⇒ **审查恢复后
     MUST 补 oracle + critic**」。该补审**顺带**处理 §六「同拍 AW+AR」残留登记。
     ⚠️ 为何 MUST 排在归档前：若补审出 BLOCKER ⇒ 改决策 ⇒ 改在归档**前**成本最低（归档后要重开 spec 合并）。
  1. **修 F1**（改**唯一源** `full_soc_l2.h:189-190` · 满足 §二 的形态矩阵四格）·
     **同源修**（由唯一源自动覆盖 `:196` / `:284`）。
     ⚠️ 同步订正两处**读起来像「已完备」**的注释：
       `full_soc_l2.h:170-173`（论证了同拍形态 · 同一段推理对异拍形态同样适用 ⇒ 会被误读为已完备）
       `tasks.md:147`（把「同拍」当唯一形态陈述为已完成）。
  2. **补判据**（§三 3.1-A + 3.1-B + 3.2）⇒ ⇒ 形态覆盖 = 组件级四格 + SoC 级读/写双向。
     ⚠️ **red-first**：先在**未修**的 `de8a77e3` 上跑新判据 ⇒ MUST 红（红因 = **断言**，
        不是编译错 / 不是超时）⇒ 再修。
  3. **判别力与变异**（§三 3.3 ⓐ/ⓑ/ⓒ）。
  4. **登记面**（§四 R1–R8 · 写**修后实测**）+ 撤销 `tasks.md:208` 的 T4.1 勾选。
  5. **回填落点（共 3 处 + 母 improvement）** —— 旧件只写「roadmap C-B6 行」太笼统：
       · `.rddf/roadmap/soc-bus-changes-2026-11.md:39`（C-B6 行 · 全景索引）
       · `.rddf/roadmap/soc-bus-changes-2026-11.md:359`（§表 C-B6 行 · 状态「已立项 · 未开工」⇒ 已归档）
       · `.rddf/roadmap/full-line-acceptance-track-2026-12.md:97`（G4 行）+ `:99`（G6 行 · todo ⇒ done）
       · 母 improvement `.rddf/improvements/rv32i-soc-platform-2026-11.md`（S4c-3 系列的 **S4c-3b** 行 ·
         行名待定 · MUST 照既有 **S4c-3a** 的写法）
       ⚠️ `tasks.md:221` 写「roadmap **C-B5b** 行」—— **C-B5b 是 C-B6 的别名**
       （`.rddf/roadmap/soc-bus-changes-2026-11.md:38`/`:39`）⇒ 实际要回填上面 **3 处**。
  6. **切 verifier 出轮次 2 报告**（写 `.rddf/reviews/rv32i-full-l2-dram-2026-12-verify.md` ·
     **追加**轮次 2 段 · **不覆盖**轮次 1）：
       · 轮次 2 = F1 是否闭合 + 登记面是否订正 + 是否引入新红
       · ⚠️ **AC3 / AC4 / AC5 / AC8 MUST 重新判定**（轮次 1 是 FAIL / PARTIAL）
       · ⚠️ **AC6 / AC7 / AC8 的证据 MUST 在【新二进制】上重跑**（本批改了 `examples/**`
         ⇒ 二进制已变 ⇒ 轮次 1 的旧二进制证据**不成立**）⇒ **MUST NOT** 写「不要重跑全量 AC」
  7. **归档 b4**（T4.3 验收 → T4.4：`openspec archive` + `rddf archive-sync` + 第 5 步的回填）。
     ⚠️ **T4.3 未闭前不得归档**（轮次 1 = FAIL ⇒ 归档门未开）；⚠️ 第 0 步（ADR-086 补审）MUST 已闭。
     ⚠️ 归档记录 **MUST NOT** 写「AC3 已端到端验收」。
     ⚠️ `git add` **逐路径**（MUST NOT 用 `git add -A`）· `git commit` 单独成段 · `git push` 等用户确认。

  【完成门 —— 全部满足才算「修完」· 可勾选】
  □ G1 **形态矩阵四格全绿**（M-A 同拍 4-beat / M-B 异拍 4-beat / M-C 同拍单 beat / M-D 异拍单 beat）
  □ G2 **red-first 证据**：在**未修**树上 3.1-A / 3.1-B / 3.2 各自转红（红因 = 断言）
  □ G3 **半修负向对照**（只改 `:284` 不改 `:189-190`）⇒ 3.1-B MUST 红（3.3ⓐ）
  □ G4 **不得只对首笔生效** ⇒ 3.1-A 的 4 个 beat 落点**全部**正确（`kWriteOff + 4*i`）
  □ G5 **M1 / M7** 各自：确认可编译 → 红 → 还原 → **全量重建** → 复绿
  □ G6 **既有判据零回归**：J1–J6 的断言期望值**逐字未变**且全绿（AC6）
  □ G7 登记面 **R1–R8** 全部写成**修后实测**（禁抄 41 / 0.52 s / 35 断言 / 0.265 s / 620÷2）
  □ G8 **全量重建后**再回归：
       `cmake --build build -j$(nproc)`（0 error · 0 warning）
       → `ctest --test-dir build -LE perf`（≈ 45 min · 期望 **288/288**）
       → `bash scripts/verify_examples_rtl_sim.sh`（PASS 20）
       → `./build/examples/riscv-full-soc/tb_riscv_full_soc`（checks=8 fails=0）
  □ G9 **MUST NOT 新增 ctest target / 新测试源文件** ⇒ `CTEST_TOTAL` / `EXAMPLES_TEST_SOURCES` /
       `VERILATOR_E2E_TOTAL` / `DUAL_BACKEND_PARITY*` 锚点**逐字不变**（`verify_test_counts` 绿）
  □ G10 护栏全 exit 0：`verify_test_counts` / `verify_runtime_budget_registry` /
       `verify_openspec_delta` / `verify_openspec_purpose` / `verify_docs_links`
  □ G11 **遗留清扫**：本批范围内无 TODO / 半截实现 / 注释掉的代码 / 临时调试日志 / 被 skip 的测试 /
       未替换的 mock（范围外的历史遗留**只记录、不清理**）
  □ G12 任何交付物 **MUST NOT** 出现「AC3 已端到端验收」类表述
       （`ADR-086:103-104` / `:137` / `design.md:87` 三处口径**未变**）

═══════════════════════════════════════════════════════════════
六、坑位提示（省下一轮摸索）
═══════════════════════════════════════════════════════════════
  · **新会话身份解析 = general**（`role.json` 的 session 分区里没有新 sid ⇒ 落 `default`）
    ⇒ ⇒ **开工第一步先切角色**：
      `bash ~/.config/opencode/scripts/role-switch.sh builder --by user --session "$OPENCODE_SESSION_ID"`
    （仓内**无** `scripts/role-switch.sh` ⇒ 用全局 `~/.config/opencode/scripts/role-switch.sh`；
      `--session` **建议显式带**（省略时回落 `$OPENCODE_SESSION_ID`，两者皆缺 ⇒ 响亮失败）。
    旧 builder 租约持有者已不存活 ⇒ 脚本会**自动接管**（claim_gen 递增）⇒ 不会挡路。
  · **改了 `examples/**` 后 MUST 先全量重建再跑 ctest**（`ctest` 不会自动重建 ⇒ 假绿）。
    ⇒ ⇒ 轮次 2 的 AC6/AC7/AC8 证据 MUST 在**新二进制**上重跑（见第 6 步）。
  · **「两后端一致」不是正确性证据**（根 `AGENTS.md` §ANTI-PATTERNS）：解释器与 Verilog codegen 同源
    ⇒ 同构缺陷一致地错 ⇒ 期望值 MUST **手推**（禁抄仿真输出）。
    ⇒ ⇒ **F1 是 C++ 源级缺陷 ⇒ 双后端 parity 对它结构性恒绿** ⇒ §三 3.2 的判别力 MUST 来自
      **终值计数**，不是 parity。
  · **「单 outstanding」的机制描述要订正**（⚠️ 旧件此处**说错了**）：
    `full_soc_l2.h:168` `busy = w_active | b_valid | r_active` **同时**门控 `aw_ready`(`:169`) 与
    `ar_ready`(`:212`) ⇒ ⇒ **顺序上**的写/读互斥**已经成立** ⇒ 「`busy` 只挡同口重入、不挡写与读
    并行」**不成立**。
    ⇒ ⇒ **真洞** = **同拍 AW+AR 双双被接受**（`busy=0` ⇒ 两个 ready 同时高）⇒ 下一拍 `w_active` 与
      `filling` 同真 ⇒ `mem_addr` 的 2:1 mux（`:284-285`）**写优先** ⇒ 读填充拍被**静默丢弃**而
      `fill_beat`(`:264-267`) 照常自增、`cache.write(..., fill_active)`(`:254-255`) 照常写 ⇒
      缓存行**静默损坏** ⇒ 违反 `ADR-086:60`（D2「MUST NOT 让两笔下游事务的响应无法对应」）+
      组件头注释 `:47`（「写 / 读 / B 应答三者互斥」）。
    ⇒ ⇒ **生产可达性**：D-L1 的 `is_read = !io().we`（`d_cache_sync.h:206`）与
      `is_write = io().we & io().req`(`:289-290`) 互斥 + m1（I 侧）取指只走 I-TCM ⇒ 当前接线 / 固件下
      s3 **不会**同拍见到 AW+AR ⇒ 属**潜在**缺陷（非本批目标场景）。
    ⇒ ⇒ **本批处置**：**不修**（改 `aw_ready`/`ar_ready` 属设计面，超出 F1 范围）+ **登记残留**
      （并入第 0 步的 architect 回合：ADR-086 §6 残留表**新增一行**，注明「当前接线不可达」）
      + **不加判据**（对未修缺陷加判据 = 永久红）。
  · **L2 的 `gen` 复位代是 15 bit**（`full_soc_l2.h:75` `kGenBits = 15`）⇒ 连续复位 32768 拍后回绕 ⇒ 可能与旧
    stamp 的 `gen` 相等 ⇒ 陈旧行复活。生产里 `ext_rst` 装载期只有几十拍 ⇒ 不可达 ⇒
    **值得一行注释登记该边界**（critic NIT）。
  · **「tag 被省略」的派生结论无编译期断言**（critic SHOULD_FIX）：论证依赖「段大小 == L2 容量」，
    而 `kOffsetBits = 14`（`:71`）/ `kCacheWords`（`:74`）都是字面量 ⇒ ⇒ **补一条 `static_assert` 即可**
    （⚠️ 旧件写「一旦按 Q3 调整」**前提陈旧** —— Q3 **已定案**（16 KiB）⇒ 该风险**当前不成立**，
    `static_assert` 仍值得补：防**后续**改容量时静默错位）。
  · **ADR-086 §6 残留 ①「写穿可见性无 SoC 端到端判据」** —— 本批**不改变**它（§三 3.2⑥）
    ⇒ ⇒ 归档时 MUST 如实保留该残留；**MUST NOT** 声称 AC3 已端到端验收。
  · **ADR-086 自身的审查欠账**（`ADR-086:145-153`）⇒ 第 0 步补做 ⇒ **MUST 在归档前**闭合。
  · **critic 预算已用尽**（本 change 2/2）⇒ 本件 rev2 **未再送审** ⇒ 靠 §附录 A 自证 + 用户复核收口。
  · **探针源码在 `/tmp/opencode/`**（本机仍在 · 但属会话作用域）⇒ ⇒ **规格自足**（§三）⇒ 探针仅作参考。
  · 本仓**无** `.rddf/commit-gate.json` ⇒ 提交面无机器门禁 ⇒ 仍按纪律逐路径 add。
```

---

## 附录 A：本次修订的自证闭合表（19 条 · 替代已用尽的 critic 轮次）

| # | 类别 | 旧件位置 | 修订落点（rev2） | 闭合方式 |
|---|---|---|---|---|
| **B1** | BLOCKER | `:79-82` 修法方向 + `:87-96` + `:131` | §二【修法】改为**不变量 + 形态矩阵四格 + 两条禁令**（禁令② 明文禁止改既有期望值）+ 参考实现 + **排除**「`aw_fire` 时直接 = `aw_off`」 | 给出可判定的判据（而非写法）+ 写明打红既有 J1 的机制与禁令 |
| **B2** | BLOCKER | `:87-96` | §三 **3.1-B**：**非零偏移 0x40** + **读→异拍写→再读** 三步 + `rd_count == 4` 断言 + 明写「MUST NOT 复用 `kReadOff`」 | 三种实现（未修 / 半修 / 正确）各自的期望值已列出 |
| **B3** | BLOCKER | `:98-105` | §三 **3.2** ④⑤：终值计数**手推** + parity 只作跨后端一致性 + 明写「parity 对 F1 恒绿」 | 判别力来源与 parity 分离；矛盾（§六 vs §三）消除 |
| **B4** | BLOCKER | `:102-103` + `:171-172` | §三 **3.2** ⑥（**路径 A**：不主张 SoC 级写穿可见性 · AC3 仍归组件级）+ §五 第 7 步 + 完成门 **G12** | 与 `ADR-086:103-104` / `:137` / `design.md:87` 三处口径一致；§六 与 §三 取一致表述 |
| **S1** | SHOULD_FIX | `:114-126` | §四 改为 **R1–R8**（补 `tasks.md:167` / `:172`）+ 全体数值改「**修后实测**」+ 明写「禁抄修前值」 | 清单完整（8 处）+ 目标值不会过期 |
| **S2** | SHOULD_FIX | `:107-112` | §三 **3.3** 拆为 ⓐ 半修负向对照 / ⓑ **M1** / ⓒ **M7**（F1 回归变异） | 变异编号与记录一一对应 |
| **S3** | SHOULD_FIX | `:163-165` | §六「单 outstanding」条**全面订正**：真洞 = **同拍 AW+AR 双接受**；含 mux 写优先后果 + D2 违反 + 生产不可达论证 + 处置（不修 + 登记 + 不加判据） | 机制描述与实现一致；处置落到第 0 步 |
| **S4** | SHOULD_FIX | `:128-149` | §五 新增 **完成门 G1–G12**（12 条可勾选机判项） | 「修完算完成」有机判清单 |
| **N1** | NIT | `:27` | §一 明确「620/2 是**文件总数**；新用例 = **每后端 310 断言**」+ §四 明写「禁抄 620÷2」 | 口径正确 |
| **N2** | NIT | `:51` | §二【机制】改为 `:196 w_index` / `:197 stamp.write` | 引用精确 |
| **N3** | NIT | `:56` + 附表 | §二【生产链路】拆成 `:299-302`（`w_hold` 声明 + `w_valid <<= w_hold`）与 **`:307-308`**（`w_hold->next = select(aw_fire, …)`） | 引用精确（结论不变） |
| **N4** | NIT | `:77` | **不改正文**，并在附录 B 记「`:43` 引用经 critic 逐行复核**正确**；metis 的 off-by-one 指控不成立」 | 已裁决 |
| **N5** | NIT | `:5` | §一 保留 critic 轮次 1 的「1B+3S+3N」摘要；§三 3.3 / §四 R7 / §六 逐条给出其处置落点 | 6 条处置有归属 |
| **M-A** | metis 增量 | §六 Q3 条 | §六 该条改写为「Q3 **已定案** ⇒ 风险当前不成立；`static_assert` 仍值得补（防后续改容量）」 | 前提陈旧已订正 |
| **M-B** | metis 增量 | §三 3.1「照着写即可重建」 | §三 3.1-A 新增 **采样纪律** 4 条（`eval_combinational` 先于采样 / 组合观测面 / 先采样后 tick / 首拍循环前驱动）+ 头部与 §六 注明「规格自足 · 探针仅参考」 | 过度承诺已收回 |
| **X-1** | 自核新增 | —— | §四 **R8**（`tasks.md:208` T4.1 勾选**不成立** ⇒ 撤销并重做）+ §一 提示 | 新发现的漂移已登记 |
| **X-2** | 自核新增 | §五 step 6 | §五 第 5 步列出**回填落点 3 处 + 母 improvement**（并订正 `tasks.md:221` 的「C-B5b」别名） | 落点可执行 |
| **X-3** | 自核新增 | `:6` | 头部 + §六 注明探针现状（本机仍在 · 会话作用域 · 规格自足） | 可执行性边界明确 |
| **X-4** | 自核新增 | —— | 头部 + §六 注明 **critic 预算 2/2 已用尽** ⇒ rev2 未再送审 ⇒ 以本表 + 用户复核收口 | 收口路径明确 |
| **X-5** | **执行期新发现**（三段链均未覆盖）| rev2 初稿 §三 3.2②「预载读 → store → 再读」 | ① 订正为「SoC 级固件 **MUST NOT** 预载同一行」（D-L1 写命中更新自己的副本 ⇒ 读回命中 D-L1 ⇒ **掩盖** L2 缺陷 ⇒ 恒绿）⇒ 三步形态**只**归组件级（J8）② §三 3.2 补**实测固件**（`full_soc_dram_store_program.h` · 8 字）与**手推终值**（写回 **5** vs 失败 **4**）③ §三 3.1 补判据**落名**（`J7` / `J8`） | 三段链之外的**第四类**缺口（三者都只审「交接件写没写对」，没审「判据**能不能**在真实链路上判别」）⇒ 已订正并记录 |

---

## 附录 A′：执行期实测记录（2026-12-07 · b4 批 · 本会话完成）

| 阶段 | 实测结果 |
|---|---|
| **P1 red-first**（组件级）| 未修树 `de8a77e3` 上：`J7` 在 `:587` 红（`write[0] addr=0x0` vs 期望 `0x40`）· `J8` 在 `:671` 红（读回 `0xA0000010` = 陈旧行）· J1–J6 全绿（50 断言通过）|
| **P1 red-first**（SoC 级）| 未修树上：新 TEST_CASE 的 **300 条 parity 断言全绿**，只有**终值计数**那 2 条红（`4 == 5`）⇒ ⇒ **实测确认 parity 对 F1 结构性恒绿**（rev2 §三 3.2⑤ 的论点）|
| **P2 修 F1** | 改**唯一源** `full_soc_l2.h:189-190`（18 行 diff）⇒ 组件级 **65 断言 / 5 用例全绿** + SoC 级 **930 断言 / 3 用例全绿**；形态矩阵四格（M-A/M-B/M-C/M-D）全绿 ⇒ **既有 J1（同拍）未回归** ⇒ 排除「`aw_fire` 时直接 = `aw_off`」写法 |
| **P3 判别力** | ⓐ 半修（源不修 + 只把 `mem_addr` 改成 `aw_off`）⇒ **J1 / J7 / J8** 红（`:372`/`:587`/`:671`）ⓑ **M1** ⇒ **J4 + J8** 红（`:442`/`:671`）ⓒ **M7**（去 `aw_fire` 锁存项）⇒ **J7 + J8** 红而 **J1 绿**（生产形态专属）⇒ 三条各自**还原 → 全量重建 → 复绿** |
| **P4 登记面** | R1（CHANGELOG b2/b3 条目订正 + 新增 b4 条目）· R2（AGENTS.md 两处锚点注释）· R5/R6/R7（tasks.md 变异条数 / 断言数 / T2.4 计数）· **R8**（`tasks.md` **T4.1 撤销勾选 → 同批订正 → 重勾**）· R4（roadmap G4 行的 dangling commit `48934cdb` → `de8a77e3`）· R3（registry 两行重算：`test_full_soc_l2` **0.265 → 0.65 s** + `test_full_soc_dual_parity` **33 → 110.33 s**）⇒ ⇒ **共 9 处**（不是 8 处 —— 新增第 9 处 = `dual_parity` 的实测值）|
| **P5 全量回归** | `cmake --build build -j$(nproc)`（1m47s · 0 error）→ `ctest --test-dir build -LE perf` = **288/288 全 Passed · 0 失败**（⚠️ 因 shell 单次上限 3600 s ⇒ 拆两段：第 1–283 条 + `-I 284,288` 补 5 条 ⇒ **合起来覆盖全部 288 条 · 无跳过**）⇒ 护栏：`verify_examples_rtl_sim` **PASS(20)** · `run_all_ported_tests` **30/0/0** · `verify_test_counts` / `verify_runtime_budget_registry` / `gen_product_lines --check` / `verify_product_lines` / `verify_openspec_delta` / `verify_openspec_purpose` / `verify_docs_links` / `verify_public_api_visibility` / `verify_agents_size` / `verify_roadmap_fragments` / `verify_port_naming` / `verify_rst_n_wiring` **全 exit 0** |


---

## 附录 B：本件的生成依据（可复核）

| 项 | 证据 |
|---|---|
| F1 的机制与**唯一源** | `examples/riscv-full-soc/src/full_soc_l2.h:148` / `:184` / `:189-190` / `:196` / `:197` / `:284-285`（逐行读码 + `grep w_addr` 全文件消费点普查）|
| F1 的生产链路必异拍 | `include/cpu/cache/d_cache_sync.h:299-302`（`w_hold` 寄存器 ⇒ W 晚一拍）· `:307-308`（`w_hold->next`）· `examples/riscv-full/src/rv32i_full_core_top.h:451-452` · `examples/riscv-full-soc/src/rv32i_full_soc_top.h:452` / `:640` · `include/axi4/axi_interconnect_4x4.h:579-580` |
| L2 两种形态都被接受 | `full_soc_l2.h:175` `w_ready = (w_active | aw_fire) & !b_valid` |
| F1 的实测 | 3 个仓外探针（`/tmp/opencode/probe_l2_write.cpp` / `probe_soc_storecount.cpp` / `probe_verifier_write_shape.cpp`）· 组件级同拍 0x40 / 异拍 0x0 · SoC 级写 DRAM+0x40 ⇒ 读 0x40 不成立、读 0x00 成立 |
| 修法候选的语义模型实测 | `/tmp/opencode/probe_fix_variants.cpp`（三候选 × 三场景）· A 现状（异拍单 beat = 0x0 ✗）· B 朴素锁存（同拍 4-beat = 0x40,0x40,0x44,0x48 ✗ ⇒ **打红既有 J1**）· C 完备（三场景全 ✓）|
| 组件头注释 | `full_soc_l2.h:43`（写：AW 握手后逐拍收 W ⇒ 逐拍写穿到 DRAM）· `:47`（单 outstanding：写 / 读 / B 应答三者互斥）—— **critic 逐行复核正确** |
| 判据面 | `test_full_soc_l2.cpp`（`:66` kWriteOff=0x40 · `:72` kReadOff=0x00 · `:89-93` 组合观测面 · `:249` read_line(off 参数) · `:274` drive_idle · `:301-379` J1（`:315` 同拍注释 · `:316` aw_addr · `:318` aw_len=3 · `:335` eval_combinational · `:372` 落点期望）· `:384-446` J2/J3/J4（`:417` aw_addr=kReadOff · `:439` 再读）· `:448-457` J6）· `:16`/`:60`/`:106` pattern 规则（`0xA000_0000 + 字下标`）|
| SoC 级判据面 | `full_soc_dram_program.h`（`:23`/`:27` bne · `:25`/`:29` D-TCM store · `:34-35` 手推写回 8 / store 2 · `:37-38` 失败路径终值 7）· `test_full_soc_dual_parity.cpp:80-89`（根端口 **3** 个可变量）|
| 决策面 | `docs/adr/ADR-086-full-line-l2-dram-address-semantics.md`（D2 `:60` · D3 `:66` · 后果章 `:103-104` · §6 残留① `:137` · §7 审查降级 `:145-153`）· `openspec/changes/rv32i-full-l2-dram-2026-12/{proposal.md（AC3 `:60-62` / AC5 `:65-67` / AC6 `:68-69` / AC8 `:73`）,design.md:87, tasks.md:147/:167/:172/:201/:208/:221}` |
| 验收判定（轮次 1/3）| `.rddf/reviews/rv32i-full-l2-dram-2026-12-verify.md`（本会话 verifier 面产出 · **未提交** ⇒ 落库时与本件一起提交）|
| 架构面审稿 | critic（profile=build）= REJECT · 1 BLOCKER + 3 SHOULD_FIX + 3 NITS（对 `de8a77e3`）|
| 本件的审稿 | metis（gap 分析）→ oracle（判定 **REJECT** · R1–R9）→ **critic（判定 REJECT · 4 BLOCKER + 4 SHOULD_FIX + 5 NIT**）⇒ 归并后 19 条 ⇒ 见 §附录 A · ⚠️ **critic 预算 2/2 已用尽** ⇒ 本件未再送审 |
| 登记面漂移（8 处）| `docs/CHANGELOG.md:17` / `:19` · `AGENTS.md:480` / `:556` · `.rddf/checks/runtime-budget-registry.tsv:50` · `.rddf/roadmap/full-line-acceptance-track-2026-12.md:97` · `tasks.md:167` / `:172` / `:201`（+ `:208` T4.1 勾选）· 编号撞名依据 = 同文件 `:57-65`（G0–G8）|
| 回填落点 | `.rddf/roadmap/soc-bus-changes-2026-11.md:39` / `:359`（C-B5b = C-B6 别名见 `:38`）· `.rddf/roadmap/full-line-acceptance-track-2026-12.md:97` / `:99` · 母 improvement `.rddf/improvements/rv32i-soc-platform-2026-11.md`（S4c-3a 写法）|
| 当前全绿基线 | `ctest --test-dir build -LE perf` = 288/288（2688.58 s · exit 0）· `verify_examples_rtl_sim` = PASS(20) · 另 7 条护栏 exit 0 |
