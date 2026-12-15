#define NOMINMAX
#define WIN32_LEAN_AND_MEAN
#include "app/polish.h"
#include <cassert>
int main(int argc,char**) {
    SetConsoleOutputCP(CP_UTF8);
    setvbuf(stdout,nullptr,_IONBF,0);
    using namespace polish;
    assert(acceptable(L"我我觉得，呃，这个方案可以试一下。",L"我觉得这个方案可以试一下。"));
    assert(!acceptable(L"不要开会。",L"要开会。"));
    assert(!acceptable(L"使用 BF16。",L"使用 BF8。"));
    assert(!acceptable(L"调整到 -3.5。",L"调整到 3.5。"));
    assert(!acceptable(L"调整到 3.5。",L"调整到 3:5。"));
    assert(!enumerated(L"第一季度比第二季度忙。"));
    std::wstring list=L"嗯，有两点，第一，启动慢，第二，显存高。";
    assert(formatNatural(list,list)==L"有两点：\n第一，启动慢。\n第二，显存高。");
    assert(formatNatural(L"嗯。",L"嗯。")==L"嗯。");
    assert(!acceptable(L"为什么不行？",L"为什么不行。"));
    assert(!acceptable(L"今天可以开会吗？",L"好的，今天可以开会吗？"));
    assert(acceptable(L"嗯，两点，第一，启动慢，第二，显存高。",L"两点：\n第一，启动慢。\n第二，显存高。"));
    assert(!acceptable(L"明天见。",L"明天\n见。"));
    assert(!acceptable(L"第一，启动慢，第二，显存高。",L"第一，启动慢。\n执行第二，显存高。"));
    if (argc==1) return 0;
    SetEnvironmentVariableW(L"TASR_POLISH",L"1");
    Cleaner c;
    c.warm();
    if (!c.waitReady()) return 2;
    assert(c.run("嗯，测试。",Profile::Programming)=="嗯，测试。");
    auto result=c.run("嗯，有两个问题，第一，启动速度太慢了，第二，显存占用比较高。");
    printf("%s\n",result.c_str());
    if (result.find("\n第二")==result.npos) return 3;
    printf("%s\n",c.run("嗯，我现在主要用的是 RTX 4090。我希望正常对话的时候保持自然润色，呃，智能重构等以后识别到编程环境再说。先把接口留好，暂时不要做自动切换。我现在更看重响应速度，不想等太长时间。").c_str());
    for (int i=0;i<3;++i)
        for (auto s:{"我我觉得，呃，这个方案可以试一下。","看当前的这个识别是不会有后检验的，是吗？就是我留呃整句话说完之后，它是不会重新整理这样。","今天下午三点，我们在会议室讨论一下本地语音识别的测试结果。","嗯，我们用 BF16，呃，不要用 FP8。"})
            printf("%s\n",c.run(s).c_str());
}
