#define NOMINMAX
#include <tasr/recognizer.h>
#include "asr/incremental.h"
#include "text/vocabulary.h"
#include "text/digits.h"
#include <utility>

namespace tasr {
struct Recognizer::Impl {
    Engine& engine;
    VocabularyPaths paths;
    VocabularyStore vocabulary;
    Incremental stream;

    Impl(Engine& model, VocabularyPaths files) : engine(model), paths(std::move(files)) {}

    std::string decode(const Samples& pcm, const std::string& hint) {
        const auto& terms = vocabulary->terms;
        auto raw = engine.decode(pcm, terms.prompt(hint));
        return dictation::formatDigits(terms.normalize(raw));
    }
};

Recognizer::Recognizer(Engine& engine, VocabularyPaths paths)
    : impl_(std::make_unique<Impl>(engine, std::move(paths))) {
    begin();
}

Recognizer::~Recognizer() = default;

void Recognizer::begin() {
    const auto& paths = impl_->paths;
    impl_->vocabulary.reload(paths.base.c_str(), paths.extra.c_str(), paths.rules.c_str());
    impl_->stream = Incremental{};
}

std::string Recognizer::process(const Samples& pcm, bool final) {
    auto result = impl_->stream.process(pcm, final, [this](const Samples& audio, const std::string& hint) {
        return impl_->decode(audio, hint);
    });
    return impl_->vocabulary->replace(result);
}

std::string Recognizer::run(const Samples& pcm) {
    return impl_->vocabulary->replace(impl_->decode(pcm, {}));
}
}
