#pragma once
#include <tasr/audio.h>
#include <chrono>
#include <cstdio>
#include <future>
#include <optional>
#include <string>
#include <utility>

// One UI thread schedules work for one serial recognizer. A canceled preview
// may still be running when a new recording starts. Never reuse its text.
template<class Recognizer>
class DictationSession {
    Recognizer& recognizer;
    using Result = decltype(recognizer.process(std::declval<const tasr::Samples&>(),false));
    std::future<Result> pending;
    size_t lastFrame = 0;
    bool discard = false;

    bool ready() const {
        return pending.wait_for(std::chrono::milliseconds(0)) == std::future_status::ready;
    }

    void submit(tasr::Samples pcm, bool final) {
        auto task = [this, audio=std::move(pcm), prior=std::move(pending),
                     first=lastFrame==0, final]() mutable {
            if (prior.valid()) {
                prior.wait();
                prior = {};
            }
            if (first) recognizer.begin();
            return recognizer.process(audio, final);
        };
        pending = std::async(std::launch::async, std::move(task));
    }

public:
    explicit DictationSession(Recognizer& model) : recognizer(model) {}
    ~DictationSession() { wait(); }
    void wait() const { if (pending.valid()) pending.wait(); }
    void start() {
        lastFrame = 0;
        discard = false;
    }
    void cancel() { discard = true; }
    bool canceled() const { return discard; }

    std::optional<Result> update(const tasr::Samples& source, size_t end, bool demoEnd) {
        std::optional<Result> text;
        if (pending.valid()) {
            if (!ready()) return {};
            try {
                auto result = pending.get();
                if (lastFrame) text = std::move(result);
            } catch (const std::exception& e) {
                std::fprintf(stderr, "Preview: %s\n", e.what());
            }
        }
        if (end > lastFrame && (end-lastFrame >= tasr::sampleRate/2 || demoEnd)) {
            submit(tasr::Samples(source.begin(), source.begin()+end), false);
            lastFrame = end;
        }
        return text;
    }

    void finish(tasr::Samples audio) { submit(std::move(audio), true); }
    std::optional<Result> poll() {
        if (!pending.valid() || !ready()) return {};
        return pending.get();
    }
};
