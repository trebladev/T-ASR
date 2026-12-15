#undef NDEBUG
#define NOMINMAX
#include "app/history.h"
#include <cassert>
#include <iterator>

int main() {
    history::Entry sample;
    sample.started={2026,12,0,15,9,5,3,42};
    sample.audio={-1.f,0.f,32767.f/32768.f};
    sample.audio.resize(16000);
    sample.raw="酷达\"\n\\";
    sample.normalized="CUDA";
    sample.text="CUDA。";
    sample.status="sent";
    sample.latencyMs=32;
    auto a=history::save("out/history-test",sample);
    auto b=history::save("out/history-test",sample);
    assert(a!=b);
    std::ifstream wave(a/"audio.wav",std::ios::binary);
    std::string data((std::istreambuf_iterator<char>(wave)),{});
    assert(data.size()==32044 && data.substr(0,4)=="RIFF" && data.substr(8,4)=="WAVE");
    assert(data.substr(44,6)==std::string("\x00\x80\x00\x00\xff\x7f",6));
    std::ifstream file(a/"result.json");
    std::string json((std::istreambuf_iterator<char>(file)),{});
    assert(json.find("2026-12-15T09:05:03.042")!=std::string::npos);
    assert(json.find("\"duration_ms\": 1000")!=std::string::npos);
    assert(json.find(R"(酷达\"\u000a\\)")!=std::string::npos);
    assert(json.find("CUDA。")!=std::string::npos);
    file.close();
    wave.close();
    for (const auto& dir : {a,b}) {
        std::filesystem::remove(dir/"audio.wav");
        std::filesystem::remove(dir/"result.json");
        std::filesystem::remove(dir);
    }
}
