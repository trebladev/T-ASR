#define NOMINMAX
#define WIN32_LEAN_AND_MEAN
#include "../polish.h"
#include <cassert>
int main(int argc,char**) {
    SetConsoleOutputCP(CP_UTF8);
    setvbuf(stdout,nullptr,_IONBF,0);
    using namespace polish;
    assert(acceptable(L"我我觉得，呃，这个方案可以试一下。",L"我觉得这个方案可以试一下。"));
    assert(!acceptable(L"不要开会。",L"要开会。"));
    assert(!acceptable(L"使用 BF16。",L"使用 BF8。"));
    assert(!acceptable(L"为什么不行？",L"为什么不行。"));
    assert(!acceptable(L"今天可以开会吗？",L"好的，今天可以开会吗？"));
    if (argc==1) return 0;
    SetEnvironmentVariableW(L"TASR_POLISH",L"1");
    printf("Warm: %s\n",request("嗯，明天下午见。").c_str());
    Cleaner c;
    for (int i=0;i<3;++i)
        for (auto s:{"我我觉得，呃，这个方案可以试一下。","看当前的这个识别是不会有后检验的，是吗？就是我留呃整句话说完之后，它是不会重新整理这样。","今天下午三点，我们在会议室讨论一下本地语音识别的测试结果。","嗯，我们用 BF16，呃，不要用 FP8。"})
            printf("%s\n",c.run(s).c_str());
}
