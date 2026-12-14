# 推理基准测试

以下为早期版本的参考数据，动态词库加入前测得。硬件为 RTX 4090，audio.cpp v0.9.8-mr3-acemusic，cuda_perf，单请求。7.11 秒合成普通话，静音预热后先测一次，再计 10 次。单位为毫秒，仅包含推理调用。

| 权重 | 首次样音 | 中位 | P95 |
| --- | ---: | ---: | ---: |
| 原始分片 | 272.1 | 208.6 | 229.1 |
| FP16 GGUF | 272.4 | 209.6 | 227.8 |
| Q8_0 GGUF | 276.4 | 180.5 | 207.4 |

三个版本首次均正确识别同一句，不能据此推断其他语音的量化误差。表中是独立推理时间，不含实时预览及上屏。先执行 `./sample.ps1` 生成合成样音，再执行 `./convert.ps1` 生成两份 GGUF。以下命令从仓库根目录运行。环境变量只影响当前终端及其子进程。

```powershell
$env:TASR_MODEL="$PWD\models\f16.gguf"
./run.cmd --bench test.pcm 10
$env:TASR_MODEL="$PWD\models\q8_0.gguf"
./run.cmd --bench test.pcm 10
Remove-Item Env:TASR_MODEL
./run.cmd --bench test.pcm 10
```
