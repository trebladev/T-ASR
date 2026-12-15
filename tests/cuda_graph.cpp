#include <cupti.h>
#include <cuda_runtime_api.h>
#include "asr/preview_buckets.h"
#include <tasr/engine.h>
#include "audio/pcm.h"
#include "text/terms.h"
#include <atomic>
#include <cstdio>
#include <cstring>
#include <chrono>
#include <stdexcept>

static std::atomic<int> beginCount{},endCount{},instantiate{},update{},launch{},failed{};
static void CUPTIAPI record(void*, CUpti_CallbackDomain, CUpti_CallbackId, const void* raw) {
    auto cb = static_cast<const CUpti_CallbackData*>(raw);
    if(cb->callbackSite!=CUPTI_API_EXIT) return;
    auto match=[&](const char* name){ return !strncmp(cb->functionName,name,strlen(name)); };
    if(match("cudaStreamBeginCapture")) ++beginCount;
    else if(match("cudaStreamEndCapture")) ++endCount;
    else if(match("cudaGraphInstantiate")) ++instantiate;
    else if(match("cudaGraphExecUpdate")) ++update;
    else if(match("cudaGraphLaunch")) ++launch;
    else return;
    if(cb->functionReturnValue && *static_cast<const int*>(cb->functionReturnValue)) ++failed;
}
static void check(CUptiResult status){
    if(status!=CUPTI_SUCCESS) throw std::runtime_error("CUPTI status "+std::to_string(status));
}

static size_t freeMiB() {
    size_t available{},total{};
    if(cudaMemGetInfo(&available,&total)!=cudaSuccess) throw std::runtime_error("cudaMemGetInfo");
    return available/1048576;
}

static void sweep(tasr::Engine& model,const tasr::Samples& audio,const Terms& terms,const std::string& count) {
    tasr::PreviewBuckets profile(count);
    if(audio.size()<7*tasr::sampleRate+640) throw std::runtime_error("Sweep needs 7.04s PCM");
    int buckets=std::stoi(count);
    using Clock=std::chrono::steady_clock;
    auto before=freeMiB();
    auto start=Clock::now();
    beginCount=0;
    profile.warm([&](const tasr::Samples& silence){model.decode(silence,terms.context);});
    if(failed) throw std::runtime_error("Warmup failed");
    auto elapsed=[](auto t){return std::chrono::duration<double,std::milli>(Clock::now()-t).count();};
    fprintf(stderr,"WARM %d %.0fms %d captures free=%zu->%zu MiB\n",buckets,elapsed(start),beginCount.load(),before,freeMiB());
    for(int pass=0;pass<4;++pass) {
        for(int i=1;i<=14;++i) {
            size_t n=std::min(audio.size(),size_t(i*tasr::sampleRate/2+640));
            tasr::Samples pcm(audio.begin(),audio.begin()+n);
            pcm.resize(profile.paddedSize(n));
            beginCount=endCount=instantiate=update=launch=failed=0;
            auto t=Clock::now();
            auto text=model.decode(pcm,terms.context);
            auto ms=elapsed(t);
            if(failed || beginCount!=endCount) throw std::runtime_error("CUDA errors");
            fprintf(stderr,"ROW %d %d %d %zu %d %d %.2f %zu %s\n",buckets,pass,i,pcm.size(),beginCount.load(),launch.load(),ms,freeMiB(),text.c_str());
        }
    }
}

int wmain(int argc,wchar_t** argv) try {
    if(argc<3 || argc>5 || (argc==5 && std::wstring_view(argv[4])!=L"timing"))
        throw std::runtime_error("Expected model directory and PCM file [bucket_count [timing]]");
    auto audio=tasr::readPcm(argv[2]);
    if(audio.size()<4*tasr::sampleRate) throw std::runtime_error("Need at least 4s of audio");
    CUpti_SubscriberHandle sub{};
    if(argc<5) check(cuptiSubscribe(&sub,record,nullptr));
    if(argc<5) check(cuptiEnableDomain(1,sub,CUPTI_CB_DOMAIN_RUNTIME_API));
    tasr::Engine model(argv[1]);
    Terms terms;
    if(argc>=4) {
        sweep(model,audio,terms,std::filesystem::path(argv[3]).u8string());
        if(argc<5) check(cuptiUnsubscribe(sub));
        return 0;
    }
    auto run=[&](const char* label,double seconds,const std::string& prompt) {
        tasr::Samples pcm(audio.begin(),audio.begin()+size_t(seconds*tasr::sampleRate));
        beginCount=endCount=instantiate=update=launch=failed=0;
        fprintf(stderr,"START %s\n",label);
        auto t=std::chrono::steady_clock::now();
        auto text=model.decode(pcm,prompt);
        double ms=std::chrono::duration<double,std::milli>(std::chrono::steady_clock::now()-t).count();
        fprintf(stderr,"RESULT %s %.1fs %zuB %zuB begin=%d end=%d inst=%d update=%d launch=%d errors=%d %.1fms\n",
                label,seconds,prompt.size(),text.size(),beginCount.load(),endCount.load(),instantiate.load(),
                update.load(),launch.load(),failed.load(),ms);
    };
    for(int i=0;i<5;++i) run("fixed",2,terms.context);
    for(int i=0;i<6;++i) run("alternate",i%2?2:4,terms.context);
    for(int i=0;i<6;++i) run("prompt",2,i%2?terms.context:terms.prompt("推理"));
    for(int i=1;i<=14 && i*tasr::sampleRate/2<=audio.size();++i) run("growing",i*0.5,terms.context);
    for(int i=0;i<12;++i) run("pairs",(i/2)%2?2:4,terms.context);
    audio.resize(2*tasr::sampleRate);
    audio.resize(4*tasr::sampleRate,0.f);
    for(int i=0;i<8;++i) run("padded",(i/2)%2?2:4,terms.context);
    check(cuptiUnsubscribe(sub));
    return 0;
} catch(const std::exception& e){fprintf(stderr,"%s\n",e.what());return 1;}
