# tasks · `rv32i-i-l1-ready-semantics-correction-2026-11`

> 顺序：**C1（spec delta）→ C4/C5（人读载体）→ C2/C3（dated 订正段）→ 验证**
> 理由：delta 先写好口径，人读载体照它改；dated 订正段最后写（它要引用「已订正后的口径」）。

## T1 —— spec delta（`rv32i-i-l1-timing`）

- [x] T1.1 写 `specs/rv32i-i-l1-timing/spec.md` 的 `## MODIFIED Requirements`：Req 2（命中延迟）+ Req 3（就绪语义）
- [x] T1.2 `openspec validate rv32i-i-l1-ready-semantics-correction-2026-11 --strict` ⇒ exit 0
- [x] T1.3 `bash scripts/verify_openspec_delta.sh rv32i-i-l1-ready-semantics-correction-2026-11` ⇒ 绿
      （重点 R3：两条 MODIFIED 的**标题逐字** == 主 spec）

## T2 —— 人读载体（代码注释 + AGENTS）

- [x] T2.1 `include/cpu/cache/i_cache_sync.h` 头注释（`:37-41` 的 ④ 段、`:80` 的 miss 行、`:278-281` 的
      `Ready / Miss / Data` 段）统一为「`ready` = 数据此刻可用 · 与 `data` 同拍 · 请求拍 T ⇒ T+1 / T+N」
- [x] T2.2 `include/cpu/AGENTS.md` 的 KEY FILES 行（I-Cache）同口径
- [x] T2.3 复核 `include/cpu/AGENTS.md:7` 的 `**30 headers, NNNN lines**` 计数（只改注释行 ⇒ 行数可能不变；
      若变 MUST 同步）
- [x] T2.4 `git diff include/cpu/cache/i_cache_sync.h` 逐行核对 ⇒ **只含注释行**（AC3）

## T3 —— dated 订正段（归档件 + 已签批 ADR）

- [x] T3.1 `openspec/changes/archive/2026-11-29-rv32i-i-l1-axi-full-2026-11/design.md` 末尾追加
      「dated 订正（2026-11-29 · X-1）」段：点名 §5.2 的 `ready`/`data` 拍序（原文引用 + 标注）+ 新口径
- [x] T3.2 `docs/adr/ADR-078-dual-product-lines-and-full-line-scope.md` §7.1 追加 dated 订正段
      （**不改 Status 行**、**不动决策条目**）

## T4 —— 残留清扫与验证

- [x] T4.1 残留 grep（proposal AC2 的命令）⇒ 零命中（例外：dated 订正段里的引号引用，逐条列出）
- [x] T4.2 `bash scripts/verify_docs_links.sh` ⇒ 绿
- [x] T4.3 `bash scripts/verify_input_port_additions.sh` / 其它与本变更无关的护栏 ⇒ 不跑（零端口 / 零实现改动）
- [x] T4.4 若 T2.3 改了 `include/cpu/AGENTS.md` 的行数计数 ⇒ 跑 `bash scripts/verify_no_duplicate_rv32i_headers.sh`
      （其 C5 判 AGENTS 与磁盘一致）
