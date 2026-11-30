# ModelForge 1.0.2

发布日期：2026-11-30
上一个正式版本：[1.0.1](https://github.com/Lynx3211463259/ModelForge/releases/tag/v1.0.1)
完整提交范围：`v1.0.1..v1.0.2`

这是一个正式版本（stable）。默认更新通道即可收到；Windows / Linux / macOS / Android / openEuler 共 9 个 ZIP，并附 `SHA256SUMS.txt`。

## 新增功能

- **产物交付闭环**：转换完成后自动登记产物，支持 SHA256 校验、ZIP 归档（GGUF + 报告 + 校验和）、下载、失败重试与状态通知；异常记录保留可重试。
- **模型库批量操作与空间视图**：多选、批量标签 / 移动 / 删除（回收站优先），并可按目录、体积区间或标签聚合统计空间占用。
- **imatrix 校准与 IQ 量化**：新增 CALIBRATING 阶段，可复用已有 `.imatrix` 或从校准文本现场生成，量化自动附加 `--imatrix`；校准产物登记到交付页。
- **GGUF 元数据安全编辑**：对已存在的固定长度标量字段提供备份、干运行、写后校验与回滚；长度可变字段与张量重写仍未开放。
- **存储分析与重复检测**：按大小分组并用快速指纹或全量 SHA256 确认重复，展示可回收空间、目录占用与孤儿 GGUF。
- **任务挂起 / 恢复**：Windows 挂起子进程线程，POSIX 使用 SIGSTOP / SIGCONT；恢复后继续当前阶段。

## 修复与变更

- 量化方案下拉框显示基于当前模型动态计算的预计输出体积，以及占“不量化”基准的百分比；数据不足时明确提示，不显示固定数值。
- 修复点击“浏览”后文件/目录选择器被宿主弹窗遮挡的问题：弹窗共享层级栈，Esc 只关闭最上层，焦点与滚动锁正确恢复。
- 修复预发布版本资产名匹配（`ASSET_NOT_FOUND`）。
- 项目不再包含 iOS 构建脚本、资源与文档；支持平台收敛为 Windows / Linux / macOS / Android / openEuler。
- 破坏性操作可配置 `X-Ops-Token` 与开关；所有新增能力均可在系统设置中配置默认参数与路径。

## 其他说明

- Windows 为本机构建与真实链路验证；POSIX 目标为交叉编译 / 链接与魔数校验，未在对应真机运行。
- macOS 产物未签名，分发前需自行 codesign + notarize。
- imatrix、重复检测与元数据编辑为启发式 / 受限能力，界面与发布说明均明确标注边界。

## Downloads

<!-- DOWNLOADS:START -->
Choose the archive for your operating system and architecture. All builds are ZIP files.

### Windows

- [Windows x64 — portable](https://github.com/Lynx3211463259/ModelForge/releases/download/v1.0.2/ModelForge-1.0.2-win64.zip)

### macOS

- [macOS Apple Silicon (arm64)](https://github.com/Lynx3211463259/ModelForge/releases/download/v1.0.2/ModelForge-1.0.2-macos-arm64.zip)
- [macOS Intel (x64)](https://github.com/Lynx3211463259/ModelForge/releases/download/v1.0.2/ModelForge-1.0.2-macos-x64.zip)

### Linux

- [Linux x64 (static musl)](https://github.com/Lynx3211463259/ModelForge/releases/download/v1.0.2/ModelForge-1.0.2-linux-x64.zip)
- [Linux arm64 (static musl)](https://github.com/Lynx3211463259/ModelForge/releases/download/v1.0.2/ModelForge-1.0.2-linux-arm64.zip)

### Android

- [Android arm64 (Termux)](https://github.com/Lynx3211463259/ModelForge/releases/download/v1.0.2/ModelForge-1.0.2-android-arm64.zip)
- [Android x64 (Termux)](https://github.com/Lynx3211463259/ModelForge/releases/download/v1.0.2/ModelForge-1.0.2-android-x64.zip)

### openEuler

- [openEuler x64 (static musl)](https://github.com/Lynx3211463259/ModelForge/releases/download/v1.0.2/ModelForge-1.0.2-openeuler-x64.zip)
- [openEuler arm64 (static musl)](https://github.com/Lynx3211463259/ModelForge/releases/download/v1.0.2/ModelForge-1.0.2-openeuler-arm64.zip)


Verify your download with `SHA256SUMS.txt` in the Assets section below.
<!-- DOWNLOADS:END -->
