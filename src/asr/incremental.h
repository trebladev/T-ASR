#pragma once
#include <algorithm>
#include <cmath>
#include <cctype>
#include <string>
#include <tasr/audio.h>
#include "preview_buckets.h"

// 16 kHz mono. Each snapshot extends the previous one. Only one worker
// touches a recording at a time, including the final pass after release.
class Incremental {
    using Audio = tasr::Samples;
    static constexpr size_t frame=320, hangover=30*frame;
    size_t scanned=0, start=0, voicedEnd=0, cut=0, voicedFrames=0;
    double noise=0.0003;
    std::string confirmed, hint, confirmedRaw, raw;
    void scan(const Audio& pcm) {
        while (scanned+frame<=pcm.size()) {
            double energy=0;
            for (size_t i=0;i<frame;++i) energy+=pcm[scanned+i]*pcm[scanned+i];
            scanned+=frame;
            double rms=std::sqrt(energy/frame);
            if (rms>std::max(0.0008,noise*3)) {
                voicedEnd=scanned;
                ++voicedFrames;
            } else {
                noise=0.95*noise+0.05*rms;
                // Cut inside the pause, leaving padding on both sides.
                if (voicedFrames>=6 && scanned-voicedEnd>=hangover) {
                    cut=voicedEnd+hangover/2;
                    voicedFrames=0;
                }
            }
        }
    }
    static std::string join(std::string a,const std::string& b) {
        auto asciiWord=[](unsigned char c){return c<128 && std::isalnum(c);};
        if (!a.empty() && !b.empty() && asciiWord(a.back()) && asciiWord(b.front())) a+=' ';
        return a+b;
    }
public:
    struct Decoded {
        std::string text, raw;
        Decoded(const std::string& value) : text(value), raw(value) {}
        Decoded(std::string normalized, std::string original)
            : text(std::move(normalized)), raw(std::move(original)) {}
    };
    const std::string& rawText() const { return raw; }
    const std::string& nextHint() const { return hint; }
    template<class Decode>
    std::string process(const Audio& pcm,bool final,Decode decode,
                        tasr::PreviewBuckets buckets=tasr::PreviewBuckets("0"),
                        tasr::ChunkObserver* observer=nullptr) {
        scan(pcm);
        if (cut>start) {
            if (observer) observer->start(tasr::ChunkStage::Segment,cut-start,cut-start);
            Decoded segment=decode(Audio(pcm.begin()+start,pcm.begin()+cut),hint);
            if (observer) observer->finish();
            if (!segment.text.empty()) {
                confirmed=join(confirmed,segment.text);
                confirmedRaw=join(confirmedRaw,segment.raw);
                hint=segment.text;
                start=cut;
            }
        }
        raw=confirmedRaw;
        if (start && voicedEnd<=start) {
            if (!final || std::none_of(pcm.begin()+scanned,pcm.end(),
                    [](float x){return std::abs(x)>0.001f;})) {
                if (final && observer) observer->reuse();
                return confirmed;
            }
        }
        if (!final && (!voicedEnd || scanned-voicedEnd>=hangover)) return confirmed;
        // Keep the full uncommitted tail for final decoding, including quiet
        // utterances that never crossed the preview threshold.
        constexpr size_t window=tasr::PreviewBuckets::window;
        size_t first=final ? start : std::max(start,pcm.size()>window?pcm.size()-window:0);
        Audio preview(pcm.begin()+first,pcm.end());
        if (!final) preview.resize(buckets.paddedSize(preview.size()));
        if (observer) observer->start(final?tasr::ChunkStage::Final:tasr::ChunkStage::Preview,
                                      pcm.size()-first,preview.size());
        Decoded tail=decode(preview,hint);
        if (observer) observer->finish();
        raw=join(confirmedRaw,tail.raw);
        if (!tail.text.empty()) hint=tail.text;
        return join(confirmed,tail.text);
    }
};
