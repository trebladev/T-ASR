# 术语与动态提示

默认词库分成两部分。独立基准测试只用基础提示，桌面听写根据本轮预览动态选择扩展提示。

- [terms.txt](../config/terms.txt) 的 10 个常用词每次都提供给模型，保留了原有的 CUDA、BF16、FP8 规则。
- [infra.txt](../config/infra.txt) 的 350 个词分为 12 组。每组第一行的方括号内是匹配线索，以半角竖线分隔。上一段预览中命中线索较多、较靠后的组优先，最多只把一组的前 8 个标准拼写加入下一次提示。可把常说的词移到该组开头。没有预览或未命中时只使用基础提示。松键时会参考本轮最新可用预览。切换话题时可能滞后一轮。
- 两份文件全部参与本地拼写纠正。英文匹配忽略大小写，支持分开读字母。不会读取其他应用的文本或保存上一轮听写内容。

## 热更新与正则替换

保存 UTF-8 文件即可。每轮听写首次处理音频时统一读取三个文件。此后直到松键都使用同一版规则。正则编译失败时，控制台会指出出错行，本轮沿用上一次加载成功的配置。首次启动就有错误时只用普通词库。

[regex.txt](../config/regex.txt) 使用 C++ ECMAScript 正则，区分大小写，按 UTF-16 代码单元匹配。每行用两侧各一个空格的 ` => ` 分隔表达式和替换文本，空行与以 `#` 开头的行跳过。默认示例均已注释。

```text
RTX\s*([0-9]{4}) => RTX $1
第([0-9]+)版 => v$1
```

例如，第二条把“第12版”改成“v12”。`$1` 引用第一组，`$$` 表示美元符号。预览和最终结果都对拼接后的文本执行一次规则列表，每条规则替换全部匹配，后面的规则会看到前面的结果。建议优先用词表处理固定别名，避免复杂嵌套重复导致匹配变慢。

## 选词参考

| 方向 | 资料 |
| --- | --- |
| GPU 编程、数学库和量化 | [CUDA Programming Guide](https://docs.nvidia.com/cuda/cuda-programming-guide/01-introduction/programming-model.html)、[CUDA Libraries](https://docs.nvidia.com/cuda-libraries/index.html)、[TensorRT Glossary](https://docs.nvidia.com/deeplearning/tensorrt/latest/reference/glossary.html) |
| 硬件、互联和集合通信 | [NVIDIA NVL72](https://docs.nvidia.com/reference-architectures/nvl72-ai-factory/appendix-node-configurations)、[NCCL Collectives](https://docs.nvidia.com/deeplearning/nccl/user-guide/docs/usage/collectives.html)、[HPC-X](https://developer.nvidia.com/networking/hpc-x) |
| 分布式训练、推理与性能指标 | [Megatron Core](https://docs.nvidia.com/megatron/parallelism-guide)、[vLLM](https://docs.vllm.ai/en/latest/features/disagg_prefill/)、[NVIDIA Dynamo](https://docs.nvidia.com/dynamo/reference/observability/metrics-catalog) |
| 集群调度与运维 | [Slurm](https://slurm.schedmd.com/man_index.html)、[GPU Operator](https://docs.nvidia.com/datacenter/cloud-native/gpu-operator/latest/release-notes.html) |

词表按听写场景整理，中文读音和常见误写由项目自行补充。在仓库根目录运行 `./build.cmd test` 可检查词表和匹配逻辑。

启动时读取 UTF-8 的 [terms.txt](../config/terms.txt)，每行按 `标准写法|误写一|误写二` 填写，使用半角竖线，行首 # 表示注释。例如 `FP8|FP八`。保存后下一轮听写自动加载。标准写法会作为上下文传给本地模型，浮窗和上屏再共用一次拼写校正。仅保留标准写法可去掉对应的中文谐音替换。谐音在人名、品牌名等场景可能误改，建议只加入常用词。
