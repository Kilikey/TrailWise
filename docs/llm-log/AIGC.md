# AIGC 旅游动画 · 大模型使用记录

> 对应 PPT 最后一页「对比不同大模型的能力 / 需要具备什么能力才能使用大模型」，按 `TEMPLATE.md` 记录。
> 功能代码：`include/ui/AigcDialog.h`、`src/ui/AigcDialog.cpp`；界面截图：`docs/shot_aigc.png`、`docs/shot_aigc_remote.png`。

## 日期 / 任务

2026-12-16 · AIGC 旅游动画：外部模型接口 + 本地 Qt 兜底。

- 目标：根据日记文字/图片生成旅游短视频分镜；有外部 key 时调用外部模型，无 key / 失败时本地兜底可演示。
- 实现：外部模型只负责生成 4 条**分镜字幕**（JSON），画面由本地 Qt 用日记图片（Ken Burns 缩放）+ 渐变/文字分镜渲染；因此无网络也能演示。
- 接口：`TRAILWISE_AIGC_ENDPOINT`、`TRAILWISE_AIGC_KEY`、`TRAILWISE_AIGC_MODEL`；POST JSON
  `{model, prompt, diary:{title, scene, text}}`；期望响应 `{"captions":["…"]}`（也兼容 `frames[].caption` / `text`）；
  6 秒超时，任何失败都回退本地。
- 运行日志：应用追加 `data/aigc_log.csv`（time,diaryId,provider,usedRemote,status）；种子/演示环境未提交运行时日志。

## 记录表

| 日期 | 工具 / 模型 | 任务 | 提示要点 | 结果 | 接受 / 修改 / 拒绝 | 怎么验证的 |
| --- | --- | --- | --- | --- | --- | --- |
| 12/16 | DeepSeek Harness（deepseek-flash，编码代理） | 设计并实现 AIGC 接口 + 本地兜底 + 文档 | 按计划书 AIGC 兜底原则：接口可配置、无 key/失败走本地、写 llm-log | 外部字幕接口 + Qt 本地动画（4 帧：封面/图片/文字/结尾）；AIGC 按钮接入日记详情 | 接受；实现时把“远程全量生成视频”收敛为“远程生成分镜字幕 + 本地渲染”，便于无 key 演示，已写入 README 限制 | 本地兜底截图；本地 mock HTTP 验证外部分支；`data/aigc_log.csv` 核对 |
| 12/16 | 本地 mock 外部模型（`mock-travel-v1`，127.0.0.1:8765） | 验证外部接口 + 回退链路 | 同 `envCaptions()` 的 prompt；mock 返回 4 条 captions | 请求 JSON 正确；4 条字幕进入动画帧；界面状态“来源：外部模型 mock-travel-v1”；日志 `usedRemote=1` | 接受（仅接口验证，非真实模型） | `docs/shot_aigc_remote.png`；`build/data/aigc_log.csv` 最后一行 |
| 12/16 | 未配置外部模型（无 key） | 默认演示路径 | — | 状态“本地兜底 · Qt 动画 · 未配置 TRAILWISE_AIGC_ENDPOINT / TRAILWISE_AIGC_KEY”；动画正常播放 | 接受（当前环境默认行为） | `docs/shot_aigc.png`；`data/aigc_log.csv` 中 `usedRemote=0` 记录 |

## 实际请求（mock 抓包，节选）

```json
{
  "model": "mock-travel-v1",
  "prompt": "你是旅游短片导演。请根据下面这篇旅游日记，生成 4 条动画分镜字幕（每条 12–24 个汉字，依次对应：开篇、风景、体验、结尾）。只输出 JSON，格式为 {\"captions\":[\"...\",\"...\",\"...\",\"...\"]}，不要解释。…",
  "diary": {
    "scene": "颐和园",
    "title": "颐和园清晨：从新建宫门到昆明湖",
    "text": "早上八点从新建宫门进园，沿着昆明湖边慢慢走，风里已经有初冬的凉意。…"
  }
}
```

mock 返回：

```json
{"captions":["晨光里的颐和园，昆明湖泛着微光","沿着湖边慢慢走，风很轻","十七孔桥下，时间也慢了下来","把这次出发，写进行迹"]}
```

界面状态与截图见 `docs/shot_aigc_remote.png`。真实外部模型（如 DeepSeek / GPT / Claude 等）当前环境**没有 API key，未实际调用**；
因此本文件不虚构真实模型的质量/速度数据。

## 模型对比记录

| 模型 / 方案 | 同一提示下的表现 | 速度 | 正确率 | 适合什么 |
| --- | --- | --- | --- | --- |
| 本地兜底（规则分镜 + Qt 动画） | 不调用模型；直接用日记标题/句子/标签 + 图片生成 4 帧 | 立即（<0.1 s 准备） | 不涉及语义生成；分镜结构稳定 | 无网络/无 key 的演示、答辩保底 |
| 本地 mock（`mock-travel-v1`） | 固定返回 4 条 captions，验证 JSON 契约与回退链路 | 本地 <10 ms | 接口契约 100%（不是真实语义生成） | 开发期接口联调 |
| 真实外部大模型 | 待配置 key 后测试 | 待测 | 待测 | 生成更贴合日记的文案分镜 |

> 结论：课程要求的是“根据照片/文字生成旅游动画”，本地兜底已可完整演示；真实模型对比需在有 API key 的环境补测，
> 并记录同一提示下各模型的字幕质量、延迟与失败率。使用大模型做这类系统需要：需求拆解、结构化输出约束、超时/失败回退、
> 隐私与 key 管理、以及用日志/截图验证结果，而不是直接把生成内容当作可信输入。
