#pragma once
#include <tasr/engine.h>

namespace tasr {
struct VocabularyPaths {
    std::string base = "config/terms.txt";
    std::string extra = "config/infra.txt";
    std::string rules = "config/regex.txt";
    std::string hints = "config/hints.tsv";
};

// Engine must outlive this object. All methods are called serially.
class Recognizer {
public:
    explicit Recognizer(Engine& engine, VocabularyPaths paths = {});
    ~Recognizer();
    // Start a new recording and refresh its vocabulary.
    void begin();
    // Pass the full, growing recording on each update.
    std::string process(const Samples& pcm, bool final);
    // Independent whole-file transcription using the current vocabulary.
    std::string run(const Samples& pcm);
private:
    struct Impl;
    std::unique_ptr<Impl> impl_;
};
}
