# T-ASR 的 CUDA Graph 重复捕获

**输入时长变化能引发反复捕获。** 本机使用同一段 2 秒语音和相同提示词，仅切换是否在末尾补 2 秒静音，就能稳定复现。在这个对照里，每次切换时长后的第一遍没有捕获，同一长度再跑一遍才捕获两次。固定长度连续运行则很快停止捕获。

## 同一进程对照

2026-12-15，Windows x64、RTX 4090、Qwen3-ASR-1.7B、CUDA 后端、cuda_perf、离线 batch 1。用项目的 [Engine](../src/asr/engine.cpp) 加载一次，保持同一 session。使用 NVIDIA CUPTI 的 Runtime API 回调统计每次 decode 的调用，首轮构造时 1 秒静音预热单独排除。输入取自本地 16 kHz、单声道、16 位有符号小端 test.pcm（7.11 秒）。各行按顺序执行，继承前一组状态。

| 输入 | 每次解码的捕获次数 | 观察 |
|---|---|---|
| 2 秒重复 5 次 | 1、2、0、0、0 | 最后三次均有 9 次 GraphLaunch，已有图可用 |
| 4 秒和 2 秒交替 3 轮 | 1、0、0、0、0、0 | 频繁切换可以让部分图持续走普通执行路径 |
| 固定 2 秒，推理话题提示和基础提示交替 3 轮 | 2、0、0、0、0、0 | 提示从 64 字节增到 132 字节时也观察到捕获，无法单独归因于 token 数 |
| 从 0.5 秒起每次增长 0.5 秒 | 前 8 次均为 0，后 6 次均为 1 | 本次 4.5 到 7 秒每步都捕获，不能据此断言 4 秒是固定阈值 |
| 4、4、2、2 秒重复 3 轮 | 每轮 0、2、0、2 | 切换后第二次稳定触发 |
| 保留前 2 秒语音，4 秒版本只补静音，同序重复 2 轮 | 每轮 0、2、0、2 | 提示相同、返回文本均为 21 字节，排除新增语音内容的影响 |

本次 51 个请求，32 次 cudaStreamBeginCapture 与 32 次 cudaStreamEndCapture，无被观察 API 返回错误。加上构造时的预热，日志共 33 条 warmup complete，0 条 warmup reset。没有 reset 日志也可能发生新捕获。捕获数与启动数分开统计，单个解码请求包含多个计算图，0 次捕获不能证明所有阶段都命中缓存。

## 版本与机制

[项目安装脚本](../scripts/setup.ps1) 指定 [audio.cpp v0.9.8-mr3-acemusic](https://github.com/0xShug0/audio.cpp/releases/tag/v0.9.8-mr3-acemusic) Windows x64 CUDA 13.3。已核验本机压缩包 SHA-256 与脚本一致，并逐个比对实际加载的 audiocpp.dll 和 ggml-cuda.dll 与压缩包文件一致。

- [图键和变化判定](https://github.com/0xShug0/audio.cpp/blob/v0.9.8-mr3-acemusic/external/ggml/src/ggml-cuda/ggml-cuda.cu#L3601-L3645) 使用第一个节点指针索引图。同一个非零 UID 可快速复用，否则比较节点数、张量属性、源地址、形状和步幅等。即使音频等长，提示、输出 token、内存地址等变化仍可能影响图。
- [预热状态机](https://github.com/0xShug0/audio.cpp/blob/v0.9.8-mr3-acemusic/external/ggml/src/ggml-cuda/ggml-cuda.cu#L5165-L5209) 在属性尚未稳定时直接执行。稳定后打印 warmup complete 并进入 cudaStreamBeginCapture。已预热的图若属性变化会重置预热状态。新图键也能触发新预热。
- [捕获后的执行](https://github.com/0xShug0/audio.cpp/blob/v0.9.8-mr3-acemusic/external/ggml/src/ggml-cuda/ggml-cuda.cu#L5090-L5118) 可能包含实例化、可执行图更新及启动。一次捕获可以伴随多种调用，不能把它们相加当作捕获次数。
- [桌面增量推理](../src/asr/incremental.h) 会增长预览窗口、在停顿处分段，并随预览更新提示。测试复现了其中的长度和提示变化，未对正在运行的桌面进程插桩。CUPTI API 计数不能确认是哪一个子图或哪一项属性变化导致捕获。

## 复跑及下一步

安装 NVIDIA CUDA Toolkit（本机 13.2，带 CUPTI），进入 VS 2022 x64 Native Tools 命令行，在仓库根目录执行以下命令。需要现有 CUDA 版 vendor、模型和至少 4 秒的 test.pcm，完整渐增测试需 7 秒。模型目录可通过 TASR_MODEL 指定。

~~~bat
tests\cuda_graph.cmd 2>out\cuda-padded.log
findstr RESULT out\cuda-padded.log
~~~

[实验程序](../tests/cuda_graph.cpp) 输出每次请求的时长、提示和结果字节数、捕获开始与结束、实例化、更新、启动、错误和耗时。回调有性能开销，样本只含单段音频，不据此推断线上耗时损失。观察到的捕获次数可能随分配器状态、模型和历史输入而变化。

建议先对真实听写按阶段记录图键、张量尺寸、提示 token 数和预览、松键延迟，再对比按特征帧数分桶并正确屏蔽填充区域的方案。相同时长直接补零也可能改变转写，需同时对比字错率、术语召回和延迟分位数。暂不建议全量固定到 8 秒或禁用 CUDA Graph。

## 固定时长预热实验（2026-12-15）

在上面的 RTX 4090、1.7B 模型和单 session 上比较 0、2、4、8、16 档。计数和计时分进程跑，计数从 0 档到 16 档，计时相反。每个进程仍先做原有的 1 秒预热。非零档在 8 秒内均分，每个长度用基础提示和静音预热 3 遍。再截取 test.pcm 的 0.54、1.04、…、7.04 秒前缀，向上补零到最近一档，重复 4 轮，每组 56 次。0 档直接使用原始前缀。P95 使用第 54 个有序样本。

| 档数 | 新增启动 ms | 预热后可用显存下降 MiB | 预览期间最大观测下降 MiB | P50 / P95 ms | 各轮捕获次数 | GraphLaunch 合计 |
|---:|---:|---:|---:|---:|---|---:|
| 0 | 0 | 0 | 308 | 210.1 / 272.2 | 14、0、0、0 | 658 |
| 2 | 1055 | 286 | 286 | 205.1 / 239.7 | 4、4、4、4 | 768 |
| 4 | 2158 | 300 | 300 | 215.4 / 255.5 | 8、8、8、8 | 752 |
| 8 | 4439 | 328 | 328 | 212.2 / 263.6 | 12、12、12、12 | 720 |
| 16 | 8561 | 370 | 366 | 218.8 / 263.7 | 0、0、0、0 | 672 |

显存取无 CUPTI 时 cudaMemGetInfo 相对原有预热结束时的差值，包含工作区和其他 GPU 活动。每次解码后采样，无法反映请求内瞬时峰值或单张图大小。计数进程启动额外捕获分别为 0、6、12、24、48 次。一个长度可能涉及多张图。按[这版 ggml 的缓存实现](https://github.com/0xShug0/audio.cpp/blob/v0.9.8-mr3-acemusic/external/ggml/src/ggml-cuda/common.cuh#L1419-L1442)，每隔至少 5 秒检查一次，闲置至少 10 秒的项可能淘汰。预热不能保证长期驻留。零捕获也可能有普通执行路径。

本次 2 档的尾延迟最低，16 档捕获最少。每种非零配置均有 4/56 个预览与原始基线不同，全部来自同一处 4.54 秒截断。只测了一段录音，未覆盖不同语速、长停顿和动态提示，未分离预热与补零各自贡献。默认沿用原始流程。试验 2 档可在 PowerShell 设置 `$env:TASR_PREVIEW_BUCKETS="2"` 后运行 `./run.cmd`，设为 0 关闭。只补齐尚未确认的预览尾段，停顿确认段和松键输入保持原长，预览内容仍可能通过提示影响最终结果。仅建议在 CUDA 上实验。

在 VS x64 Native Tools 命令行执行 `python tests/cuda_sweep.py` 可重建探针并复测，原始日志在 out/sweep*.log 和 out/time*.log，包含测试转写。也可单独执行 `tests\cuda_graph.cmd 2` 计数或 `tests\cuda_graph.cmd 2 timing` 计时。
