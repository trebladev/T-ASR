#pragma once
#include <windows.h>
#include <tasr/audio.h>
#include <algorithm>
#include <cstdint>
#include <cstdio>
#include <filesystem>
#include <fstream>
#include <stdexcept>
#include <string>
#include <vector>

namespace history {
namespace fs = std::filesystem;

struct Entry {
    SYSTEMTIME started{};
    tasr::Samples audio;
    std::string raw, normalized, text, status;
    long long latencyMs{};
};

inline fs::path root() {
    wchar_t path[32768]{};
    DWORD n=GetEnvironmentVariableW(L"LOCALAPPDATA",path,32768);
    if (!n || n>=32768) throw std::runtime_error("LOCALAPPDATA unavailable");
    return fs::path(path)/"T-ASR"/"history";
}

inline std::string quote(const std::string& text) {
    std::string out="\"";
    for (unsigned char c:text) {
        if (c<32) {
            char escape[7];
            sprintf_s(escape,"\\u%04x",unsigned(c));
            out+=escape;
        } else {
            if (c=='"' || c=='\\') out+='\\';
            out+=char(c);
        }
    }
    return out+'"';
}

inline void writeWave(const fs::path& path,const tasr::Samples& samples) {
    // Windows x64 uses little-endian integers, as does RIFF PCM.
    std::ofstream file;
    file.exceptions(std::ios::failbit|std::ios::badbit);
    file.open(path,std::ios::binary);
    auto put=[&](auto v){ file.write(reinterpret_cast<const char*>(&v),sizeof v); };
    uint32_t bytes=uint32_t(samples.size()*2);
    file.write("RIFF",4);
    put(36u+bytes);
    file.write("WAVEfmt ",8);
    put(16u);
    put(uint16_t(1));
    put(uint16_t(1));
    put(tasr::sampleRate);
    put(2*tasr::sampleRate);
    put(uint16_t(2));
    put(uint16_t(16));
    file.write("data",4);
    put(bytes);
    std::vector<int16_t> pcm;
    pcm.reserve(samples.size());
    for (float x:samples) pcm.push_back(int16_t(std::clamp(x*32768.f,-32768.f,32767.f)));
    file.write(reinterpret_cast<const char*>(pcm.data()),bytes);
    file.close();
}

inline fs::path save(const fs::path& base,const Entry& e) {
    const auto& t=e.started;
    char date[16],time[20];
    sprintf_s(date,"%04d-%02d-%02d",t.wYear,t.wMonth,t.wDay);
    sprintf_s(time,"%02d-%02d-%02d-%03d",t.wHour,t.wMinute,t.wSecond,t.wMilliseconds);
    const auto day=base/date;
    fs::create_directories(day);
    auto dir=day/time;
    for (unsigned i=1; !fs::create_directory(dir); ++i)
        dir=day/(std::string(time)+"-"+std::to_string(i));
    try {
        writeWave(dir/"audio.wav",e.audio);
        std::string clock(time);
        clock[2]=clock[5]=':';
        clock[8]='.';
        std::ofstream file;
        file.exceptions(std::ios::failbit|std::ios::badbit);
        file.open(dir/"result.json",std::ios::binary);
        file << "{\n  \"started_local\": \"" << date << "T" << clock << "\","
             << "\n  \"duration_ms\": " << e.audio.size()*1000/tasr::sampleRate
             << ",\n  \"release_to_result_ms\": " << e.latencyMs
             << ",\n  \"status\": " << quote(e.status)
             << ",\n  \"raw_text\": " << quote(e.raw)
             << ",\n  \"normalized_text\": " << quote(e.normalized)
             << ",\n  \"final_text\": " << quote(e.text) << "\n}\n";
        file.close();
    } catch (...) {
        std::error_code ec;
        fs::remove(dir/"result.json",ec);
        fs::remove(dir/"audio.wav",ec);
        fs::remove(dir,ec);
        throw;
    }
    return dir;
}
}
