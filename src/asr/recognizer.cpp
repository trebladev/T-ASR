#include <tasr/recognizer.h>
#include "asr/incremental.h"
#include "text/vocabulary.h"
#include "text/digits.h"
#include <utility>
#include <cstdlib>

namespace tasr {
struct Recognizer::Impl {
    Engine& engine;
    VocabularyPaths paths;
    VocabularyStore vocabulary;
    Incremental stream;
    PreviewBuckets buckets{"0"};
    ChunkObserver* observer{};

    Impl(Engine& model, VocabularyPaths files) : engine(model), paths(std::move(files)) {}

    Incremental::Decoded decode(const Samples& pcm, const std::string& hint) {
        auto raw = engine.decode(pcm, vocabulary->prompt(hint));
        // Finish reading the transcript before transferring it to history.
        auto normalized = dictation::formatDigits(vocabulary->terms->normalize(raw));
        return {std::move(normalized), std::move(raw)};
    }
};

Recognizer::Recognizer(Engine& engine, VocabularyPaths paths, ChunkObserver* observer)
    : impl_(std::make_unique<Impl>(engine, std::move(paths))) {
    impl_->observer=observer;
    begin();
#ifdef _MSC_VER
    char count[8]{};
    size_t length=0;
    if (getenv_s(&length,count,sizeof count,"TASR_PREVIEW_BUCKETS"))
        throw std::invalid_argument("Invalid TASR_PREVIEW_BUCKETS");
    impl_->buckets=PreviewBuckets(count);
#else
    if (auto count=std::getenv("TASR_PREVIEW_BUCKETS")) impl_->buckets=PreviewBuckets(count);
#endif
    const auto prompt=impl_->vocabulary->prompt({});
    impl_->buckets.warm([&](const Samples& silence){engine.decode(silence,prompt);},observer);
}

Recognizer::~Recognizer() = default;

void Recognizer::begin() {
    const auto& paths = impl_->paths;
    impl_->vocabulary.reload(paths.base, paths.extra, paths.rules, paths.hints);
    impl_->stream = Incremental{};
}

std::string Recognizer::process(const Samples& pcm, bool final, VocabularyMatch* nextMatch) {
    auto result = impl_->stream.process(pcm, final, [this](const Samples& audio, const std::string& hint) {
        return impl_->decode(audio, hint);
    },impl_->buckets,impl_->observer);
    if (nextMatch) impl_->vocabulary->prompt(impl_->stream.nextHint(),&nextMatch->topic,&nextMatch->hint);
    return impl_->vocabulary->replace(result);
}

const std::string& Recognizer::rawText() const { return impl_->stream.rawText(); }

std::string Recognizer::run(const Samples& pcm) {
    return impl_->vocabulary->replace(impl_->decode(pcm, {}).text);
}
}
