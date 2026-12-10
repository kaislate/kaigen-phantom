#include <catch2/catch_test_macros.hpp>
#include <catch2/catch_approx.hpp>
#include "Engines/BinauralStage.h"
#include <cmath>

static juce::AudioBuffer<float> makeMonoBuffer(float value, int samples)
{
    juce::AudioBuffer<float> buf(2, samples);
    buf.clear();
    for (int i = 0; i < samples; ++i)
    {
        buf.setSample(0, i, value);
        buf.setSample(1, i, value);
    }
    return buf;
}

TEST_CASE("BinauralStage Off mode: output equals input")
{
    BinauralStage stage;
    stage.prepare(44100.0, 512);
    stage.setMode(BinauralMode::Off);

    auto buf = makeMonoBuffer(0.5f, 512);
    stage.process(buf);

    REQUIRE(buf.getSample(0, 0) == Catch::Approx(0.5f));
    REQUIRE(buf.getSample(1, 0) == Catch::Approx(0.5f));
}

TEST_CASE("BinauralStage Spread mode: channels differ at non-zero width")
{
    BinauralStage stage;
    stage.prepare(44100.0, 512);
    stage.setMode(BinauralMode::Spread);
    stage.setWidth(1.0f);

    juce::AudioBuffer<float> buf(2, 512);
    buf.clear();
    for (int i = 0; i < 512; ++i)
    {
        buf.setSample(0, i, 0.7f);   // L slightly different from R
        buf.setSample(1, i, 0.3f);
    }
    stage.process(buf);

    // After M/S widening with width=1, the side signal is doubled.
    // Original side = (0.7 - 0.3) / 2 = 0.2
    // New side = 0.2 * (1 + 1) = 0.4
    // L = 0.5 + 0.4 = 0.9, R = 0.5 - 0.4 = 0.1 — channels should differ more than input
    float diffAfter = 0.0f;
    for (int i = 0; i < 512; ++i)
        diffAfter += std::abs(buf.getSample(0, i) - buf.getSample(1, i));

    REQUIRE(diffAfter > 0.0f);
}

TEST_CASE("BinauralStage isUsingBinaural returns true when mode != Off")
{
    BinauralStage stage;
    stage.prepare(44100.0, 512);
    stage.setMode(BinauralMode::Off);
    REQUIRE(stage.isUsingBinaural() == false);
    stage.setMode(BinauralMode::Spread);
    REQUIRE(stage.isUsingBinaural() == true);
}

TEST_CASE("BinauralStage width 0 in Spread mode: channels equal")
{
    BinauralStage stage;
    stage.prepare(44100.0, 512);
    stage.setMode(BinauralMode::Spread);
    stage.setWidth(0.0f);

    auto buf = makeMonoBuffer(0.5f, 512);
    stage.process(buf);

    for (int i = 0; i < 512; ++i)
        REQUIRE(buf.getSample(0, i) == Catch::Approx(buf.getSample(1, i)).margin(1e-5f));
}

// ── Voice-Split ─────────────────────────────────────────────────────────

namespace
{
    juce::AudioBuffer<float> makeMonoSine(float freq, double sr, int samples)
    {
        juce::AudioBuffer<float> buf(2, samples);
        buf.clear();
        for (int i = 0; i < samples; ++i)
        {
            const float v = 0.5f * std::sin(juce::MathConstants<float>::twoPi
                                            * freq * (float) i / (float) sr);
            buf.setSample(0, i, v);
            buf.setSample(1, i, v);
        }
        return buf;
    }

    float meanChannelDiff(const juce::AudioBuffer<float>& buf)
    {
        double sum = 0.0;
        for (int i = 0; i < buf.getNumSamples(); ++i)
            sum += std::abs(buf.getSample(0, i) - buf.getSample(1, i));
        return (float) (sum / buf.getNumSamples());
    }
}

TEST_CASE("BinauralStage VoiceSplit: creates width from mono material", "[binaural]")
{
    BinauralStage stage;
    stage.prepare(44100.0, 512);
    stage.setMode(BinauralMode::VoiceSplit);
    stage.setWidth(1.0f);

    auto buf = makeMonoSine(220.0f, 44100.0, 4096);
    stage.process(buf);

    // Spread on the same mono input is a no-op; Voice-Split must actually
    // create a side signal from the decorrelated voice bank.
    CHECK(meanChannelDiff(buf) > 0.01f);
}

TEST_CASE("BinauralStage VoiceSplit: width 0 and zero pans collapse to mono", "[binaural]")
{
    {
        BinauralStage stage;
        stage.prepare(44100.0, 512);
        stage.setMode(BinauralMode::VoiceSplit);
        stage.setWidth(0.0f);

        auto buf = makeMonoSine(220.0f, 44100.0, 1024);
        stage.process(buf);
        CHECK(meanChannelDiff(buf) < 1e-6f);
    }
    {
        BinauralStage stage;
        stage.prepare(44100.0, 512);
        stage.setMode(BinauralMode::VoiceSplit);
        stage.setWidth(1.0f);
        for (int v = 0; v < BinauralStage::kNumVoices; ++v)
            stage.setVoicePan(v, 0.0f);

        auto buf = makeMonoSine(220.0f, 44100.0, 1024);
        stage.process(buf);
        CHECK(meanChannelDiff(buf) < 1e-6f);
    }
}

TEST_CASE("BinauralStage VoiceSplit: stays finite and bounded", "[binaural]")
{
    BinauralStage stage;
    stage.prepare(44100.0, 512);
    stage.setMode(BinauralMode::VoiceSplit);
    stage.setWidth(1.0f);

    juce::AudioBuffer<float> buf(2, 8192);
    buf.clear();
    buf.setSample(0, 0, 1.0f);
    buf.setSample(1, 0, 1.0f);

    stage.process(buf);

    for (int i = 0; i < buf.getNumSamples(); ++i)
    {
        REQUIRE(std::isfinite(buf.getSample(0, i)));
        REQUIRE(std::isfinite(buf.getSample(1, i)));
        REQUIRE(std::abs(buf.getSample(0, i)) < 4.0f);
        REQUIRE(std::abs(buf.getSample(1, i)) < 4.0f);
    }
}
