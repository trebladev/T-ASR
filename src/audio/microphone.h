#pragma once
#include <windows.h>
#include <mmsystem.h>
#include <tasr/audio.h>
#include <algorithm>
#include <stdexcept>
#include <utility>
#include <array>
#include <cmath>

// A ring of 20 ms PCM buffers. Only the desktop thread touches this object.
class Microphone {
    HWAVEIN device{};
    struct Block { WAVEHDR hdr{}; short data[320]{}; };
    std::array<Block, 32> blocks{};
    size_t head{};
    tasr::Samples samples;
    void append(Block& b) {
        for (size_t i=0; i<b.hdr.dwBytesRecorded/2; ++i) {
            float x=b.data[i]/32768.f;
            peak=std::max(peak,std::abs(x));
            samples.push_back(x);
        }
    }
    static void verify(MMRESULT result) {
        if (result!=MMSYSERR_NOERROR) throw std::runtime_error("Cannot open or read the default microphone.");
    }
public:
    const tasr::Samples& captured() const { return samples; }
    float peak{};
    ~Microphone() { stop(); }
    void start() {
        WAVEFORMATEX format{WAVE_FORMAT_PCM,1,tasr::sampleRate,2*tasr::sampleRate,2,16,0};
        head=0;
        samples.clear();
        verify(waveInOpen(&device,WAVE_MAPPER,&format,0,0,CALLBACK_NULL));
        for (auto& b:blocks) {
            b.hdr={};
            b.hdr.lpData=reinterpret_cast<char*>(b.data);
            b.hdr.dwBufferLength=sizeof b.data;
            verify(waveInPrepareHeader(device,&b.hdr,sizeof b.hdr));
            verify(waveInAddBuffer(device,&b.hdr,sizeof b.hdr));
        }
        verify(waveInStart(device));
    }
    void read() {
        peak=0;
        while (blocks[head].hdr.dwFlags&WHDR_DONE) {
            auto& b=blocks[head];
            append(b);
            b.hdr.dwBytesRecorded=0;
            verify(waveInAddBuffer(device,&b.hdr,sizeof b.hdr));
            head=(head+1)%blocks.size();
        }
    }
    tasr::Samples stop() {
        if (device) {
            waveInReset(device);
            for (size_t i=0;i<blocks.size();++i) {
                auto& b=blocks[(head+i)%blocks.size()];
                if (b.hdr.dwFlags&WHDR_DONE) append(b);
                if (b.hdr.dwFlags&WHDR_PREPARED) waveInUnprepareHeader(device,&b.hdr,sizeof b.hdr);
            }
            waveInClose(device);
            device=nullptr;
        }
        return std::move(samples);
    }
};
