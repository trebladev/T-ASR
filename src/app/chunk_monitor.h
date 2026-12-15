#pragma once
#include <tasr/recognizer.h>
#include "app/time.h"
#include <atomic>
#include <cstdio>
#include <string>
#ifdef TASR_CUPTI_DLL
#include <cupti_callbacks.h>
#include <cupti_runtime_cbid.h>
#endif

// Only count successful CUDA runtime capture completions. Keep the client
// usable on machines without the toolkit or with another profiler attached.
class CaptureCounter {
    std::atomic<unsigned> count{};
    bool active=false;
#ifdef TASR_CUPTI_DLL
    HMODULE dll{};
    CUpti_SubscriberHandle sub{};
    decltype(&cuptiUnsubscribe) unsubscribe{};
    static void CUPTIAPI callback(void* self,CUpti_CallbackDomain,CUpti_CallbackId,const void* data) {
        auto cb=static_cast<const CUpti_CallbackData*>(data);
        if (cb->callbackSite==CUPTI_API_EXIT && cb->functionReturnValue &&
            !*static_cast<const int*>(cb->functionReturnValue))
            static_cast<CaptureCounter*>(self)->count.fetch_add(1,std::memory_order_relaxed);
    }
#endif
public:
    void enable() {
#ifdef TASR_CUPTI_DLL
        dll=LoadLibraryExW(TASR_CUPTI_DLL,nullptr,LOAD_LIBRARY_SEARCH_DLL_LOAD_DIR|LOAD_LIBRARY_SEARCH_DEFAULT_DIRS);
        if (!dll) return;
        auto subscribe=reinterpret_cast<decltype(&cuptiSubscribe)>(GetProcAddress(dll,"cuptiSubscribe"));
        auto enableCallback=reinterpret_cast<decltype(&cuptiEnableCallback)>(GetProcAddress(dll,"cuptiEnableCallback"));
        unsubscribe=reinterpret_cast<decltype(unsubscribe)>(GetProcAddress(dll,"cuptiUnsubscribe"));
        if (!subscribe || !enableCallback || !unsubscribe || subscribe(&sub,callback,this)!=CUPTI_SUCCESS) return;
        for (auto id:{CUPTI_RUNTIME_TRACE_CBID_cudaStreamEndCapture_v10000,
                      CUPTI_RUNTIME_TRACE_CBID_cudaStreamEndCapture_ptsz_v10000}) {
            if (enableCallback(1,sub,CUPTI_CB_DOMAIN_RUNTIME_API,id)!=CUPTI_SUCCESS) return;
        }
        active=true;
#endif
    }
    ~CaptureCounter() {
#ifdef TASR_CUPTI_DLL
        if (sub) unsubscribe(sub);
        if (dll) FreeLibrary(dll);
#endif
    }
    bool available() const { return active; }
    unsigned read() const { return count.load(std::memory_order_relaxed); }
};

class ChunkMonitor final: public tasr::ChunkObserver {
    using Stage=tasr::ChunkStage;
    CaptureCounter graphs;
    size_t step{},sizes{},warmed{},captured{},index{},input{},actual{};
    size_t requests{},withCapture{};
    unsigned before{};
    Stage stage{};
    Clock::time_point started,warmStart;
    static double seconds(size_t n) {return double(n)/tasr::sampleRate;}
public:
    explicit ChunkMonitor(bool trace) { if (trace) graphs.enable(); }
    void configure(size_t stride,size_t total) override {
        step=stride;
        sizes=total;
        printf("[Chunk] %s | Graph 计数 %s\n",sizes?"固定长度":"动态长度，无固定预热",
               graphs.available()?"CUPTI":"不可用或已关闭");
        warmStart=Clock::now();
    }
    void start(Stage current,size_t raw,size_t length) override {
        stage=current;
        input=raw;
        actual=length;
        index=step && (stage==Stage::Warmup || stage==Stage::Preview) ? actual/step : 0;
        if (stage==Stage::Warmup)
            printf("[预热] Chunk %zu/%zu  %.2f s ...\n",index,sizes,seconds(actual));
        before=graphs.read();
        started=Clock::now();
    }
    void finish() override {
        double ms=elapsed(started);
        unsigned total=graphs.read(), added=total-before;
        const bool warm=stage==Stage::Warmup;
        const char* label=warm?"预热":stage==Stage::Preview?"预览":stage==Stage::Segment?"分段":"松键";
        if (warm) {
            ++warmed;
            if (added) ++captured;
        } else {
            ++requests;
            if (added) ++withCapture;
        }
        std::string id=index ? std::to_string(index)+"/"+std::to_string(sizes) : "动态";
        std::string line="["+std::string(label)+"] Chunk "+id;
        char timing[128];
        snprintf(timing,sizeof timing,"  %.2f s -> %.2f s | %.1f ms",seconds(input),seconds(actual),ms);
        line+=timing;
        if (warm) {
            line+=" | 预热 "+std::to_string(warmed)+"/"+std::to_string(sizes);
            line+="  触发捕获 "+(graphs.available()?std::to_string(captured):"N/A");
        } else {
            line+=" | 触发捕获 "+(graphs.available()?std::to_string(withCapture):"N/A")
                +"/"+std::to_string(requests)+" chunks";
        }
        line+=" | Graph "+(graphs.available()?"+"+std::to_string(added)+" / 累计 "+std::to_string(total):"N/A");
        if (warm) {
            snprintf(timing,sizeof timing," | 预热累计 %.1f ms",elapsed(warmStart));
            line+=timing;
        }
        puts(line.c_str());
    }
    void reuse() override { puts("[松键] 复用已确认文本 | 无新增 Chunk | 解码 0 ms"); }
};
