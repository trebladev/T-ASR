#undef NDEBUG // Keep assertions active in Release builds.
#include "app/dictation.h"
#include <cassert>

struct FakeRecognizer {
    int recording = 0;
    std::promise<void> release;
    void begin() { ++recording; }
    std::string process(const tasr::Samples&, bool final) {
        if (recording == 1) release.get_future().wait();
        return std::to_string(recording) + (final ? " final" : " preview");
    }
};

int main() {
    FakeRecognizer model;
    DictationSession<FakeRecognizer> session(model);
    tasr::Samples audio(tasr::sampleRate);
    session.start();
    assert(!session.update(audio, audio.size(), false));
    session.cancel();
    session.start();
    assert(!session.update(audio, audio.size(), false));
    model.release.set_value();
    session.wait();
    assert(!session.update(audio, audio.size(), false));
    session.wait();
    assert(session.update(audio, audio.size(), false) == "2 preview");
    session.update(audio, audio.size(), false);
    session.finish(audio);
    session.wait();
    assert(session.poll() == "2 final");
    session.start();
    session.finish(audio);
    session.cancel();
    session.wait();
    assert(session.canceled());
    assert(session.poll() == "3 final");
    session.start();
    session.update(audio, audio.size(), false);
    session.finish(audio);
    session.wait();
    assert(!session.canceled() && session.poll() == "4 final");
}
