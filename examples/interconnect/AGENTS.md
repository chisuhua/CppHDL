# examples/interconnect — 通用互连层真实协议示例集（ADR-095）

## 目录/文件角色

每个协议一个子目录 `examples/interconnect/<proto>/`：

- `<proto>_example_top.h` —— 设计定义（**无 `main`**）：实例化 `include/interconnect/proto/<proto>/**`
  适配器 + L1 Core / 通道 FIFO，顶层端口具名平铺（ADR-042 D5）；`rst_n` 留 wrapper 根级。
- `tb_<proto>_example.cpp` —— 激励驱动（**含 `main`**）：
  - 默认（无参）：C++ 侧验证，手推期望断言 → `RESULT: checks=N fails=0`（失败非零退出）；
  - `--emit-rtl --out <dir>`：RTL 发射模式（复用 `include/rtl_emit/cli.h` 的
    `strip_mode_flags` + `require_out_dir` + `run_emit_cli`；缺 `--out`/未知参数 exit 2）。
- 禁止 `TEST_CASE` 与 `examples/interconnect/tests/`（测试判据归 `tests/`，ADR-095 D3）。

## 协议清单（12）

| 协议 | 子目录 | 备注 |
|---|---|---|
| AXI4 Full | `axi4_full/` | 标准 AMBA Ports（无 `wid` / `awlen,arlen` 8 位 / `awprot,arprot` 3 位）；W-before-AW skid |
| AXI4-Lite | `axi4_lite/` | 单拍退化；`awsize/arsize` 转接；窄传 SlaveErr |
| AXI4-Stream | `axi4_stream/` | TLAST 强制；StreamLink 既有适配器 |
| APB | `apb/` | 共享总线；SETUP→ACCESS 两相；响应保持；`PSLVERR→SlaveErr` |
| Wishbone classic | `wishbone_classic/` | 单拍；`ack/err/rty` 映射 |
| Wishbone pipelined | `wishbone_pipelined/` | 单拍按序；`stall` 流控 |
| AHB-Lite | `ahb_lite/` | 两相时序；`HREADY` 反压；非法 HTRANS/HBURST/HSIZE ⇒ ERROR |
| Avalon-MM | `avalon_mm/` | `waitrequest` 反压；`response` 映射 |
| TileLink TL-UL | `tilelink_ul/` | 单拍 A/D；`a_size` 换算；非法参数 ⇒ `Denied` |
| TileLink TL-UH | `tilelink_uh/` | 多拍 A/D；`a_size ↔ size+len` |
| TileLink TL-C | `tilelink_c/` | **仅协议层** A–E 通道视图 + 点对点独立通道链路（不含一致性/credit/retry） |
| CHI | `chi/` | **仅协议层** REQ/RSP/SNP/DAT 通道视图 + 点对点链路（不含一致性/链路层） |

## 构建与运行

```bash
cmake --build build --target all-examples -j$(nproc)
./build/examples/interconnect/tb_ic_axi4_full_example      # 默认验证 → RESULT: checks=N fails=0
./build/examples/interconnect/tb_ic_apb_example --emit-rtl --out /tmp/rtl_apb   # RTL 发射
bash scripts/verify_examples_interconnect_emit.sh            # emit-only smoke（含 --self-test）
```

## 登记与守恒

- `examples/CMakeLists.txt` 的 `CH_TRACKED_EXAMPLE_TARGETS`（`tb_ic_<proto>_example`）；
- `.rddf/checks/examples-rtl-sim-exclusions.tsv` 逐行落选登记（原因 = 协议接口轻量示例；
  归位条件 = 升级产品面时按 ADR-074 补齐 `.verif`/`.sv` 四件套）；
- `examples/.non-product-lines` 已登记 `examples/interconnect`；
- 不登记 `.rddf/checks/examples-rtl-sim-targets.tsv`；不接 `.verif` / 生成 `.sv` 两形态等式。
