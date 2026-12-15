#pragma once
#include <audiocpp.h>
#include "vocabulary.h"
#include "digits.h"
#include <chrono>
#include <filesystem>
#include <fstream>
#include <memory>
#include <stdexcept>
#include <vector>
#include <cstdio>
#include <string>

using Samples = std::vector<float>;
using Clock = std::chrono::steady_clock;
inline double elapsed(Clock::time_point t) {
    return std::chrono::duration<double, std::milli>(Clock::now()-t).count();
}
inline void check(audiocpp_status status) {
    if (status != AUDIOCPP_OK) {
        auto msg = audiocpp_last_error();
        throw std::runtime_error(msg && *msg ? msg : audiocpp_status_string(status));
    }
}

struct Engine {
    VocabularyStore vocabulary;
    audiocpp_registry* registry{};
    audiocpp_model* model{};
    audiocpp_session* session{};
    Engine() = default;
    Engine(const Engine&) = delete;
    ~Engine() {
        if (session) audiocpp_session_free(session);
        if (model) audiocpp_model_free(model);
        if (registry) audiocpp_registry_free(registry);
    }
    void load(const std::filesystem::path& path) {
        vocabulary.reload();
        if (!std::filesystem::exists(path)) throw std::runtime_error("Model path missing. Set TASR_MODEL.");
        check(audiocpp_registry_create(nullptr, &registry));
        audiocpp_model_config config{};
        config.family_hint = "qwen3_asr";
        if (std::filesystem::exists(path/"model.safetensors.index.json"))
            config.model_spec_override="vendor/shards.json";
        check(audiocpp_model_load(registry, path.u8string().c_str(), &config, nullptr, &model));
        std::unique_ptr<audiocpp_options, decltype(&audiocpp_options_free)> opts(
            audiocpp_options_create(), audiocpp_options_free);
        // Installations predating backend.txt shipped only the CUDA library.
        std::string requested = "cuda";
        if (std::ifstream file{"vendor/backend.txt"}; file) {
            if (!(file >> requested) || (requested != "cuda" && requested != "vulkan"))
                throw std::runtime_error("Invalid vendor/backend.txt. Run setup.ps1 again.");
        }
        check(audiocpp_options_set(opts.get(), "qwen3_asr.perf_mode",
                                   requested == "cuda" ? "cuda_perf" : "off"));
        check(audiocpp_options_set(opts.get(), "qwen3_asr.offline_batch_size", "1"));
        audiocpp_backend_config backend{requested.c_str(), 0, 4};
        check(audiocpp_session_create(model, "asr", "offline", &backend, opts.get(), &session));
        const char *name{}, *device{}, *desc{};
        int id{};
        check(audiocpp_session_backend(session, &name, &id, &device, &desc));
        printf("Backend: %s %s %s\n", name?name:"", device?device:"", desc?desc:"");
        if (!name || _stricmp(name,requested.c_str()))
            throw std::runtime_error("Requested backend unavailable: " + requested);
        run(Samples(16000));
    }
    std::string decode(const Samples& pcm,const std::string& preview) {
        std::unique_ptr<audiocpp_request, decltype(&audiocpp_request_free)> req(
            audiocpp_request_create(), audiocpp_request_free);
        check(audiocpp_request_set_audio(req.get(), pcm.data(), pcm.size(), 16000, 1));
        const auto& terms=vocabulary->terms;
        auto context=terms.prompt(preview);
        check(audiocpp_request_set_text(req.get(), context.c_str(), ""));
        audiocpp_result* result{};
        check(audiocpp_session_run(session, req.get(), &result));
        std::unique_ptr<audiocpp_result, decltype(&audiocpp_result_free)> guard(result, audiocpp_result_free);
        const char *text{}, *language{};
        check(audiocpp_result_text(result, &text, &language));
        return text ? dictation::formatDigits(terms.normalize(text)) : "";
    }
    std::string run(const Samples& pcm) {
        return vocabulary->replace(decode(pcm,{}));
    }
};
