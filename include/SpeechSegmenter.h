#pragma once

#include "VADManager.h"
#include <deque>
#include <vector>

namespace magneto {

class SpeechSegmenter {
public:
    struct Event {
        enum class Type { CommandStarted, Audio, CommandEnded };
        Type type;
        std::vector<float> audio;
    };

    SpeechSegmenter();
    std::vector<Event> process(const float* samples, std::size_t count);
    std::vector<Event> finish();
    void reset();

private:
    void processFrame(const float* samples, std::size_t count,
                      std::vector<Event>& ready);
    VADManager m_vad;
    std::vector<float> m_frame;
    std::deque<float> m_preroll;
    std::vector<float> m_speech;
    bool m_active = false;
    bool m_commandActive = false;
    bool m_chunkHasVoice = false;
    std::size_t m_quietFrames = 0;
    std::size_t m_commandSilenceSamples = 0;
};

} // namespace magneto
