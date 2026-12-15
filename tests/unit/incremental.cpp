#undef NDEBUG // Keep assertions active in Release builds.
#define NOMINMAX
#include "asr/incremental.h"
#include "text/vocabulary.h"
#include <cassert>

int main() {
    using Audio=std::vector<float>;
    Audio audio(16000,0.03f);
    Incremental stream;
    std::vector<size_t> lengths;
    auto decode=[&](const Audio& part,const std::string&) {
        lengths.push_back(part.size());
        return std::string(part.back()>0.04f?"第二句":"第一句");
    };
    assert(stream.process(audio,false,decode)=="第一句");
    audio.resize(24000,0); // 500 ms: still one uncommitted utterance
    assert(stream.process(audio,false,decode)=="第一句");
    assert(lengths.back()==24000);
    audio.resize(32000,0);
    assert(stream.process(audio,false,decode)=="第一句");
    assert(lengths.back()==20800);
    assert(stream.process(audio,true,decode)=="第一句");
    assert(lengths.size()==3); // release during silence reuses the commit
    audio.insert(audio.end(),16000,0.06f);
    assert(stream.process(audio,true,decode)=="第一句第二句");
    assert(lengths.back()==audio.size()-20800);
    Incremental fresh;
    Audio quiet(16000,0.0006f);
    assert(fresh.process(quiet,false,decode).empty());
    assert(fresh.process(quiet,true,decode)=="第一句");
    assert(lengths.back()==quiet.size());

    const char* base="out/test-base.txt", *extra="out/test-extra.txt", *rules="out/test-regex.txt";
    std::ofstream(base)<<"CUDA|酷达\n";
    std::ofstream(extra)<<"[核显]\nArc|阿克\n";
    std::ofstream(rules)<<"# sample\n第([0-9]+)版 => v$1\n阿(.) => A$1\n";
    VocabularyStore store;
    store.reload(base,extra,rules);
    assert(store->terms->normalize("酷达阿克")=="CUDAArc");
    assert(store->replace("第12版第3版阿明")=="v12v3A明");
    std::ofstream(base)<<"Vulkan|火山\n";
    std::ofstream(extra)<<"[计算]\nIntel|英特尔\n";
    std::ofstream(rules)<<"( => broken\n";
    store.reload(base,extra,rules);
    assert(store->terms->normalize("酷达")=="CUDA");
    assert(store->replace("第12版")=="v12");
    std::ofstream(rules)<<"模型 => model\nmodel => MODEL\n";
    store.reload(base,extra,rules);
    assert(store->terms->normalize("火山英特尔")=="VulkanIntel");
    assert(store->replace("模型")=="MODEL");
    puts("Incremental and vocabulary reload tests passed.");
}
