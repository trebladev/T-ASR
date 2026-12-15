#define NOMINMAX
#define WIN32_LEAN_AND_MEAN
#include <windows.h>
#include <algorithm>
#include "audio/pcm.h"
#include "app/desktop.h"
#include "app/chunk_monitor.h"
#include "app/time.h"
#include "windows/instance.h"
#include <cstdio>
#include <stdexcept>
using tasr::Samples;
namespace fs = std::filesystem;

int wmain(int argc, wchar_t** argv) try {
    SetConsoleOutputCP(CP_UTF8);
    setvbuf(stdout, nullptr, _IONBF, 0);
    wchar_t path[32768]{},profile[32768]{};
    GetEnvironmentVariableW(L"TASR_MODEL",path,32768);
    GetEnvironmentVariableW(L"USERPROFILE",profile,32768);
    fs::path model = *path ? fs::path(path) : fs::path(profile) /
        L".cache/modelscope/hub/models/Qwen/Qwen3-ASR-1___7B";
    if (!*path && !fs::exists(model) && fs::exists("models/Qwen3-ASR-0.6B/model.safetensors"))
        model = "models/Qwen3-ASR-0.6B";
    bool bench = argc >= 3 && !wcscmp(argv[1],L"--bench");
    bool test = argc==2 && !wcscmp(argv[1],L"--self-test");
    bool demo = argc==2 && !wcscmp(argv[1],L"--demo");
    if (argc != 1 && !bench && !test && !demo) throw std::runtime_error("Usage: T-ASR [--bench mono16k.s16le [runs] | --self-test | --demo]");
    if (!fs::exists(model)) throw std::runtime_error("Model path missing. Set TASR_MODEL.");
    single_instance::Handle lock(nullptr,CloseHandle);
    if (!bench) lock=single_instance::acquire(!test);
    printf("T-ASR | Loading %s\n",model.u8string().c_str());
    auto start = Clock::now();
    tasr::Engine engine(model);
    wchar_t trace[8]{};
    GetEnvironmentVariableW(L"TASR_GRAPH_TRACE",trace,8);
    ChunkMonitor monitor(!bench && engine.usesCuda() && trace[0]!=L'0');
    tasr::Recognizer recognizer(engine,{},bench?nullptr:&monitor);
    printf("Ready in %.0f ms\n",elapsed(start));
    if (!bench) return desktop(recognizer,test,(demo||test)?tasr::readPcm("test.pcm"):Samples{});
    Samples pcm=tasr::readPcm(argv[2]);
    int count = argc>3 ? std::clamp(_wtoi(argv[3]),1,100) : 5;
    std::vector<double> times;
    for (int i=0;i<=count;++i) {
        auto begin = Clock::now();
        auto result = recognizer.run(pcm);
        auto ms = elapsed(begin);
        if (!i) printf("First %.1f ms | %s\n",ms,result.c_str());
        else times.push_back(ms);
        if (result.empty()) throw std::runtime_error("Empty transcript");
    }
    std::sort(times.begin(),times.end());
    printf("Audio %.3fs | n=%d | p50 %.1f ms | p95 %.1f ms\n",
        pcm.size()/double(tasr::sampleRate),count,times[(count-1)/2],times[(count*95+99)/100-1]);
    return 0;
} catch(const std::exception& e) {
    fprintf(stderr,"T-ASR: %s\n",e.what());
    return 1;
}
