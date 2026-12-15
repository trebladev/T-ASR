#undef NDEBUG
#include "text/vocabulary.h"
#include <cassert>
#include <chrono>

int main(int argc,char** argv) {
    for (auto bad:{"\xc0\x80","\x80","\xe0\x80\x80","\xed\xa0\x80","\xf4\x90\x80\x80","\xf0\x90"}) {
        try { tasr::utf::widen(bad); assert(false); } catch (const std::runtime_error&) {}
    }
    assert(tasr::utf::narrow(tasr::utf::widen("Aé中🚀"))=="Aé中🚀");
    const std::string base="out/vocab-base.txt", extra="out/vocab-extra.txt";
    const std::string regex="out/vocab-regex.txt", hints="out/vocab-hints.tsv";
    std::ofstream(base)<<"CUDA|酷达\n短|abc\n长|abc def\n另一个|ABC\n";
    std::ofstream(extra)<<"[通信]\nNCCL\n";
    std::ofstream(regex)<<"阿(.) => A$1\n";
    std::ofstream(hints)<<"# example\nHopper\tWGMMA\nHopper\tTMA\n核显\tArc\n火山\tVulkan\n";
    VocabularyStore store;
    auto reload=[&]{ store.reload(base,extra,regex,hints); };
    reload();
    auto snapshot=*store;
    std::string topic,hint;
    auto prompt=store->prompt("通信 核显 hopper",&topic,&hint);
    assert(topic=="通信" && hint=="WGMMA");
    assert(prompt==store->prompt("通信 核显 hopper"));
    store->prompt("今天见面",&topic,&hint);
    assert(topic.empty() && hint.empty());
    assert(store->terms->normalize("abc，a b c d e f，xabc，酷达")=="短，长，xabc，CUDA");
    assert(store->prompt("核显 hopper").find("WGMMA, TMA, Arc")!=std::string::npos);
    assert(store->prompt("SHOPPER").find("WGMMA")==std::string::npos);
    assert(store->prompt("火山").find("Vulkan")!=std::string::npos);
    assert(store->replace(store->terms->normalize("火山"))=="火山");
    assert(store->replace("阿明🚀")=="A明🚀");
    reload();
    assert(store->terms==snapshot.terms && store->hints==snapshot.hints && store->rules==snapshot.rules);
    std::ofstream(regex)<<"改写 => changed\n";
    reload();
    assert(store->terms==snapshot.terms && store->hints==snapshot.hints && store->rules!=snapshot.rules);
    assert(store->replace("改写")=="changed");
    std::ofstream(hints)<<"invalid\n";
    reload();
    assert(store->hints==snapshot.hints);
    std::ofstream(hints)<<"bad\t\xff\n";
    reload();
    assert(store->hints==snapshot.hints);
    std::filesystem::remove(extra);
    std::ofstream(hints)<<"缓存\tCache\n";
    reload();
    assert(store->hints==snapshot.hints && store->terms==snapshot.terms);
    std::ofstream(extra)<<"[GPU]\nCUDA\n";
    reload();
    assert(store->hints!=snapshot.hints && store->terms!=snapshot.terms);
    assert(snapshot.prompt("火山").find("Vulkan")!=std::string::npos);
    assert(store->prompt("缓存").find("Cache")!=std::string::npos);

    const int rows=argc==2 && std::string_view(argv[1])=="--million"?1000000:1000;
    {
        std::ofstream file(hints);
        for (int i=0;i<rows;++i) file<<"topic"<<i<<"\tHint"<<i<<"\n";
        for (int i=0;i<12;++i) file<<"热点\t热词"<<i<<"\n";
    }
    using Clock=std::chrono::steady_clock;
    auto start=Clock::now();
    reload();
    auto loaded=Clock::now();
    auto result=store->prompt("热点");
    assert(result.find("热词7")!=std::string::npos && result.find("热词8")==std::string::npos);
    auto index=store->hints;
    for (int i=0;i<100;++i) {
        reload();
        assert(store->hints==index);
        auto n=std::to_string(rows-i-1);
        assert(store->prompt("讨论 topic"+n+" 的实现").find("Hint"+n)!=std::string::npos);
    }
    auto end=Clock::now();
    using Ms=std::chrono::duration<double,std::milli>;
    printf("%d rows: load %.2f ms, 100 refresh + prompt %.2f ms\n",rows,Ms(loaded-start).count(),Ms(end-loaded).count());
    std::filesystem::remove(hints);
}
