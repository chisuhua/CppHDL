# noc-routing-layer Design

## 1. 端口名探针结论（Task 1 前置）

- 探针：`__io(ch_in<ch_bool> rst_n{"rst_n"}; ProbePorts ports;)`，其中 `ProbePorts` 成员以字面名构造（`p0_in_valid{"p0_in_valid"}` 等）。
- 实测（`tests/test_noc_router.cpp`，用例 `[noc][probe][ports]`，2026-12-27）：产物端口名保持内层构造名，**无 `ports_` 前缀化**（`top_p0_in_valid` ... `top_rst_n`，无 `ports_` / `unnamed_`）。
- 结论：`Route::Ports` 采用「内层字面名 = `p{i}_in_valid/p{i}_in_payload/p{i}_in_ready/p{i}_out_valid/p{i}_out_payload/p{i}_out_ready`」形态；`NocRouter` 的 `__io` 直接放 `Route::Ports ports;` 成员即可得到精确 `p{i}_*` 端口名。`NocMesh2D` 本地口同理用 `l{n}_*` 字面名。

## 2. 几何 ↔ `DST_W` 选型表（`kDstWidth = compute_idx_width(W*H)`）

| 几何 | W*H | `kDstWidth=compute_idx_width(W*H)` | 说明 |
|---|---:|---:|---|
| 1×1 | 1 | 1 | `compute_idx_width(1)=1`（退化） |
| 1×2 / 2×1 | 2 | 1 | 2 幂节点数，全编码合法 |
| 2×2 | 4 | 2 | 2 幂节点数 |
| 3×2 | 6 | 3 | **非 2 幂**（越界 drain 只在此类几何测：`dst=W*H=6`、`2^DST_W-1=7`） |
| 4×4 | 16 | 4 | 2 幂节点数 |

测试 payload 的 `DST_W` 与 `Route::kDstWidth` 一致（`static_assert` 强制）。

## 3. 端口名对照表

- router（`NocRouter<Payload, Route>`，`DEG=Route::kDEG`）：`rst_n` + `p{i}_in_valid/p{i}_in_payload/p{i}_in_ready/p{i}_out_valid/p{i}_out_payload/p{i}_out_ready`，`i ∈ [0,DEG)`，共 `1 + 6*DEG` 根。
- mesh（`NocMesh2D<W,H,Payload>`）：`rst_n` + 每节点 `n=y*W+x` 的本地口 `l{n}_in_valid/l{n}_in_payload/l{n}_in_ready/l{n}_out_valid/l{n}_out_payload/l{n}_out_ready`，共 `1 + 6*W*H` 根；无 `unnamed_*`。
- 方向口内部连接（不暴露根端口）：`E(1)↔W(2)`、`N(3)↔S(4)`；边界方向口 tie-off（`in_valid=0`、`in_payload=0`、`out_ready=1`，真实位宽）。

## 4. 本地口命名与 node_id

- `node_id(x,y) = y*W + x`，地址空间 `[0, W*H)`；`Mesh2DXY` 端口序 `0=本地,1=E,2=W,3=N,4=S`（`kLocalPort=0, kDropPort=kDEG`）。
- `node_id == Route::kNodeCount` ⇒ `describe()` 抛 `CHFATAL_EXCEPTION`；`kNodeCount-1` 合法。

## 5. 任务依赖与中间可编译点

1. Task 1（本文件）端口名探针 → 定稿 `Route::Ports` / `LocalPortsView` 命名。
2. Task 2 `route.h` + `mesh_2d_xy.h`（纯模板/constexpr，无 Component）→ 穷举等价/compile_fail 可先编译。
3. Task 4 `noc_router_core.h` + `noc_router.h` → router DUT 可编译运行。
4. Task 6 `noc_mesh_2d.h` + `noc.h` → mesh DUT 可编译运行。
5. Task 3 护栏脚本（与实现并行，登记在 Task 9）。
6. Task 7/8 判据 + 变异；Task 9 登记/锚点；Task 10 全量验证。

## 6. 复位 / 越界 / 反压语义（实现契约）

- 复位：`rst_n` 低有效同步清零 FIFO/锁/ptr；复位期 `out_valid=0`、`in_ready=0`；中途复位丢弃在途包。
- 越界 drain：`dst` 不在 `[0,W*H)`（含 `W*H` 与 `2^DST_W-1`）⇒ 队首逐 beat drain，不向任何输出口发请求，不占仲裁/锁，不发错误应答；并发合法包不受扰动。
- 反压：`in_ready` 仅由寄存 count（与 rst_n）派生，不组合依赖下游 `out_ready`/仲裁；`out_valid` 不组合依赖 `out_ready`；每 FIFO 恰调一次 `stream_fifo_connect_ready`，禁二次写 ready。
- 全驱动：每拍每个 `ch_out` 均有确定值；无效拍 `out_valid=0` 且 `out_payload=0`。

## 7. 变异记录（Task 8 · 判别变异自证）

逐条：改 `include/noc/noc_router_core.h` 一行（原始备份 `/tmp/opencode/noc_router_core.h.orig`）→ 重建 `test_noc_router`（`nice -n 10 cmake --build build --target test_noc_router -j"$($HOME/.config/opencode/scripts/build-budget.sh)"`，**0 error**）→ 目标用例转红 → `cp` 还原 + `diff -q` **逐字节一致** → 重建 → 全量 interpreter 用例复绿（3218 断言 / 14 用例）。

| # | 变异（行） | 原式 → 变异式 | 转红项（interpreter） | 还原/重建/复绿 |
|---|---|---|---|---|
| M1 | `next_locked[o]`（L185） | `!last_fire & (locked_o \| out_valid)` → `!last_fire & out_valid & !out_ready`（仅 present_na 置锁） | V8 场景 ①/②：`out_p<1> == a_body` 失败（`18865 != 17826`，第 75 断言） | 逐字节一致 · 重建 0 error · 全绿 |
| M2 | `next_locked[o]`（L185） | `!last_fire & (locked_o \| out_valid)` → `!last_fire & out_valid`（out_valid==0 清锁） | V8 场景 ②：`out_p<1> == a_body` 失败（`18897 != 17858`，第 85 断言） | 逐字节一致 · 重建 0 error · 全绿 |
| M3 | `pop_en`（L193–196） | `out_valid & (cur_owner==i) & out_ready` → `out_valid & out_ready`（去 sel_owner==i 门控） | V8 场景 ③：`out_v<1> == 1` 失败（`0 == 1`，第 43 断言） | 逐字节一致 · 重建 0 error · 全绿 |
| M4 | `ptr` 更新（L224–225） | `select(last_fire, next_ptr, ptr_o)` → `ptr_o`（指针不推进） | V9 公平：`delta <= 5` 失败（`120 <= 5`，第 1915 断言） | 逐字节一致 · 重建 0 error · 全绿 |
| M5 | `ptr` 更新（L224–225） | `select(last_fire, next_ptr, ptr_o)` → `next_ptr`（指针每拍改写/空转） | V9 指针空闲检查：p0/p1 同竞时 `out_p<1> == b0` 失败（`16865 != 16864`，第 96 断言） | 逐字节一致 · 重建 0 error · 全绿 |
| M6 | `sel[i]`（L131） | `Route::select_port` 结果把 `sel==Route::kLocalPort` 强制映射到 `0`（硬编码 kLocalPort=0） | V5 toy Route：`out_v<2> == 1` 失败（`0 == 1`，第 9 断言） | 逐字节一致 · 重建 0 error · 全绿 |
| M7 | `sel[i]`（L131） | `Route::select_port` 结果交换 port 1↔2（硬编码 mesh 端口序） | V8 单拍路由：`out_v<1> == 1` 失败（`0 == 1`，第 12 断言） | 逐字节一致 · 重建 0 error · 全绿 |

## 8. 证据表（Task 8/10 填写）

| 判据 | 观测点 | 复现命令 | 输出摘要 |
|---|---|---|---|
| V6 端口表（扁平+层次） | `NocRouter` kDEG=5/3（含 toy）、`NocMesh2D` 2×2、PartialHost 2×1：顶层端口名集 + 逐根位宽 == 手推集；无 `unnamed_*`；层次化（含 ForceLayer 4 子 module）；Verilator `--lint-only --top-module top` | `./build/tests/test_noc_router "[noc][ports]"` | `All tests passed (371+ assertions)`（扁平/层次/分层/lint 全绿） |
| V8 wormhole/framing | 单拍/背靠背包/全双工/复位丢包/无效拍清零 + 三判别场景（① 直通头拍后插竞争者 ② 包内空泡竞争者持续请求 ③ 败者不弹 FIFO） | `./build/tests/test_noc_router "[suite]~*verilator*"` | 全绿（契约 suite；变异 M1–M3/M7 均转红） |
| V9 hop-local 公平 | `ΔC_o ≤ kDEG=5`（120 拍：5 输入含 p2 多拍在途锁 + p4 间歇第三者；单 outstanding 逐 beat 记账 `C_o(t_fire)-C_o(t_start)`）+ 指针空闲 4 拍后 p0/p1 竞态 | 同上 | 全绿；`max_delta ≤ 5`；`delivered == accepted`；变异 M4/M5 转红 |
| V10 CDG 无环 | host 标量 `route_port` 全 dst 路径模拟建方向级图（LinkIn/LocalIn/Eject/Drop）+ 边界非法出边；`Mesh2DXY` 2×2/3×2/1×2/2×1/1×1 无环；毒化 `CyclicRoute`/`BoundaryBadRoute` 必须红 | `./build/tests/test_noc_router "[cdg]"` | 全绿（`REQUIRE_FALSE` 毒化两例均红） |
| A11 首期范围 | 剥注释后 `include/noc/**/*.h` + `include/noc.h` 无 `vc_id|credit|qos|adaptive` | `python3 -c '...'`（见下） | `files=6 hits=0 []` |
| 编译守卫 | 3 负例 TU（`W_TOTAL_GT_64`/`DST_WIDTH_MISMATCH`/`NODE_COUNT_EXCEEDS_DST_W`）+ 正例（含 `W_total==64` 边界） | `ctest --test-dir build -R "noc.*compile" --output-on-failure` | 4/4 passed |
| 变异自证 | 7 条变异（§7） | 重建 + 目标用例 + 还原 `diff -q` + 重建全量 | 7/7 RED → 逐字节还原 → 全绿（3218 断言） |

A11 范围扫描命令：

```bash
python3 - <<'PY'
import pathlib, re
hits=[]
files=sorted(pathlib.Path('include/noc').rglob('*.h'))+[pathlib.Path('include/noc.h')]
for f in files:
    t=f.read_text(encoding='utf-8', errors='ignore')
    t=re.sub(r'/\*.*?\*/',' ',t,flags=re.S)
    t=re.sub(r'//[^\n]*',' ',t)
    for m in re.finditer(r'vc_id|credit|qos|adaptive', t):
        hits.append((str(f), m.group(0)))
print('files=%d hits=%d' % (len(files), len(hits)), hits)
PY
```
输出：`files=6 hits=0 []`。

