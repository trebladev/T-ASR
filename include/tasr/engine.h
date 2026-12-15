#pragma once
#include <tasr/audio.h>
#include <filesystem>
#include <memory>
#include <string>

namespace tasr {
// One offline session. Serialize calls to decode across all users.
class Engine {
public:
    explicit Engine(const std::filesystem::path& model,
                    const std::filesystem::path& vendor = "vendor");
    ~Engine();
    bool usesCuda() const;
    std::string decode(const Samples& pcm, const std::string& prompt = {});
private:
    struct Impl;
    std::unique_ptr<Impl> impl_;
};
}
