#include <tasr/engine.h>
#include <audiocpp.h>
#include <cstdio>
#include <algorithm>
#include <cctype>
#include <fstream>
#include <stdexcept>

namespace tasr {
static void check(audiocpp_status status) {
    if (status != AUDIOCPP_OK) {
        auto msg = audiocpp_last_error();
        throw std::runtime_error(msg && *msg ? msg : audiocpp_status_string(status));
    }
}

struct Engine::Impl {
    audiocpp_registry* registry{};
    audiocpp_model* model{};
    audiocpp_session* session{};
    bool cuda=false;
    ~Impl() {
        if (session) audiocpp_session_free(session);
        if (model) audiocpp_model_free(model);
        if (registry) audiocpp_registry_free(registry);
    }
    void load(const std::filesystem::path& path, const std::filesystem::path& vendor) {
        const auto spec=(vendor/"shards.json").u8string();
        if (!std::filesystem::exists(path)) throw std::runtime_error("Model path missing. Set TASR_MODEL.");
        check(audiocpp_registry_create(nullptr, &registry));
        audiocpp_model_config config{};
        config.family_hint = "qwen3_asr";
        if (std::filesystem::exists(path/"model.safetensors.index.json"))
            config.model_spec_override=spec.c_str();
        check(audiocpp_model_load(registry, path.u8string().c_str(), &config, nullptr, &model));
        std::unique_ptr<audiocpp_options, decltype(&audiocpp_options_free)> opts(
            audiocpp_options_create(), audiocpp_options_free);
        // Installations predating backend.txt shipped only the CUDA library.
        std::string requested = "cuda";
        if (std::ifstream file{vendor/"backend.txt"}; file) {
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
        std::string actual=name?name:"";
        std::transform(actual.begin(),actual.end(),actual.begin(),[](unsigned char c){ return char(std::tolower(c)); });
        if (actual!=requested)
            throw std::runtime_error("Requested backend unavailable: " + requested);
        cuda=actual=="cuda";
    }
};

Engine::Engine(const std::filesystem::path& model, const std::filesystem::path& vendor)
    : impl_(std::make_unique<Impl>()) {
    impl_->load(model, vendor);
    decode(Samples(sampleRate));
}

Engine::~Engine() = default;
bool Engine::usesCuda() const { return impl_->cuda; }

std::string Engine::decode(const Samples& pcm, const std::string& prompt) {
    std::unique_ptr<audiocpp_request, decltype(&audiocpp_request_free)> req(
        audiocpp_request_create(), audiocpp_request_free);
    check(audiocpp_request_set_audio(req.get(), pcm.data(), pcm.size(), sampleRate, 1));
    check(audiocpp_request_set_text(req.get(), prompt.c_str(), ""));
    audiocpp_result* result{};
    check(audiocpp_session_run(impl_->session, req.get(), &result));
    std::unique_ptr<audiocpp_result, decltype(&audiocpp_result_free)> guard(result, audiocpp_result_free);
    const char *text{}, *language{};
    check(audiocpp_result_text(result, &text, &language));
    return text ? text : "";
}
}
