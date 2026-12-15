# T-ASR 本地校准引擎选型

本文记录切换引擎前的调研。当前版本使用 llama.cpp 和 Qwen3.5-2B Q8_0，见[听写整理说明](../README.md#可选的本地听写整理)和[实现](../src/app/polish.h)。

调研于 2026-12-15。建议先用 **llama.cpp 的 CUDA 版 llama-server，配本机已有的 Qwen3-4B Q4_K_M** 做对照实验。校准进程独立常驻，语音仍交给现有 audio.cpp。先确认 450 ms 内有多少句能完整、正确地返回，再决定是否改用小模型或增量编辑。此次只调研，未改动运行中的服务或产品。

## 本机与代码核对

- Windows x64，RTX 4090，驱动 621.01，显存 24,564 MiB，采样时全机已用 7,331 MiB。单次快照不能代表 ASR 和润色同时运行时的显存峰值。
- 本机 qwen3:4b 的模型层文件头为 GGUF，配置为 Q4_K_M，大小 2,497,280,480 字节。可按下文读取文件直接试验，运行时无需调用 Ollama。项目 models/ 下的语音权重不可与文本模型混用。
- [桌面入口](../src/app/desktop.cpp) 只在实时听写的最终结果上运行 Cleaner。演示、普通文件基准和界面自测均无法验证润色。现有 [polish.cmd](../polish.cmd) 还会单独启动 T-ASR-polish.exe，测试新代码前应重新编译并核对实际启动的文件。
- 旧版 `polish.h` 已有预热、手写 ChatML 和空思考块、温度 0、最多 192 个输出 token、启动后保温 30 分钟。WinHTTP 接收超时为 60 秒，前台只等 450 ms。超时即回原文，后台仍在推理时下一句直接跳过。超过 1,200 个 UTF-8 字节也会跳过。感觉效果差可能来自超时、跳过或校验拒绝，需要分别计数。
- 当前环境 PATH 中未找到 llama-server、llama-cli 或 llama-bench。未安装新引擎、未调用用户排除的 Ollama，故没有可报告的本机新引擎实测延迟，也不能断言更换引擎会提速。

## 引擎选择

| 候选 | 适配性与决策 |
|---|---|
| [llama-server](https://github.com/ggml-org/llama.cpp/blob/master/tools/server/README.md) | 首选。复用 WinHTTP 及现有 GGUF，支持共用前缀 KV 缓存和计时。独立目录可隔离两套 ggml/CUDA 动态库。调研时 [最新发布页](https://github.com/ggml-org/llama.cpp/releases/tag/v1.1.1) 指向 v1.1.1。测试固定构建号，并以该二进制的 --help 为准。参见 [CUDA 构建说明](https://github.com/ggml-org/llama.cpp/blob/master/docs/build.md)。 |
| [libllama C 接口](https://github.com/ggml-org/llama.cpp/blob/master/include/llama.h) | 若实测进程通信或取消控制成为瓶颈，再考虑直接管理解码循环、KV 和截止时间。相同模型的逐 token 工作量仍然存在。先排查与 audio.cpp 的同名依赖。 |
| [vLLM](https://docs.vllm.ai/en/latest/getting_started/installation/gpu/) | 官方说明 Windows 需借助 WSL 等方案。当前单用户串行请求不值得优先增加 Linux 服务环境。未来多用户共享 GPU 再比较。 |

## 最小实验方案

以下为待验证的 PowerShell 启动示例。将匹配驱动的 Windows CUDA 构建独立放置，在其目录下执行。只读解析本机权重清单，避免依赖固定的哈希文件名。长期部署应单独管理模型文件，避免上游缓存被清理。

~~~powershell
$root = Join-Path $HOME '.ollama/models'
$manifest = Get-Content (Join-Path $root 'manifests/registry.ollama.ai/library/qwen3/4b') -Raw | ConvertFrom-Json
$layer = $manifest.layers | Where-Object mediaType -eq 'application/vnd.ollama.image.model' | Select-Object -First 1
if (!$layer) { throw 'Missing model layer' }
$model = Join-Path $root ('blobs/' + $layer.digest.Replace(':','-'))
.\llama-server.exe -m $model -ngl 99 -c 2048 -np 1 --host 127.0.0.1 --port 18081
~~~

1. 确认日志中 GPU 卸载与模型识别成功。只监听回环地址，不开放远程工具。启动后用合成短句预热。固定系统提示放开头，变化的用户文本放结尾。
2. 第一轮沿用现有完整提示，POST /completion，使用 prompt、cache_prompt=true、temperature=0、n_predict=192、stream=false 和原停止词。按 [服务接口](https://github.com/ggml-org/llama.cpp/blob/master/tools/server/README.md) 读取 content 和 timings，校验停止原因，拒绝长度截断、异常响应和格式错误。不能只改端口沿用原协议。下一轮改用聊天模板时按 [Qwen3-4B 模型卡](https://huggingface.co/Qwen/Qwen3-4B) 关闭思考，验证没有额外思考输出。可另测专门的[非思考版 Qwen3-4B-Instruct-2507](https://huggingface.co/Qwen/Qwen3-4B-Instruct-2507)，该版本需另备权重。
3. 给每次任务加录音序号与截止时间。超时主动中断请求，核验服务端是否停止解码并释放槽位。迟到响应丢弃。保留现有原文回退，并记录跳过、超时、截断、校验失败、保持原文和成功编辑。
4. 若只有 350 ms 可用于生成，40 个输出 token 需要约 114 token/s，100 个约 286 token/s。这是预算推算。长句优先试按停顿提前校对已确认段，松键后只处理尾段，或输出需删除的片段并由本地程序验证位置。无论哪种方案都只提交一次。

## 按任务分流

- **默认轻校对**。只去无意义的填充、重叠和标点错误。保留“嗯”作为肯定答复、“就是”作为强调，以及否定、单位、数字、专名和疑问。现有 anchors 不能保护小数点、正负号及所有中文专名，需要额外校验。例如 1.5 不能变成 15。
- **显式结构化**。现有换行停止词、禁止换行及长度上限会拒绝多行结果。单独启用列表模式，约束模型输出 JSON 中的原文片段，再由本地渲染项目符号。校验顺序和覆盖，不补写事项。避免把听写内容当执行指令。
- **重新听音**。文本模型听不到原始音频。对用户明确要求重听或前后识别冲突的片段，将保留的 PCM 与候选术语送回 [Engine::decode](../src/asr/engine.cpp)，比较原转写与新结果。不要把词库排名当声学置信度。第二轮有额外延迟和误改风险，单独评测。

## 采用门槛与测量

用同一批脱敏音频和人工标注原文、目标文本，按短中长句、犹豫重复、原本通顺、数字与单位、否定、术语、中英混说、列表和连续两次按键分组。至少准备 200 句，按说话人分开开发集和留出集。交错运行纯 ASR、同权重完整改写、同权重局部编辑。冷启动单列，预热后每条重复 3 次，记录真实 GPU 竞争下的峰值显存。

- 性能看松键到提交和单独校准的 P50/P95、450 ms 完成率、连续请求跳过率、首 token 与生成耗时。端到端统计包含超时回退，服务计时另列。
- 质量看带回退的最终字错率、填充词删除精确率与召回率、原本正确句误改率、数字及否定保真率、列表事项保留率。对合理改写补充盲审。词库命中率不能替代这组指标。
- 建议首轮准入标准为短句 95% 在 450 ms 内完整返回，留出集无关键数字或否定反转，最终文本质量优于纯 ASR。任何一项未达标先保留可选模式。这些为建议目标，尚无实测结论。
