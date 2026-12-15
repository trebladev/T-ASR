#pragma once
#include <tasr/engine.h>

namespace tasr {
enum class ChunkStage { Warmup, Preview, Segment, Final };
// Optional synchronous diagnostics. The observer must outlive the recognizer.
struct ChunkObserver {
    virtual void configure(size_t stepSamples, size_t sizes) = 0;
    virtual void start(ChunkStage stage, size_t inputSamples, size_t decodeSamples) = 0;
    virtual void finish() = 0;
    virtual void reuse() = 0;
    virtual ~ChunkObserver() = default;
};
struct VocabularyMatch {
    std::string topic, hint;
};
struct VocabularyPaths {
    std::string base = "config/terms.txt";
    std::string extra = "config/infra.txt";
    std::string rules = "config/regex.txt";
    std::string hints = "config/hints.tsv";
};

// Engine must outlive this object. All methods are called serially.
class Recognizer {
public:
    explicit Recognizer(Engine& engine, VocabularyPaths paths = {}, ChunkObserver* observer=nullptr);
    ~Recognizer();
    // Start a new recording and refresh its vocabulary.
    void begin();
    // Pass the full, growing recording on each update.
    std::string process(const Samples& pcm, bool final, VocabularyMatch* nextMatch=nullptr);
    // Last process() transcript before normalization, valid until begin/process.
    const std::string& rawText() const;
    // Independent whole-file transcription using the current vocabulary.
    std::string run(const Samples& pcm);
private:
    struct Impl;
    std::unique_ptr<Impl> impl_;
};
}
