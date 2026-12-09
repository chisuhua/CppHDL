# Proposal: `axi-interconnect-routing` 适用对象段（`## Purpose`）的手工补写载体

> **配套 change**：`stream-bus-composition-2026-12`（承载 3 条 MODIFIED delta）
> **架构依据**：`docs/adr/ADR-087-stream-bus-composition.md` D7 第 2 条 role 3

## Why

主 spec `openspec/specs/axi-interconnect-routing/spec.md` 的 `## Purpose` 内适用对象段（约 `:12-16`）
当前只列 **3 个**互连组件。本 ADR 引入第 4 个（通用 stream 路由引擎）后，该段 MUST 补登记新组件。

⚠️ **技术约束**：openspec 的 change delta **不包含 `## Purpose`**（它不会被 `openspec archive` 合并）⇒
改不了已存在 capability 的 Purpose ⇒ 只能**归档后手工**补写。而承载 `## Requirements` 内 MODIFIED delta 的
change **必须**正常合并 spec ⇒ 两个通道互斥 ⇒ **MUST 拆成两个 change**：
- 本 change（**skip_specs: true** · 零 spec 合并 · Purpose 专用）；
- `stream-bus-composition-2026-12`（**不带** skip_specs · 承载 3 条 MODIFIED）。

⚠️ **无护栏抓落空**：`scripts/verify_openspec_delta.sh` R1–R4 **不检查** skip_specs 与 specs/ 共存 ⇒
若把 MODIFIED 塞进本 change 会静默不合并 ⇒ 故本 change **无 `specs/` 目录**。

## What Changes

- 归档**之后**，在主 spec `## Purpose` 的适用对象段补一行：通用 stream 路由引擎（`include/axi4/` 新头）
  为第 4 个适用互连组件；管辖口径按其薄 wrapper 的端口结构体形态（`prefix + 成员名`）。
- **不在**本 change 内改 `## Requirements`（那属于 `stream-bus-composition-2026-12`）。

## 目标 / 非目标

- 目标：Purpose 适用对象段与 ADR-087 对齐（第 4 个互连登记）。
- 非目标：不改任何 `## Requirements`；不引入代码。

## 验证

- [ ] 归档后主 spec `## Purpose` 段含第 4 个互连组件（可 grep：`stream 路由引擎` / 新头名）。
- [ ] 本 change **无** `specs/` 目录、`skip_specs: true`（避免 MODIFIED 静默不合并）。

## 执行顺序

1. 先 `stream-bus-composition-2026-12` 落地并归档（MODIFIED 合并进主 spec）；
2. 再本 change 归档（skip_specs）；
3. 归档后手工补 `## Purpose` 适用对象段。

## 用户可见变更

- **主 spec 文档面**：`openspec/specs/axi-interconnect-routing/spec.md` 的 `## Purpose` 适用对象段补第 4 个互连组件
  （通用 stream 路由引擎 `EngineMS` + 端口结构体 + Lite adapter · ADR-087）；管辖口径 = 端口结构体形态（`前缀 + 成员名`）。
- **无代码改动 / 无 `## Requirements` 改动**（本 change 零 spec 合并，仅归档后手工补 Purpose）。
