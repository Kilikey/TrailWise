# 报告与交付物 · 工作说明

> 本目录用于存放学校课程设计报告（`report.doc`）的底稿与素材。当前进度：**report.doc / report.docx / report.pdf 已生成（封面 + 目录 + 8 章 + 8 张截图，23 页）**；
> 用户手册、小论文草稿、周报、11 组实验（E1–E11）与验收走查已入库。剩余：学校官方模板（如有）与真实姓名/学号确认、5 人可用性测试、真实 AIGC 模型对比与最终提交包。

## 文件

| 文件 | 用途 | 状态 |
| --- | --- | --- |
| [`report.doc`](report.doc) | **课程设计报告最终文档**（Word 97-2003，封面 + 目录 + 8 章 + 8 张截图，含 D39 在线 DeepSeek 小助手） | 已生成（3.1 MB，Word 打开）；Word 统计 23 页 |
| [`report.docx`](report.docx) | 同内容可编辑版（python-docx 生成，Word 更新目录） | 已生成，便于继续改姓名/模板 |
| [`report.pdf`](report.pdf) | 预览/查版式（由 Word 导出） | 已生成，23 页 |
| [`report-draft.md`](report-draft.md) | 报告 8 章内容底稿（Markdown，含截图引用、E1–E11 实验表、数据字典） | 已更新为最终内容（1647 测试、小助手） |
| [`../用户手册.md`](../用户手册.md) | 用户手册（可作报告第 8 章 + `document` 交付物） | 已成稿，待可用性测试后微调 |
| [`../小论文.md`](../小论文.md) | ≥2 页 A4 小论文草稿（摘要/引言/方法/实验/结论/参考文献） | 已成稿，待排版定稿 |
| [`../weekly/2026-12-16.md`](../weekly/2026-12-16.md) | 周报 | 已填 |
| [`../可用性测试.md`](../可用性测试.md) | 5 人可用性测试任务卡与记录表 | **待执行** |
| [`../acceptance/`](../acceptance/README.md) | 验收走查、要求对照表、打包说明与截图 | 已有 |
| `TEMPLATE.md` | 计划书给的 8 章提纲 | 已有 |

## 最终提交包（按计划书 1.4）

```
姓名1-姓名2-姓名3/
├── report.doc        # 学校课程设计报告表：首页一页 + 正文；套用学校模板
├── run.exe           # 由 dist/travel.exe 复制/改名（含同级 data/ 与 Qt 运行库）
├── source_code/      # 源码（不含 build/dist 等大目录；或按老师要求）
└── document/         # 用户手册、小论文、实验报告、AI 使用记录等
```

- 打包脚本：[`tools/package_submission.ps1`](../../tools/package_submission.ps1)；中文目录数据读写已修复（`std::filesystem::u8path`），可用 `run.exe --check-load` 冒烟。
- 试跑打包目录 `D:\dev\release-test\...` 当前仍是占位 `report.doc`，**不能直接提交**；需换入最终 `report.doc` 与用户手册/小论文。

## 待补 / 下一步

1. **学校模板**：仓库里没有学校官方 `.doc/.dot` 模板（旧的 `report.doc` 只是 237 字节占位文件），当前 report 使用自制干净封面（8 章结构按 `TEMPLATE.md`）。如学校模板下发，把 `docs/report/report.docx` 的封面/页眉替换即可；真实姓名/学号请在提交前核对（目前为闭君耀、石同学、王同学）。
2. **小论文**：把 `../小论文.md` 排成 ≥2 页 A4 并定稿。
3. **可用性测试**：按 [`../可用性测试.md`](../可用性测试.md) 的任务卡找 5 位同学走 3 条流程，回填记录表并修问题。
4. **合规风险**：已修复（D27）：F12/F14 日记排序/推荐改用自研二叉堆 / `ds::topK`，`DiaryIndex` 去重改用自研堆排序，生产 `src/` 无 `std::sort`。
5. **AIGC**：真实外部模型 + 多模型对比需要 API key；当前仅本地兜底 + mock 验证。
6. **最终回归**：`build/test_core.exe`（1647 项）、`python tools/check_scenes.py`、3 条固定演示流程（搜索/路线/多点/日记/AIGC）；更新截图。
7. **提交包**：按上面目录打包；`run.exe` 用 `dist/` 整体（exe + data + Qt DLL），不要只放 exe；用 `--check-load` 在中文目录冒烟。

## 重新生成报告

```powershell
python tools\build_report_doc.py       # report-draft.md -> report.docx（封面/目录字段/表格/8 图）
powershell -File tools\build_report_word.ps1  # Word 更新字段，另存 report.doc + report.pdf
```

Word COM 版本已改为 `SaveAs2(..., 0)`（`SaveAs` 在新版 Word 上可能卡住）。本机 Word 在 `Fields.Update()`/保存后退出时偶尔会挂住；本次最终产物已由更新后的 `report.docx` 另存生成。如果重跑脚本卡住：结束 `WINWORD`、确认 `report.docx` 已更新，再在 Word 打开 `report.docx` 另存为 `.doc` 并导出 PDF 即可；生成后检查目录页码与封面姓名。

## 写作口径提醒（避免前后矛盾）

- 测试数：`test_core` **1647** 项；`check_scenes.py` 总体 PASS。
- 实验：E1–E11 全部入库，同一台机器（i5-11400H，6C/12T）重跑；E4–E7 绝对耗时已按该机器替换。不要再引用旧 AMD 机器数字。
- 压缩：真实 24 篇 Huffman 3,474 B（78.2%，1.278×）；LZSS 4,697 B（膨胀，0.945×）；1MB 长文 LZSS 1.772× 优于 Huffman 1.395×；Huffman Base64 后 4,656 B（>原文 4,440 B）。
- E9：1 万篇无命中 4.34→0.011 ms（402.8×）、稀有词 7.4×、常见词 0.7×（倒排略慢）；不要写成“倒排所有查询都更快”。
- E11：只读并发、共享 AppService；写路径未测；单独运行工作集约 247 MB（同进程连跑全部实验约 322 MB），50 用户仅 +0.8 MB，不是 50 倍；吞吐 10.6k→96.0k ops/s（50 用户约 9.1×）。
- AIGC：本地兜底 + mock 外部接口验证；**真实外部模型未调用**（无 key），不要写成已接入真实模型。
- 团队：闭君耀（路线/E4–E7/集成）、石同学（数据/推荐搜索/索引/E1–E3、E8）、王同学（日记/AIGC/E9–E11/界面/手册）；最终姓名以提交表为准。
- 协作：遵守 `docs/三方AI约束守则.md` **v1.1**（先认领、分支+PR、共享文件唯一写者、及时推送）。
