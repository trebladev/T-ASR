# Qwen3.5-2B 文本校准权重

两份 GGUF 来自 [ModelScope 的 unsloth/Qwen3.5-2B-GGUF](https://www.modelscope.cn/models/unsloth/Qwen3.5-2B-GGUF/files)。ModelScope 记录的两个文件版本均为 `90057e31161eb95cc0bc1413c4f53b44de9b49c8`。选用带对话模板的 Qwen3.5-2B，供支持 qwen35 的 llama.cpp 做纯文本推理，无需视觉投影文件。

| models/Qwen3.5-2B/ 下的文件 | 字节数 | ModelScope SHA-256 |
|---|---:|---|
| Qwen3.5-2B-Q8_0.gguf | 2,012,012,800 | `1b04acba824817554f4ce23639bc8495ff70453b8fcb047900c731521021f2c1` |
| Qwen3.5-2B-BF16.gguf | 3,775,709,216 | `dc11be2ca4519954a3e4b013ef59497b5522209987d67891851113eda89619f1` |

从项目根目录执行 `python scripts/download_qwen35.py --verify` 离线验证。执行 `python scripts/download_qwen35.py` 可下载缺失文件并校验，要求 Python 3.11+ 和 requests。使用 ModelScope 及其 CDN，支持断点续传，已有成品只校验。下载不会启动模型服务或更改当前听写设置。

对比时建议逐一加载两个模型，保持同一推理构建、输入、聊天模板、非思考模式、采样配置、上下文长度和 GPU 卸载设置。分开记录预热与稳定后的耗时以及数字、术语、否定词保留率。
