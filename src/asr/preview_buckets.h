#pragma once
#include <tasr/recognizer.h>
#include <algorithm>
#include <stdexcept>
#include <string_view>

namespace tasr {
// audio.cpp owns the actual CUDA graphs. Each size may exercise several graphs.
struct PreviewBuckets {
    static constexpr size_t window=8*sampleRate;
    size_t step=0;

    explicit PreviewBuckets(std::string_view count) {
        if (count.empty() || count=="0") return;
        if (count=="2") step=window/2;
        else if (count=="4") step=window/4;
        else if (count=="8") step=window/8;
        else if (count=="16") step=window/16;
        else throw std::invalid_argument("TASR_PREVIEW_BUCKETS must be 0, 2, 4, 8 or 16");
    }
    size_t paddedSize(size_t n) const {
        return step && n<=window ? (n+step-1)/step*step : n;
    }
    template<class Decode>
    void warm(Decode decode, ChunkObserver* observer=nullptr) const {
        if (observer) observer->configure(step,step?window/step:0);
        if (!step) return;
        for (size_t n=step;n<=window;n+=step) {
            Samples silence(n);
            if (observer) observer->start(ChunkStage::Warmup,n,n);
            for (int pass=0;pass<3;++pass) decode(silence);
            if (observer) observer->finish();
        }
    }
};
}
