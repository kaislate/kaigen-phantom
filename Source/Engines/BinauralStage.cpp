#include "BinauralStage.h"
#include <cmath>
#include <algorithm>

namespace
{
    // Mutually-prime-ish delay lengths keep the eight diffusers
    // decorrelated from each other (all < AllpassVoice::kRingSize).
    constexpr int kVoiceDelays[BinauralStage::kNumVoices] =
        { 47, 89, 149, 233, 337, 461, 607, 787 };
}

void BinauralStage::AllpassVoice::prepare(int delaySamples, float coefficient) noexcept
{
    delay = juce::jlimit(1, kRingSize - 1, delaySamples);
    g     = juce::jlimit(-0.95f, 0.95f, coefficient);
    reset();
}

void BinauralStage::AllpassVoice::reset() noexcept
{
    xHist.fill(0.0f);
    yHist.fill(0.0f);
    writePos = 0;
}

void BinauralStage::prepare(double sr, int /*maxBlockSize*/) noexcept
{
    sampleRate = sr;

    for (int v = 0; v < kNumVoices; ++v)
        voices[(size_t) v].prepare(kVoiceDelays[v], 0.62f);

    fillDefaultPans();
}

void BinauralStage::reset() noexcept
{
    for (auto& v : voices)
        v.reset();
}

void BinauralStage::fillDefaultPans() noexcept
{
    // Evenly spaced hard-ish spread: -1 ... +1.
    for (int v = 0; v < kNumVoices; ++v)
        voicePans[(size_t) v] = -1.0f + 2.0f * (float) v / (float) (kNumVoices - 1);
}

void BinauralStage::setVoicePan(int voiceIndex, float pan) noexcept
{
    if (voiceIndex >= 0 && voiceIndex < kNumVoices)
        voicePans[(size_t) voiceIndex] = juce::jlimit(-1.0f, 1.0f, pan);
}

void BinauralStage::process(juce::AudioBuffer<float>& buffer) noexcept
{
    switch (mode)
    {
        case BinauralMode::Spread:     applySpread(buffer);     break;
        case BinauralMode::VoiceSplit: applyVoiceSplit(buffer); break;
        case BinauralMode::Off:
        default:                                               break;
    }
}

void BinauralStage::applySpread(juce::AudioBuffer<float>& buffer) noexcept
{
    if (buffer.getNumChannels() < 2) return;
    if (width < 1e-5f) return;

    const int numSamples = buffer.getNumSamples();
    const float w = width;

    float* L = buffer.getWritePointer(0);
    float* R = buffer.getWritePointer(1);

    for (int i = 0; i < numSamples; ++i)
    {
        const float mid  = (L[i] + R[i]) * 0.5f;
        const float side = (L[i] - R[i]) * 0.5f;

        // M/S widening: boost side signal by width factor
        L[i] = mid + side * (1.0f + w);
        R[i] = mid - side * (1.0f + w);
    }
}

void BinauralStage::applyVoiceSplit(juce::AudioBuffer<float>& buffer) noexcept
{
    if (buffer.getNumChannels() < 2) return;
    if (width < 1e-5f) return;

    // Normalise the panned voice sum so the side level doesn't jump when
    // pans are edited (unit-RMS decorrelated voices ⇒ sqrt(Σ pan²)).
    float panSq = 0.0f;
    for (const auto p : voicePans)
        panSq += p * p;
    if (panSq < 1.0e-6f) return;
    const float norm = 1.0f / std::sqrt(panSq);

    const int numSamples = buffer.getNumSamples();
    float* L = buffer.getWritePointer(0);
    float* R = buffer.getWritePointer(1);

    for (int i = 0; i < numSamples; ++i)
    {
        // The bank operates on the mono content; the dry mid stays in place
        // so Voice-Split never collapses existing stereo material.
        const float mid = (L[i] + R[i]) * 0.5f;

        float side = 0.0f;
        for (int v = 0; v < kNumVoices; ++v)
            side += voices[(size_t) v].process(mid) * voicePans[(size_t) v];

        side *= norm * width;

        L[i] = mid + side;
        R[i] = mid - side;
    }
}
