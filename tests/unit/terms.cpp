#undef NDEBUG // Keep assertions active in Release builds.
#include "text/terms.h"
#include "text/digits.h"
#include <cassert>
int main() {
    Terms t;
    for (auto file:{"config/terms.txt","config/infra.txt"}) {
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
    auto transcribe=[&](const std::string& s){ return dictation::formatDigits(t.normalize(s)); };
    assert(transcribe("一二三四五六")=="123456");
    assert(transcribe("验证码是一二三四五六。今天下午三点开会。")=="验证码是123456。今天下午三点开会。");
    assert(transcribe("编号：零幺，尾号是九八。")=="编号：01，尾号是98。");
    assert(transcribe("零 零 3四五六七八九，二〇二六年")=="003456789，2026年");
    assert(transcribe("酷达，BF幺六和FP八，端口八零八零")=="CUDA，BF16和FP8，端口8080");
    assert(transcribe("FP16 一起用，BF16一样快")=="FP16 一起用，BF16一样快");
    assert(transcribe("这本书一百二十三块钱，我吃了一块蛋糕。")=="这本书123块钱，我吃了一块蛋糕。");
    assert(transcribe("十元，十二块钱，两百零五元，三千六百八十元")=="10元，12块钱，205元，3680元");
    assert(transcribe("一万零三元，两万五千元，二十三万美元")=="10003元，25000元，230000美元");
    assert(transcribe("一百二十三公里，十五公斤，三千米")=="123公里，15公斤，3千米");
    assert(transcribe("一块钱，一元一斤，两块钱")=="1块钱，1元一斤，2块钱");
    for (auto s:{"一百二块钱","三四百元","十几块钱","一百多元","一元一次方程","二元化",
                 "一块儿去","三点五元","一千零一夜","一心一意","一百二十三个人"})
        assert(transcribe(s)==s);
    for (auto s:{"一二三等奖","一二三年级","等三四天","一个人，第一名，一起走",
                 "一百二十三","八点幺六分","123 456","一二十个","三心二意"})
        assert(transcribe(s)==s);
}
