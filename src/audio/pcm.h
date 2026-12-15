#pragma once
#include <tasr/audio.h>
#include <filesystem>
#include <fstream>
#include <stdexcept>

namespace tasr {
inline Samples readPcm(const std::filesystem::path& path) {
    std::ifstream file(path, std::ios::binary);
    Samples pcm;
    short sample;
    while (file.read(reinterpret_cast<char*>(&sample),2)) pcm.push_back(sample/32768.f);
    if (pcm.empty()) throw std::runtime_error("Empty or missing PCM file");
    return pcm;
}
}
