# T-ASR

**按住右 Ctrl 说话，松开后将文字输入当前窗口。** T-ASR 是一款 Windows x64 本地听写工具，支持 Intel Arc（Vulkan）和 NVIDIA（CUDA）。使用 C++17、[audio.cpp](https://github.com/0xShug0/audio.cpp) 和 Qwen3-ASR 实现。完成安装后，听写无需联网、Python、WSL2 或后台 HTTP 服务。

录音时，浮窗会显示音量、时长和实时转写。程序利用说话停顿提前识别分段，松键后处理剩余语音，只向输入框提交一次最终文字。内置 AI 基础设施、HPC 和 NVIDIA 术语表，可将“酷达、BF 幺六、FP 八”等写法纠正为 **CUDA、BF16、FP8**。

预览和最终输入都会根据上下文整理数字。

- 逐位报数时，连续三位及以上转成阿拉伯数字，例如“一二三四五六”写成 `123456`，“零幺二三”写成 `0123`。有“尾号”“编号”等提示时，两位也会转换。标点会分隔数字串。
- 整数后紧跟“块钱”“元”“公斤”“公里”等单位时，“一百二十三块钱”写成 `123块钱`，“两百零五公斤”写成 `205公斤`。单说“一百二十三”、省略数位的“一百二”和“一块蛋糕”“下午三点”等日常说法保留中文。

## 快速开始

### 1. 准备环境

- Windows x64、PowerShell 7、可用的 `curl.exe` 和 `tar.exe`。
- Visual Studio 2022 的“使用 C++ 的桌面开发”工作负载及 Windows SDK。安装 CMake 3.21 或更高版本，并确保 `cmake` 和 `ctest` 在 PATH 中。
- Intel Arc 需要支持 Vulkan 的显卡驱动。使用预编译库，无需安装 Vulkan SDK 或 CUDA。
- 使用 CUDA 时需要 NVIDIA 显卡、驱动和 CUDA 13 运行库。原测试环境为 RTX 4090、CUDA 13.2 和 audio.cpp 的 CUDA 13.3 开发包。

### 2. 准备模型

下载 [ModelScope 上的 Qwen3-ASR-1.7B](https://modelscope.cn/models/Qwen/Qwen3-ASR-1.7B) 完整模型目录，保留配置、分词器、分片索引和两个 Safetensors 文件。仓库不含模型权重。

已有 ModelScope 缓存时，默认读取以下路径。

```text
%USERPROFILE%\.cache\modelscope\hub\models\Qwen\Qwen3-ASR-1___7B
```

也可以将 [Qwen3-ASR-0.6B](https://modelscope.cn/models/Qwen/Qwen3-ASR-0.6B) 的完整单文件权重、配置和分词器放入仓库的 `models/Qwen3-ASR-0.6B/`。未设置 `TASR_MODEL` 且上述 1.7B 缓存目录不存在时，程序会自动选择该模型。

如使用其他路径，在启动程序的同一个 PowerShell 窗口里指定实际目录。该设置优先于自动选择。

```powershell
$env:TASR_MODEL = 'D:\models\Qwen3-ASR-1.7B'
```

### 3. 构建并启动

在仓库根目录运行以下命令。首次安装从 GitHub 下载固定版本的 audio.cpp 开发库、转换工具和分片配置，校验 SHA-256 后编译。后续启动只需运行 `run.cmd`。

```powershell
# Intel Arc
./setup.ps1 -Backend vulkan
./run.cmd
```

NVIDIA 用户执行 `./setup.ps1 -Backend cuda`（默认）。切换后端前先退出程序，再重新执行对应的安装命令。安装脚本在 `vendor/backend.txt` 中记录当前开发库的后端。Vulkan 使用设备 0，启动时检查控制台的 `Backend: vulkan Vulkan0 Intel(R) Arc(TM) Graphics`。如果实际后端与所选后端不符，程序会报错退出。

看到 `Ready` 后，在记事本等应用中点选文本框。程序在托盘运行，保留控制台用于查看延迟。请通过启动脚本运行，以便加载依赖库。

再次启动 `run.cmd`、`chunks.cmd`、`demo.cmd` 或 `polish.cmd` 会自动退出同一安装目录的旧桌面实例，再加载新实例。旧实例收到关闭请求后 4 秒仍未退出时会被强制结束，尚未提交的听写可能丢失。基准测试和自测不会关闭正在运行的听写程序。

浮窗随当前显示器的 Windows 缩放比例绘制。录音时底部单行浮窗显示音量、实时文字和时长，长句只预览末尾，省略号不会写入输入框。按 Esc 仍可取消。

| 操作 | 效果 |
| --- | --- |
| 按住右 Ctrl | 从系统默认麦克风录音，在浮窗中预览文本 |
| 松开右 Ctrl | 确认整段识别结果，在原焦点处输入，不发送回车 |
| 按 Esc | 丢弃当前录音或待提交的识别结果 |
| 右键托盘图标 → 退出 | 关闭程序并释放模型 |

程序会占用右 Ctrl，其他快捷键请使用左 Ctrl。切换窗口或控件可能取消输入。识别中取消后，需要等待当前 GPU 任务结束才能开始下一轮。

### 本地听写记录

桌面版每次启动默认保存听写。右键托盘图标选择“打开听写记录”，或在资源管理器打开 `%LOCALAPPDATA%\T-ASR\history`。取消勾选“保存语音和识别结果”可暂停本次运行的记录。文件按本地日期和按键时间分目录，未加密，不自动清理。删除对应目录即可删除该条记录。

- `audio.wav` 保存本次按键期间采集的 16 kHz 单声道 16 位 PCM，每分钟约 1.92 MB。
- `result.json` 保存按键时间、音频时长、松键到取得结果的耗时（毫秒）、模型原文 `raw_text`、术语和数字等处理后的 `normalized_text` 及最终待输入的 `final_text`。不跟踪用户之后的编辑。
- `status` 区分已发送输入事件（`sent`）、输入受阻（`blocked`）、空结果（`empty`）、静音（`silence`）、过短（`too_short`）和处理异常（`error`）。未经过识别的样本耗时记为 0。

Esc、焦点变化和超时取消的听写不保存。演示、自测和基准测试不写入历史。评估准确率时，先听录音写出正确文本，再分别与模型原文和最终文本比较。

### 终端 Chunk 监控

双击 `run.cmd` 沿用动态长度。双击 [chunks.cmd](chunks.cmd) 可试用固定 4 秒、8 秒两个 Chunk。若要比较其他长度，启动前在 PowerShell 设置 `$env:TASR_PREVIEW_BUCKETS="8"`。支持 2、4、8、16 种等间距长度，0 恢复动态模式。只有临时预览会补静音，分段和松键用原长。

启动时显示预热进度、有捕获的长度数和累计预热耗时。听写时，`Chunk 1/2  2.05 s -> 4.00 s` 表示将 2.05 秒音频补至第一个固定长度。`触发捕获 1/3 chunks` 表示本次启动以来 3 次实际听写解码中有 1 次触发了捕获，不含预热。`Graph +2 / 累计 8` 表示本次完成 2 次捕获，监控开始以来共 8 次（含固定长度预热，不含引擎初始化）。这些计数不能代表显存中仍驻留的图数量。每行毫秒数是当前解码耗时，松键到输入的总耗时另见 `Release to SendInput`。

CUDA 计数需要构建时检测到 CUDA Toolkit 的 CUPTI，并在运行时能加载对应 DLL。不可用时显示 N/A。设置 `$env:TASR_GRAPH_TRACE="0"` 可关闭计数，保留耗时显示。独立 `--bench` 不启用监控。详见[实测报告](docs/cuda-graph.md)。

### 可选的本地听写整理

RTX 4090 用户先完成 CUDA 安装，再按[模型说明](docs/qwen35-modelscope.md)准备 `models/Qwen3.5-2B/Qwen3.5-2B-Q8_0.gguf`，仅需 Q8_0。双击 `polish.cmd`，首次运行会下载并校验 llama.cpp b12977 的 Windows x64 CUDA 构建，编译独立客户端。更新源码后用 `build.cmd polish` 重新编译。使用 `run.cmd` 恢复直接听写。

程序启动专用的 llama-server 子进程，使用随机端口和临时密钥，仅监听 `127.0.0.1`，随客户端退出。控制台显示 `Polish ready` 后，松开右 Ctrl 会将完成术语和数字处理的整段文字交给本机模型。预览、演示和 ASR 基准测试不经过整理。`Polish` 显示额外耗时，`Release to SendInput` 包含最终识别、整理和输入。运行 `build.cmd test` 后可用 `out\test_polish.exe --live` 测试内置样句，无需录音。

自然润色去除填充词和无意重复，保留对话语气。明确说出“第一，……第二，……”时尝试分行，使用 Unicode 行分隔符 U+2028，避免按回车发送。不同应用对分隔符的显示可能不同。未启用编程场景识别或指令重构。

根据原文长度最多等待 350～1200 毫秒。预热未完成、上一请求仍在运行、文本超过 1200 个 UTF-8 字节、服务异常、输出截断或改动过大时直接使用原文。超时结果会丢弃。程序检查数字、英文、常见否定词和文本相似度，无法保证语义完全不变。

## 技术词库

[基础词表](config/terms.txt) 中的 10 个高频词始终参与提示。[专业词表](config/infra.txt) 包含 12 组共 350 个术语。程序根据本轮预览匹配话题，从中选取最多 8 个词补充提示。两份词表都参与最终拼写纠正。

```text
CUDA|酷达|库达|酷答
FP8|FP八
```

[hints.tsv](config/hints.tsv) 默认含从 ECDICT 筛出的 37,420 条计算机术语映射。用一个 Tab 分开触发词和提示词。预览命中触发词后，下一次推理最多补充 8 个候选。**这里的词只进入模型提示，不直接替换识别结果。**

听写条上方会显示半透明标签。L2 显示得分最高的专业话题，L3 显示去重后排第一的候选词。比如说“推理时如何管理虚拟内存”，可看到「L2 推理」和「L3 virtual memory」。标签随预览刷新，未命中的层级自动隐藏。常驻的 L1 不显示。

词库索引常驻内存。保存 UTF-8 词表或 [regex.txt](config/regex.txt) 后，下一轮听写检查变化并刷新。正则规则在术语纠正、数字转换和分段拼接后执行。谐音规则可能误改同音人名或品牌，可删除相应变体。详见[词表格式、正则示例与资料来源](docs/vocabulary.md)。

## 测试与演示

| 命令 | 用途 |
| --- | --- |
| `./build.cmd` | 修改代码后重新构建，先退出托盘程序 |
| `./build.cmd test` | 测试术语、数字、词库重载、正则、分段和浮窗，需要 CMake、MSVC 和 Windows SDK，无需模型或 GPU |
| `./build.cmd speech-test` | 从当前源码单独编译，合成普通话样音并通过本机 ASR 检查金额、验证码和日常用语 |
| `./sample.ps1` | 使用 Windows 中文 SAPI 语音生成本地测试样音 `test.pcm` |
| `./demo.cmd` | 用样音模拟听写，无需麦克风 |
| `./run.cmd --self-test` | 在隔离编辑框验证预览和最终文字，不测试真实麦克风及外部窗口 |
| `./run.cmd --bench test.pcm 10` | 测试单声道 16 kHz、16 位小端 PCM 的推理时间，首轮单列 |
| `./convert.ps1` | 可选，从默认缓存生成 Q8_0 和 FP16 GGUF，额外占用约 7.5 GB |

更新模型、词表或数字规则后，建议依次运行 `./build.cmd test` 和 `./build.cmd speech-test`。后者需要 Windows 中文 SAPI 语音包、PowerShell 7 和可用的本地 GPU 模型。它自动生成 `out/speech-test.pcm`，不覆盖 `test.pcm`。用例在 [tests/speech.ps1](tests/speech.ps1)，忽略空白和常见标点后逐字比对识别结果，不一致时返回非零退出码。测试覆盖到识别引擎输出，不经过麦克风、桌面润色或输入框。

演示、自测和基准测试需先生成样音。演示和桌面自测与常规听写互斥。自测按固定中文句子逐字比对，语音包和标点差异可能影响结果。

默认使用原始 BF16 权重。转换自定义模型目录时使用 `./convert.ps1 -ModelDir $env:TASR_MODEL`。启动前可将 `TASR_MODEL` 指向生成的 GGUF 文件。详见[性能数据与复测方法](docs/benchmarks.md)。

## 单独构建核心库

桌面客户端需要 Windows。单独构建 C++17 静态库只需提供 audio.cpp 的 C 头文件，默认从 `vendor/include` 查找。可用 `-DAUDIOCPP_INCLUDE_DIR=...` 指定目录。非 Windows 下最终链接应用时，请通过 `-DAUDIOCPP_LIBRARY=...` 提供目标平台的库或自行链接。

```sh
cmake -S . -B build/core -DTASR_BUILD_APP=OFF -DTASR_BUILD_CORE=ON
cmake --build build/core --config Release
ctest --test-dir build/core -C Release --output-on-failure
```

只测文本、分段和调度时将两个选项都设为 `OFF`，无需 audio.cpp。浮窗测试仅在 Windows 构建。

## 工作方式与限制

- [CMakeLists.txt](CMakeLists.txt) 定义核心静态库 `tasr_core`、桌面程序 `tasr` 和测试目标 `tasr_tests`。根目录命令保持兼容，PowerShell 脚本实现在 [scripts](scripts/)。
- [include/tasr](include/tasr/) 是公开接口。创建 `tasr::Engine` 加载模型，再用 `tasr::Recognizer` 调用 `run(pcm)` 识别整段。增量听写每轮先调用 `begin()`，再传入逐渐增长的完整音频 `process(pcm, false)`，松键时调用 `process(pcm, true)`。同一个引擎需要串行使用，且必须比识别器更晚销毁。
- [src/asr](src/asr/) 管理推理和分段，[src/text](src/text/) 管理文本规则。[听写会话](src/app/dictation.h) 串行调度预览和最终识别，[输入模块](src/windows/text_input.cpp) 检查焦点并发送文字。
- 默认相对路径从仓库根目录解析。词表及正则已移至 [config](config/)，升级时请将自定义规则合并到对应文件。
- [desktop.cpp](src/app/desktop.cpp) 负责全局快捷键、浮窗和桌面事件。[microphone.h](src/audio/microphone.h) 使用 WinMM 采集 16 kHz 单声道音频。小于 250 毫秒、近乎静音或超过 120 秒的录音会被丢弃。
- [incremental.h](src/asr/incremental.h) 用 20 毫秒帧的音量估计语音活动，约 600 毫秒静音后在停顿中间切分。每轮听写只在内存中保留已确认的前文，预览约每半秒尝试识别未确认部分的最近 8 秒。松键时等待正在执行的推理，再补齐未确认部分。连续讲话没有停顿或背景噪声较大时，仍可能整段识别。独立的 `--bench` 始终测整段推理。
- 正常听写不写入录音文件、识别历史或剪贴板。基准测试会在控制台打印首轮文本。程序只检查 Win32 窗口和控件焦点，无法可靠区分同一网页里的不同输入框。请避免在敏感输入框中使用。
- 若无麦克风，检查 Windows 的声音输入设备和桌面应用麦克风权限。部分管理员窗口或自定义编辑器可能不接受 `SendInput`。

## 第三方依赖

[最新版构建脚本](scripts/setup.ps1) 固定使用 [audio.cpp v0.9.8-mr3-acemusic](https://github.com/0xShug0/audio.cpp/releases/tag/v0.9.8-mr3-acemusic)。开发包中的许可文件安装在 `vendor/LICENSE`。模型由 [Qwen3-ASR](https://github.com/QwenLM/Qwen3-ASR) 项目提供。依赖及模型的许可信息见各自的上游项目。
