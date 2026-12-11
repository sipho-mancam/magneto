#include <gtest/gtest.h>
#include "SpeechSegmenter.h"
#include "AudioCapture.h"
#include <algorithm>
#include <cmath>
#include <numbers>

namespace {
std::vector<float> speech(std::size_t count) {
    std::vector<float> result(count);
    for (std::size_t i = 0; i < count; ++i)
        result[i] = 0.2f * std::sin(2.0 * std::numbers::pi * 2000.0 * i / magneto::AudioCapture::sampleRate);
    return result;
}
std::vector<std::vector<float>> audioSegments(const std::vector<magneto::SpeechSegmenter::Event>& events) {
    std::vector<std::vector<float>> result;
    for (const auto& event : events) {
        if (event.type == magneto::SpeechSegmenter::Event::Type::Audio)
            result.push_back(event.audio);
    }
    return result;
}

std::size_t eventCount(const std::vector<magneto::SpeechSegmenter::Event>& events,
                       magneto::SpeechSegmenter::Event::Type type) {
    return std::count_if(events.begin(), events.end(), [type](const auto& event) { return event.type == type; });
}
}

TEST(SpeechSegmenterTest, IgnoresSilenceAndResets) {
    magneto::SpeechSegmenter segmenter;
    std::vector<float> silence(44100, 0.0f);
    EXPECT_TRUE(segmenter.process(silence.data(), silence.size()).empty());
    EXPECT_TRUE(segmenter.finish().empty());
    EXPECT_TRUE(segmenter.finish().empty());
}

TEST(SpeechSegmenterTest, EmitsDuringLongSpeechAndFlushesTail) {
    magneto::SpeechSegmenter segmenter;
    auto audio = speech(5 * magneto::AudioCapture::sampleRate);
    std::vector<std::vector<float>> segments;
    for (std::size_t offset = 0; offset < audio.size();) {
        const auto count = std::min<std::size_t>(1379, audio.size() - offset);
        auto ready = audioSegments(segmenter.process(audio.data() + offset, count));
        segments.insert(segments.end(), ready.begin(), ready.end());
        offset += count;
    }
    ASSERT_EQ(segments.size(), 1);
    EXPECT_GE(segments[0].size(), 4 * magneto::AudioCapture::sampleRate);
    auto tail = audioSegments(segmenter.finish());
    ASSERT_EQ(tail.size(), 1);
    EXPECT_EQ(segments[0].size() + tail[0].size(), audio.size());
    EXPECT_TRUE(segmenter.finish().empty());
}

TEST(SpeechSegmenterTest, PreservesSpeechOnsetAndFinalizesOnSilence) {
    magneto::SpeechSegmenter segmenter;
    std::vector<float> silence(512 * 80, 0.0f);
    auto voice = speech(512 * 20);
    EXPECT_TRUE(segmenter.process(silence.data(), silence.size()).empty());
    EXPECT_TRUE(audioSegments(segmenter.process(voice.data(), voice.size())).empty());
    auto ready = audioSegments(segmenter.process(silence.data(), silence.size()));
    ASSERT_EQ(ready.size(), 1);
    const auto onset = std::search(ready[0].begin(), ready[0].end(), voice.begin(), voice.end());
    EXPECT_NE(onset, ready[0].end());
    EXPECT_TRUE(segmenter.finish().empty());
}

TEST(SpeechSegmenterTest, SplitsAtBriefPauseWithoutEmittingSilenceTwice) {
    magneto::SpeechSegmenter segmenter;
    auto voice = speech(3 * magneto::AudioCapture::sampleRate);
    std::vector<float> silence(512 * 80, 0.0f);
    EXPECT_TRUE(audioSegments(segmenter.process(voice.data(), voice.size())).empty());
    auto ready = audioSegments(segmenter.process(silence.data(), silence.size()));
    ASSERT_EQ(ready.size(), 1);
    EXPECT_GT(ready[0].size(), voice.size());
    EXPECT_TRUE(segmenter.finish().empty());
}

TEST(SpeechSegmenterTest, DetectsLowPitchedVoicedAudio) {
    magneto::SpeechSegmenter segmenter;
    std::vector<float> voice(44100);
    for (std::size_t i = 0; i < voice.size(); ++i)
        voice[i] = 0.2f * std::sin(2.0 * std::numbers::pi * 200.0 * i / magneto::AudioCapture::sampleRate);
    EXPECT_TRUE(audioSegments(segmenter.process(voice.data(), voice.size())).empty());
    EXPECT_EQ(audioSegments(segmenter.finish()).size(), 1);
}

TEST(SpeechSegmenterTest, EndsCommandAtExactlyTwoSecondsOfSilence) {
    using Type = magneto::SpeechSegmenter::Event::Type;
    magneto::SpeechSegmenter segmenter;
    auto voice = speech(441 * 20);
    std::vector<float> silence(2 * magneto::AudioCapture::sampleRate, 0.0f);
    EXPECT_TRUE(segmenter.process(silence.data(), silence.size()).empty());
    auto start = segmenter.process(voice.data(), voice.size());
    ASSERT_EQ(eventCount(start, Type::CommandStarted), 1);
    EXPECT_EQ(eventCount(start, Type::CommandEnded), 0);
    auto before = segmenter.process(silence.data(), silence.size() - 1);
    EXPECT_EQ(eventCount(before, Type::CommandEnded), 0);
    auto atThreshold = segmenter.process(silence.data(), 1);
    EXPECT_EQ(eventCount(atThreshold, Type::CommandEnded), 1);
    EXPECT_EQ(eventCount(segmenter.process(silence.data(), silence.size()), Type::CommandEnded), 0);
}

TEST(SpeechSegmenterTest, ShortPauseAndResumedSpeechRemainOneCommand) {
    using Type = magneto::SpeechSegmenter::Event::Type;
    magneto::SpeechSegmenter segmenter;
    auto voice = speech(441 * 20);
    std::vector<float> silence(2 * magneto::AudioCapture::sampleRate, 0.0f);
    EXPECT_EQ(eventCount(segmenter.process(voice.data(), voice.size()), Type::CommandStarted), 1);
    EXPECT_EQ(eventCount(segmenter.process(silence.data(), silence.size() - 441), Type::CommandEnded), 0);
    auto resumed = segmenter.process(voice.data(), voice.size());
    EXPECT_EQ(eventCount(resumed, Type::CommandStarted), 0);
    EXPECT_EQ(eventCount(resumed, Type::CommandEnded), 0);
    EXPECT_EQ(eventCount(segmenter.process(silence.data(), silence.size() - 1), Type::CommandEnded), 0);
    EXPECT_EQ(eventCount(segmenter.process(silence.data(), 1), Type::CommandEnded), 1);
}

TEST(SpeechSegmenterTest, BriefVadActivityRestartsSilenceTimer) {
    using Type = magneto::SpeechSegmenter::Event::Type;
    magneto::SpeechSegmenter segmenter;
    auto voice = speech(441 * 20);
    std::vector<float> silence(2 * magneto::AudioCapture::sampleRate, 0.0f);
    EXPECT_EQ(eventCount(segmenter.process(voice.data(), voice.size()), Type::CommandStarted), 1);
    EXPECT_EQ(eventCount(segmenter.process(silence.data(), silence.size() - 441), Type::CommandEnded), 0);
    auto activity = segmenter.process(voice.data(), 441);
    EXPECT_EQ(eventCount(activity, Type::CommandStarted), 0);
    EXPECT_EQ(eventCount(activity, Type::CommandEnded), 0);
    std::size_t offset = 0;
    while (offset < silence.size() - 1) {
        const auto count = std::min<std::size_t>(1379, silence.size() - 1 - offset);
        EXPECT_EQ(eventCount(segmenter.process(silence.data() + offset, count), Type::CommandEnded), 0);
        offset += count;
    }
    EXPECT_EQ(eventCount(segmenter.process(silence.data() + offset, 1), Type::CommandEnded), 1);
}

TEST(SpeechSegmenterTest, ReportsCommandsInOrderAndDoesNotEndOnStop) {
    using Type = magneto::SpeechSegmenter::Event::Type;
    magneto::SpeechSegmenter segmenter;
    auto voice = speech(441 * 20);
    std::vector<float> stream = voice;
    stream.insert(stream.end(), 2 * magneto::AudioCapture::sampleRate, 0.0f);
    stream.insert(stream.end(), voice.begin(), voice.end());
    auto events = segmenter.process(stream.data(), stream.size());
    std::vector<Type> boundaries;
    for (const auto& event : events) {
        if (event.type != Type::Audio)
            boundaries.push_back(event.type);
    }
    EXPECT_EQ(boundaries, (std::vector<Type>{Type::CommandStarted, Type::CommandEnded, Type::CommandStarted}));
    EXPECT_EQ(eventCount(segmenter.finish(), Type::CommandEnded), 0);
    EXPECT_TRUE(segmenter.finish().empty());
}
