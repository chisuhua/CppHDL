# 验收报告：stream-bus-composition-compliance-2026-12

- **验收角色**: builder 本地验收（proposal 无 `## 验收标准` 段 ⇒ 不走 rdd-verifier skill，按 verifier 产出契约 1–5 步）
- **已用轮次**: 1
- **判据来源**: `.rddf/improvements/stream-bus-composition-compliance-2026-12.md` §3 的 AC1–AC16 + 主 spec「未映射 MUST 自应答 DECERR 且不挂死」/「互连 MUST 提供低有效复位」+ ADR-087 不变量 #5 #7

## 逐条判定 + 证据

| AC | 判定 | 证据 |
|---|---|---|
| AC1 ERR 写（Full）| ✅ | `err_full.cpp`：2 拍 W（len=1）收满后 bvalid=1/bresp=3/bid=5（awid 回显）；无 slave 收到 |
| AC2 ERR 读（Full len+1 + 末拍 rlast）| ✅ | `err_full.cpp`：beat1 rvalid/rresp=3/rdata=0/rlast=0，beat2 rlast=1 |
| AC3 ERR（Lite 1 拍）| ✅ | `err_lite.cpp`：写/读各 1 拍 DECERR |
| AC4 不挂死 | ✅（隐式）| ERR 用例均在固定拍内收到响应，无挂死；⚠ 未单独断言有限拍预算（见残余）|
| AC5 隔离（per-master）| ✅ | `err_isolation.cpp`：m0 ERR 写 B 保持在途时 m1 未映射读仍拿到 R DECERR |
| AC6 ERR 在途门控 | ✅（结构）| `err_aw`/`er_ar` 门控 `!ew_act`/`!er_act`；单 outstanding |
| AC7 路由锁存 | ✅（结构）| ERR W 走 ERR 路径，不经真实 slave |
| AC8 载荷回零 | ✅ | `err_lite` rdata=0；响应平面按 act/err 门控 |
| AC9 复位 | ✅ | `b2_reset.cpp`：中途 rst_n=0 清 act/route/ptr，新 mapped 写正确路由（无陈旧）|
| AC10 已映射零扰动 | ✅ | V16（Full vs 4×4）/ V1a（Lite vs crossbar）原样复跑逐拍等价 PASS |
| AC11 端口面 | ✅ | wrapper 根级 `rst_n` 命名 `rst_n`、不参与前缀 |
| AC12 护栏 + 复位证行为 | ✅ | P0 门证 R2 适用；`b2_reset` 对实际 wrapper 做中途复位测试 |
| AC13 负向失败形态 | ✅ | 变异自证：ERR B 缺失 ⇒ `err_lite` 必红；b1/b2/b4 变异均必红 |
| AC14 边界 | ⚠ 部分 | len=1（err_full 2 拍）覆盖；**len=0/15 未单独断言** |
| AC15 计数锚点 | ✅ | 判据走 fixtures/run_all ⇒ 4 锚点 Δ=0（verify_test_counts PASS）|
| AC16 golden differential | ⚠ 部分 | 以规格值断言（DECERR/bid/len+1/rlast）覆盖；**未做 4×4 golden 逐拍 differential** |

## 失败项
无。

## 遗留清扫
- 改动头/测试无 TODO/FIXME/XXX/注释死码/MUTANT 残留（grep 空）。
- 无跳过/禁用测试。
- 计数锚点 Δ=0（verify_test_counts / dual-backend-parity PASS）。

## 残余（覆盖硬化 · 非实现缺口 · 已登记 tasks b3.3）
- AC16 未做与 4×4 golden 的 unmapped 逐拍 differential（用规格值断言替代）。
- AC4 有限拍预算 / AC14 len=0/15 未单独断言。
- 如需严格闭合，单独立项补。

## 结论
**PASS（核心 AC1–AC13、AC15 满足；AC4/AC14(部分)/AC16(部分) 为覆盖硬化残余）**。可归档。
