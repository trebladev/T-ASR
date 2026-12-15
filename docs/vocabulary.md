# 术语与动态提示

手写词表用于提示和纠错，独立的大词库只用于提示。独立基准测试只用基础提示，桌面听写根据本轮预览动态选择扩展提示。

- [terms.txt](../config/terms.txt) 的 10 个常用词每次都提供给模型，保留了原有的 CUDA、BF16、FP8 规则。
- [infra.txt](../config/infra.txt) 的 350 个词分为 12 组。每组第一行的方括号内是匹配线索，以半角竖线分隔。上一段预览中命中线索较多、较靠后的组优先，最多只把一组的前 8 个标准拼写加入下一次提示。可把常说的词移到该组开头。没有预览或未命中时只使用基础提示。松键时会参考本轮最新可用预览。切换话题时可能滞后一轮。
- 两份文件全部参与本地拼写纠正。英文匹配忽略大小写，支持分开读字母。不会读取其他应用的文本或保存上一轮听写内容。

## 大词库只提供候选

默认数据取自 [ECDICT](https://github.com/skywind3000/ECDICT)（[MIT 许可](ECDICT-LICENSE.txt)）。将上游的 [ecdict.csv](https://raw.githubusercontent.com/skywind3000/ECDICT/master/ecdict.csv) 放入 `vendor/`，在项目根目录运行 `python scripts/import_ecdict.py` 可重建。脚本验证 SHA-256，从 770,611 行里取带「[计]」标记的首个中文释义，保留 4～16 个汉字的短语和部分有技术后缀的三字词，去掉对应多个英文拼写的触发词。部分译法较旧，建议按需校订。自定义条目写在 BEGIN ECDICT 和 END ECDICT 标记外，重新生成时同名自定义触发词优先。

桌面标签使用下一轮提示的排序。L2 以胜出组的第一个线索为话题名，L3 显示实际新增的首个候选。两者独立排序，不表示模型置信度。极短录音若没有产生预览，就不会出现标签。

[config/hints.tsv](../config/hints.tsv) 每行两个 UTF-8 字段，中间用一个 Tab 分隔，每个字段 1～96 字节。示例中第一列是预览里的触发词，第二列是下一次解码的候选提示。可以多行共用一个触发词。

```tsv
Hopper	TMA
Hopper	WGMMA
先进封装	CoWoS
```

程序对第一列建立排序索引，查询时按触发词长度分组二分查找。英文忽略 ASCII 大小写并检查单词边界，中文按原文匹配。靠近预览末尾的匹配优先，同一结束位置优先较长的触发词，同一触发词按文件顺序取前 8 条，去重后总共最多补充 8 个提示。没有预览时不加入候选。这个索引不参与拼写纠正，不做模糊拼音检索。只有手写词表、数字和正则规则能在解码后改写文本。

在 Windows 上执行 `./build.cmd test` 后可运行 `./out/test_vocabulary.exe --million`，测量合成百万条映射的索引构建和复用时间。测试文件在 `out/` 下，不会改动用户配置。

## 热更新与正则替换

每轮听写首次处理音频时检查路径、修改时间和文件大小。手写词表共用一棵前缀树，正则和提示索引分别缓存。只有发生变化的部分会重建，整组成功后一起生效。请勿同时保留旧时间戳和文件大小，否则可能无法检测修改。录音中途不切换版本。

两份手写词表为必需文件。正则和提示文件可选，删除表示停用对应功能。读取、解析或正则编译失败时保留上一次有效配置；首次启动时可选配置有误则只使用手写词表。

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
