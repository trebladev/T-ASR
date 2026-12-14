#include "../terms.h"
#include <cassert>
int main() {
    Terms t;
    for (auto file:{"terms.txt","infra.txt"}) {
        std::ifstream in(file);
        assert(in);
        std::string line;
        while (std::getline(in,line)) {
            if (line.empty() || line[0]=='#') continue;
            if (line[0]=='[') {
                auto cue=line.substr(1,line.find('|')-1);
                auto prompt=t.prompt(cue);
                assert(prompt!=t.context);
                assert(std::count(prompt.begin(),prompt.end(),',')<=17);
                continue;
            }
            auto expected=line.substr(0,line.find('|'));
            for (size_t i=0;i<line.size();) {
                auto end=line.find('|',i);
                auto alias=line.substr(i,end-i);
                assert(t.normalize(alias)==expected);
                if (end==std::string::npos) break;
                i=end+1;
            }
        }
    }
    assert(t.prompt("今天天气不错")==t.context);
    assert(t.prompt("分布式训练和张量并行").find("Megatron Core")!=std::string::npos);
    assert(t.prompt("多卡的nccl集合通信").find("AllReduce")!=std::string::npos);
    assert(t.prompt("推理时的首字延迟").find("SGLang")!=std::string::npos);
    assert(t.prompt("集群调度").find("Slurm")!=std::string::npos);
    assert(t.prompt("多卡通信").find("Slurm")==std::string::npos);
    assert(t.normalize("用 H一百 跑 fp十六 和 INT八")=="用 H100 跑 FP16 和 INT8");
    assert(t.normalize("n c c l 和 all-reduce，nvlink，roce v二")=="NCCL 和 AllReduce，NVLink，RoCEv2");
    assert(t.normalize("我用 pytorch 和 tensorRT llm")=="我用 PyTorch 和 TensorRT-LLM");
    assert(t.normalize("the sharp rise in ray tracing")=="the sharp rise in ray tracing");
    assert(t.normalize("酷达，BF幺六、FP八。")=="CUDA，BF16、FP8。");
    assert(t.normalize("库达加速比较BF幺六和FP八的性能。")=="CUDA加速比较BF16和FP8的性能。");
    assert(t.normalize("用 b f 十六，f p 八，cuda。")=="用 BF16，FP8，CUDA。");
    assert(t.normalize("八点幺六分，一六、十六")=="八点幺六分，一六、十六");
    assert(t.normalize("mycuda cudaGraph xBF幺六 FP八十 FP80")=="mycuda cudaGraph xBF幺六 FP八十 FP80");
    assert(t.normalize("CUDA、BF16 和 FP8")=="CUDA、BF16 和 FP8");
}
