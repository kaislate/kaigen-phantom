#pragma once
#include <JuceHeader.h>
#include <array>

enum class BinauralMode { Off, Spread, VoiceSplit };

/** Stereo finishing stage for the phantom signal.

 *  Off       – untouched.
 *  Spread    – classic M/S widening of the existing stereo image. Does
 *              nothing on mono material.
 *  Voice-Split – runs the mono sum through an 8-voice bank of decorrelated
 *              allpass diffusers and pans each voice independently, then
 *              rebuilds the side signal from the panned voice sum. Creates
 *              width from mono material too, and the voice pans make the
 *              spatial image adjustable (setVoicePan) instead of a fixed M/S
 *              multiplier.
 */
class BinauralStage
{
public:
    static constexpr int kNumVoices = 8;

    void prepare(double sampleRate, int maxBlockSize) noexcept;
    void reset() noexcept;

    void setMode(BinauralMode m) noexcept  { mode  = m; }
    void setWidth(float w) noexcept        { width = juce::jlimit(0.0f, 1.0f, w); }

    /** Stereo position of voice v (-1 = hard left, +1 = hard right).
     *  Overrides the default evenly-spaced layout; call after prepare(). */
    void setVoicePan(int voiceIndex, float pan) noexcept;

    void process(juce::AudioBuffer<float>& buffer) noexcept;

    bool isUsingBinaural() const noexcept { return mode != BinauralMode::Off; }

private:
    // First-order allpass diffuser: H(z) = (-g + z^-D) / (1 - g z^-D).
    // |g| < 1 keeps it stable; the delay ring is power-of-two masked.
    struct AllpassVoice
    {
        static constexpr int kRingSize = 1024;

        void prepare(int delaySamples, float coefficient) noexcept;
        void reset() noexcept;
        inline float process(float x) noexcept
        {
            const int readPos = (writePos - delay) & (kRingSize - 1);
            const float xd = xHist[(size_t) readPos];
            const float yd = yHist[(size_t) readPos];
            const float y  = -g * x + xd + g * yd;

            xHist[(size_t) writePos] = x;
            yHist[(size_t) writePos] = y;
            writePos = (writePos + 1) & (kRingSize - 1);
            return y;
        }

        std::array<float, kRingSize> xHist {};
        std::array<float, kRingSize> yHist {};
        int   writePos { 0 };
        int   delay    { 1 };
        float g        { 0.6f };
    };

    void applySpread(juce::AudioBuffer<float>& buffer) noexcept;
    void applyVoiceSplit(juce::AudioBuffer<float>& buffer) noexcept;
    void fillDefaultPans() noexcept;

    BinauralMode mode  = BinauralMode::Off;
    float        width = 0.5f;
    double       sampleRate = 44100.0;

    std::array<AllpassVoice, kNumVoices> voices;
    std::array<float, kNumVoices> voicePans {};
};
