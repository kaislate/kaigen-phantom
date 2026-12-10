// Source/UI/panels/RightPanel.cpp
#include "RightPanel.h"
#include "../Theme.h"
#include "../../PluginProcessor.h"
#include "../../Parameters.h"

namespace kaigen::phantom
{

namespace
{
    void drawSectionHeader(juce::Graphics& g, juce::Rectangle<int> bounds, const juce::String& title)
    {
        const auto labelFont = juce::Font(juce::FontOptions("Space Grotesk", 10.0f, juce::Font::bold))
                                   .withExtraKerningFactor(0.25f);
        Theme::drawEtchedText(g, title.toUpperCase(), bounds, juce::Justification::centred,
                              labelFont, Theme::textOnLightLabel);
    }
}

void RightPanel::setEnginePrefix(const juce::String& activePrefix,
                                    const juce::String& mirrorPrefix)
{
    this->activePrefix = activePrefix;

    // Skip inGainKnob — input_gain is global, not per-engine; its
    // PhantomKnob.isPerEngine() returns false and setEnginePrefix is a no-op.
    for (auto* k : { &saturationKnob, &shapeKnob, &skipKnob, &trimKnob,
                     &widthKnob, &outGainKnob })
        k->setEnginePrefix(activePrefix, mirrorPrefix);

    // ChoiceToggle retarget is single-arg (no mirror — choice mirroring is
    // handled by the WordSelector in the settings overlay for LINK mode).
    binauralToggle.setEnginePrefix(activePrefix);

    // Advanced-row mini knobs — all per-engine.
    for (auto& mk : miniKnobs)
        if (mk) mk->setEnginePrefix(activePrefix, mirrorPrefix);

    // WordSelector / ToggleGroup choice-param widgets still bound to a_*;
    // their setEnginePrefix lands in the next sub-commit.
}

juce::Rectangle<int> RightPanel::getVisualizerBounds() const noexcept
{
    juce::Rectangle<int> r = spectrum.getBounds();
    r = r.getUnion(samplerStrip.getBounds());
    r = r.getUnion(pitchDisplay.getBounds());
    r = r.getUnion(levelReadout.getBounds());
    r = r.getUnion(oscilloscope.getBounds());
    r = r.getUnion(inMeter.getBounds());
    r = r.getUnion(outMeter.getBounds());
    return r;
}

RightPanel::RightPanel(juce::AudioProcessorValueTreeState& a, PhantomProcessor& p)
    : apvts(a),
      saturationKnob(apvts, "a_harmonic_saturation", PhantomKnob::Size::Medium, "Saturation"),
      shapeKnob     (apvts, "a_synth_step",          PhantomKnob::Size::Medium, "Shape"),
      skipKnob      (apvts, "a_synth_skip",          PhantomKnob::Size::Medium, "Skip"),
      trimKnob      (apvts, "a_synth_trim",          PhantomKnob::Size::Small,  "Trim"),
      widthKnob     (apvts, "a_stereo_width",        PhantomKnob::Size::Medium, "Width"),
      inGainKnob         (apvts, "input_gain",       PhantomKnob::Size::Medium, "PKE"),
      outGainKnob        (apvts, "a_output_gain",    PhantomKnob::Size::Medium, "Out"),
      reverbKnob         (apvts, "reverb_mix",       PhantomKnob::Size::Small,  "Reverb"),
      reverbSourceToggle (apvts, "reverb_source",    "PHNTM"),
      inMeter       (p.peakInL,  p.peakInR),
      outMeter      (p.peakOutL, p.peakOutR),
      autoGainToggle(apvts, "input_gain_auto", "Auto"),
      binauralToggle(apvts, "a_binaural_mode", "BIN", 1),
      oscilloscope  (p),
      spectrum      (p, a),
      samplerStrip  (p, a),
      pitchDisplay  (p),
      levelReadout  (p)
{
    addAndMakeVisible(saturationKnob);
    addAndMakeVisible(shapeKnob);
    addAndMakeVisible(skipKnob);
    addAndMakeVisible(trimKnob);

    // PKE = "Psycho-Kinetic Energy" detector — Ghostbusters Easter egg.
    // Functionally it's the synth-detection gain: scales the signal that
    // the WaveletSynth's pitch / gate / boost detectors see, without
    // affecting the audio path's output level. Higher values = engine
    // tracks quieter material; doesn't make anything louder.

    // Shape knob OLED: small waveform in the upper portion (sine→square
    // morph), numeric value in the lower portion. The OLED itself is a
    // CIRCLE, so all content stays inside an inscribed-square safe area
    // (~65 % of the OLED diameter) to avoid clipping at the edges.
    shapeKnob.paintOLEDContents = [](juce::Graphics& g,
                                      juce::Rectangle<float> oled,
                                      float v01,
                                      const juce::String& valueText)
    {
        const float diameter = juce::jmin(oled.getWidth(), oled.getHeight());
        const float safeW    = diameter * 0.55f;
        const float cx       = oled.getCentreX();
        const float cy       = oled.getCentreY();

        // Upper portion — waveform centred above the OLED midline.
        {
            const float waveW    = safeW;
            const float waveAmp  = diameter * 0.075f;   // peak Y excursion
            const float waveCY   = cy - diameter * 0.16f;
            const float xL       = cx - waveW * 0.5f;
            const float blend    = juce::jlimit(0.0f, 1.0f, v01);

            constexpr int kSamples = 40;
            juce::Path wave;
            for (int i = 0; i < kSamples; ++i)
            {
                const float t     = (float) i / (float) (kSamples - 1);
                const float phase = t * juce::MathConstants<float>::twoPi;
                const float s     = std::sin(phase);
                const float sq    = (s > 0.0f) ? 1.0f : (s < 0.0f) ? -1.0f : 0.0f;
                const float y     = s * (1.0f - blend) + sq * blend;
                const float px    = xL + t * waveW;
                const float py    = waveCY - y * waveAmp;
                if (i == 0) wave.startNewSubPath(px, py);
                else        wave.lineTo(px, py);
            }
            g.setColour(juce::Colour(0xe6FFFFFF));
            g.strokePath(wave, juce::PathStrokeType(1.0f,
                                                      juce::PathStrokeType::curved,
                                                      juce::PathStrokeType::rounded));
        }

        // Lower portion — formatted value at the default OLED text size
        // for this knob variant (Medium = 12 px). Sized off the diameter
        // so it stays proportional if the knob's size changes.
        {
            const float textPx = diameter * 0.16f;      // ~12 px on a ~75 px OLED
            const auto textRect = juce::Rectangle<float>(
                cx - safeW * 0.5f, cy + diameter * 0.04f,
                safeW,             diameter * 0.32f);
            g.setFont(juce::FontOptions("Courier New", textPx, juce::Font::bold));
            g.setColour(juce::Colour(0xe6FFFFFF));
            g.drawText(valueText, textRect, juce::Justification::centred, false);
        }
    };

    addAndMakeVisible(widthKnob);
    addAndMakeVisible(inGainKnob);
    addAndMakeVisible(outGainKnob);
    addAndMakeVisible(reverbKnob);
    addAndMakeVisible(reverbSourceToggle);

    addAndMakeVisible(inMeter);
    addAndMakeVisible(outMeter);

    addAndMakeVisible(oscilloscope);
    addAndMakeVisible(spectrum);
    addAndMakeVisible(pitchDisplay);
    addAndMakeVisible(levelReadout);
    addAndMakeVisible(samplerStrip);

    addAndMakeVisible(autoGainToggle);
    addAndMakeVisible(binauralToggle);

    {
        static constexpr struct { const char* paramID; const char* label; } miniDefs[] = {
            { "a_synth_duty",            "Push"      },
            { "a_synth_h1",              "H1"        },
            { "a_synth_sub",             "Sub"       },
            { "a_synth_wavelet_length",  "Length"    },
            { "a_synth_gate_threshold",  "Gate"      },
            { "a_synth_min_samples",     "Min"       },
            { "a_synth_max_samples",     "Max"       },
            { "a_tracking_speed",        "Track"     },
            { "a_punch_amount",          "Amount"    },
            { "a_synth_boost_threshold", "Threshold" },
            { "a_synth_boost_amount",    "Boost"     },
            { "a_env_attack_ms",         "Attack"    },
            { "a_env_release_ms",        "Release"   },
            { "a_binaural_width",        "Width"     },
        };
        static_assert(sizeof(miniDefs) / sizeof(miniDefs[0]) == 14, "14 mini knobs expected");

        for (size_t i = 0; i < miniKnobs.size(); ++i)
        {
            miniKnobs[i] = std::make_unique<PhantomMiniKnob>(apvts, miniDefs[i].paramID, miniDefs[i].label);
            addAndMakeVisible(*miniKnobs[i]);
        }
    }

    // ADVANCED_OPEN drives the card from both the top-bar chevron and the
    // eye button; initialise from whatever the host restored.
    advancedExpanded = apvts.getRawParameterValue(ParamID::ADVANCED_OPEN)->load() > 0.5f;
    advancedToggle.setIsOpen(advancedExpanded);
    for (auto& mk : miniKnobs)
        mk->setVisible(advancedExpanded);
    advancedToggle.onToggle = [this](bool open) {
        advancedExpanded = open;
        if (auto* p = apvts.getParameter(ParamID::ADVANCED_OPEN))
            p->setValueNotifyingHost(p->convertTo0to1(open ? 1.0f : 0.0f));
        for (auto& mk : miniKnobs)
            mk->setVisible(advancedExpanded);
        advancedResetBtn.setVisible(advancedExpanded);
        resized();  // recompute visualizer bounds based on new state
        repaint();
    };
    addAndMakeVisible(advancedToggle);

    // Reset pill: first click arms ("SURE?"), second applies; 3 s timeout.
    advancedResetBtn.setColour(juce::TextButton::buttonColourId,   juce::Colours::transparentBlack);
    advancedResetBtn.setColour(juce::TextButton::buttonOnColourId, juce::Colours::transparentBlack);
    advancedResetBtn.setColour(juce::TextButton::textColourOffId,  Theme::textOnLightInactive);
    advancedResetBtn.setColour(juce::TextButton::textColourOnId,   Theme::textOnLightInactive);
    advancedResetBtn.onClick = [this] { handleAdvancedResetClick(); };
    advancedResetBtn.setVisible(advancedExpanded);
    addAndMakeVisible(advancedResetBtn);

    apvts.addParameterListener(ParamID::ADVANCED_OPEN, this);
}

void RightPanel::handleAdvancedResetClick()
{
    if (! resetArmed)
    {
        resetArmed = true;
        advancedResetBtn.setButtonText("SURE?");
        advancedResetBtn.setColour(juce::TextButton::textColourOffId, Theme::clipRed);

        juce::Component::SafePointer<RightPanel> safe(this);
        juce::Timer::callAfterDelay(3000, [safe]
        {
            if (safe != nullptr) safe->disarmAdvancedReset();
        });
        return;
    }

    disarmAdvancedReset();
    resetAdvancedParams();
}

void RightPanel::disarmAdvancedReset()
{
    resetArmed = false;
    advancedResetBtn.setButtonText("RESET");
    advancedResetBtn.setColour(juce::TextButton::textColourOffId, Theme::textOnLightInactive);
}

void RightPanel::resetAdvancedParams()
{
    // Everything the Advanced card exposes (plus the punch enable which the
    // card's Amount knob depends on), reset to the layout defaults for the
    // engine currently shown.
    static constexpr const char* kAdvancedLeaves[] = {
        "synth_duty", "synth_h1", "synth_sub", "synth_wavelet_length",
        "synth_gate_threshold", "synth_min_samples", "synth_max_samples",
        "tracking_speed", "punch_amount", "synth_boost_threshold",
        "synth_boost_amount", "env_attack_ms", "env_release_ms",
        "binaural_width", "punch_enabled"
    };

    for (const auto* leaf : kAdvancedLeaves)
        if (auto* p = apvts.getParameter(activePrefix + leaf))
            p->setValueNotifyingHost(p->getDefaultValue());
}

RightPanel::~RightPanel()
{
    apvts.removeParameterListener(ParamID::ADVANCED_OPEN, this);
}

void RightPanel::parameterChanged(const juce::String& parameterID, float newValue)
{
    if (parameterID != ParamID::ADVANCED_OPEN) return;

    const bool open = newValue > 0.5f;
    if (open == advancedExpanded) return;

    advancedExpanded = open;
    advancedToggle.setIsOpen(open);
    for (auto& mk : miniKnobs)
        mk->setVisible(open);
    advancedResetBtn.setVisible(open);
    resized();
    repaint();
}

void RightPanel::paint(juce::Graphics& g)
{
    // Silver panel surface — replaces the flat panelBg fill.
    Theme::paintSilverPanel(g, getLocalBounds());

    // Sub-section inset cards with title-notch at top center.
    // Notch widths sized to fully encompass each title with breathing room.
    if (! harmonicCardBounds.isEmpty())
        Theme::paintInsetCardWithNotch(g, harmonicCardBounds, 14.0f, 180.0f, 16.0f);
    if (! stereoCardBounds.isEmpty())
        Theme::paintInsetCardWithNotch(g, stereoCardBounds, 14.0f, 130.0f, 16.0f);
    if (! levelsCardBounds.isEmpty())
        Theme::paintInsetCardWithNotch(g, levelsCardBounds, 14.0f, 130.0f, 16.0f);
    if (! advancedCardBounds.isEmpty())
        Theme::paintInsetCardWithNotch(g, advancedCardBounds, 14.0f, 130.0f, 16.0f);

    // Section titles — centered IN the flat-bottomed notch.
    drawSectionHeader(g, juce::Rectangle<int>(harmonicCardBounds.getX(), harmonicCardBounds.getY() + 1, harmonicCardBounds.getWidth(), 14), "Harmonic Engine");
    drawSectionHeader(g, juce::Rectangle<int>(stereoCardBounds.getX(),   stereoCardBounds.getY()   + 1, stereoCardBounds.getWidth(),   14), "Stereo");
    drawSectionHeader(g, juce::Rectangle<int>(levelsCardBounds.getX(),   levelsCardBounds.getY()   + 1, levelsCardBounds.getWidth(),   14), "Levels");
    drawSectionHeader(g, juce::Rectangle<int>(advancedCardBounds.getX(), advancedCardBounds.getY() + 1, advancedCardBounds.getWidth(), 14), "Advanced");

    // Meter column labels — small etched "IN" / "OUT" under each meter.
    if (! inMeter.getBounds().isEmpty() && ! outMeter.getBounds().isEmpty())
    {
        const auto labelFont = juce::Font(juce::FontOptions("Space Grotesk", 8.0f, juce::Font::bold))
                                   .withExtraKerningFactor(0.25f);

        const auto inLabelBounds  = juce::Rectangle<int>(
            inMeter.getX() - 2, inMeter.getBottom() + 1,
            inMeter.getWidth() + 4, 9);
        const auto outLabelBounds = juce::Rectangle<int>(
            outMeter.getX() - 2, outMeter.getBottom() + 1,
            outMeter.getWidth() + 4, 9);

        Theme::drawEtchedText(g, "IN",  inLabelBounds.toFloat().toNearestInt(),
                               juce::Justification::centred,
                               labelFont, Theme::textOnLightLabel);
        Theme::drawEtchedText(g, "OUT", outLabelBounds.toFloat().toNearestInt(),
                               juce::Justification::centred,
                               labelFont, Theme::textOnLightLabel);
    }
}

void RightPanel::resized()
{
    auto area = getLocalBounds();

    // Knob component natural size (body 88 + shadow padding 24*2 = 136).
    constexpr int kMedium = 136;

    // Top row Y: pushed down so the knob's 32-px shadow halo isn't clipped
    // by the panel's top edge.
    constexpr int knobRowTop    = 36;
    constexpr int knobRowHeight = kMedium;
    constexpr int sectionGap    = 8;    // gap between HE/Stereo and Stereo/Levels (was 16)
    constexpr int cardPadY      = 4;
    const int cardTop = knobRowTop - 24;   // card top above the header label
    const int cardHeight = knobRowHeight + 24 + cardPadY * 2;

    // ── Layout strategy ────────────────────────────────────────────────
    // Stereo is centred horizontally with the panel (so it aligns with
    // the Advanced card's centre). HE and Levels become symmetric
    // mirror partners with equal widths and equal 16 px gaps to Stereo.
    constexpr int kAdvancedSidePad = 8;   // Advanced card sits at x=8 .. getWidth()-8
    const int panelCentre   = getWidth() / 2;
    const int stereoCardW   = kMedium + 8;             // 1 medium + 4 pad each side
    const int stereoCardX   = panelCentre - stereoCardW / 2;
    const int stereoCardRight = stereoCardX + stereoCardW;

    const int harmonicCardX     = kAdvancedSidePad;
    const int harmonicCardRight = stereoCardX - sectionGap;
    const int harmonicCardW     = harmonicCardRight - harmonicCardX;

    const int levelsCardX     = stereoCardRight + sectionGap;
    const int levelsCardRight = getWidth() - kAdvancedSidePad;
    const int levelsCardW     = levelsCardRight - levelsCardX;

    // Bumped 30 → 35 when Reverb joined the Levels row. With 4 knobs centred
    // in the card, an extra 5 px per join is what keeps the In/Out shadow
    // halos from spilling past the card edges. Knob bodies (Small = 42 px)
    // still don't overlap — only their 24 px shadow halos do, which is the
    // intended visual.
    constexpr int kMedSmallOverlap = 35;
    constexpr int kSmallSide       = 90;
    constexpr int kKnobShadowPad   = 24;

    // --- Harmonic Engine: 3 medium knobs, fit into harmonicCardW ──────
    // Adaptive overlap so 3 mediums fit the card's content area exactly.
    // contentW = harmonicCardW - 8 (4 px pad each side).
    // contentW = kMedium + 2 * (kMedium - heOverlap)
    // => heOverlap = (3 * kMedium - contentW) / 2
    {
        const int contentW = harmonicCardW - 8;
        const int heOverlap = juce::jmax(24, (3 * kMedium - contentW) / 2);
        int hx = harmonicCardX + 4;
        saturationKnob.setBounds(hx, knobRowTop, kMedium, kMedium);
        hx += kMedium - heOverlap;
        shapeKnob     .setBounds(hx, knobRowTop, kMedium, kMedium);
        hx += kMedium - heOverlap;
        skipKnob      .setBounds(hx, knobRowTop, kMedium, kMedium);
    }
    harmonicCardBounds = juce::Rectangle<int>(harmonicCardX, cardTop,
                                              harmonicCardW, cardHeight);

    // --- Stereo: 1 medium knob centred in the card ────────────────────
    widthKnob.setBounds(stereoCardX + 4, knobRowTop, kMedium, kMedium);
    stereoCardBounds = juce::Rectangle<int>(stereoCardX, cardTop,
                                             stereoCardW, cardHeight);

    // --- Levels: In + Trim + Reverb + Out, content centred in the card ─
    // Meters tuck inside the In/Out shadow halos so the section can remain
    // narrow without losing visible body sizes. Reverb is the global
    // single-knob send (post-engine parallel mix), wedged between Trim and
    // Out so the WebView and native layouts roughly match. Small body so
    // we don't overflow the card; meters auto-clamp to the card edges.
    const int levelsContentW = kMedium                                  // In
                              + (kSmallSide - kMedSmallOverlap)         // Trim
                              + (kSmallSide - kMedSmallOverlap)         // Reverb
                              + (kMedium    - kMedSmallOverlap);        // Out
    const int inGainX = levelsCardX + (levelsCardW - levelsContentW) / 2;
    inGainKnob.setBounds(inGainX, knobRowTop, kMedium, kMedium);

    const int trimX = inGainX + kMedium - kMedSmallOverlap;
    const int smallY = knobRowTop + (kMedium - kSmallSide) / 2 + 1;
    trimKnob.setBounds(trimX, smallY, kSmallSide, kSmallSide);

    const int reverbX = trimX + kSmallSide - kMedSmallOverlap;
    reverbKnob.setBounds(reverbX, smallY, kSmallSide, kSmallSide);

    const int outGainX = reverbX + kSmallSide - kMedSmallOverlap;
    outGainKnob.setBounds(outGainX, knobRowTop, kMedium, kMedium);

    // Reverb-source toggle — small etched word centred under the Reverb
    // knob, in the empty space below the small-knob row inside the
    // Levels card. ~50 x 14 px to match the Auto-gain toggle's feel.
    constexpr int kReverbToggleW = 50;
    constexpr int kReverbToggleH = 14;
    const int reverbToggleX = reverbX + (kSmallSide - kReverbToggleW) / 2;
    const int reverbToggleY = smallY + kSmallSide + 2;
    reverbSourceToggle.setBounds(reverbToggleX, reverbToggleY,
                                  kReverbToggleW, kReverbToggleH);

    levelsCardBounds = juce::Rectangle<int>(levelsCardX, cardTop,
                                             levelsCardW, cardHeight);

    // Reserve area below the top knob row for advanced + visualizers.
    area.removeFromTop(knobRowTop + knobRowHeight + cardPadY);

    // --- Advanced section: eye toggle ABOVE the mini knob row ---
    // Vertical gap to the top row above matches the 8 px horizontal
    // sectionGap between HE/Stereo/Levels cards, so the inter-card
    // breathing room is visually consistent in both axes. The previous
    // 36 px gap left an awkward dead zone above Advanced.
    constexpr int advancedToggleY = 192;
    constexpr int advancedToggleH = 20;
    constexpr int advancedToggleW = 26;     // square-ish eye icon
    advancedToggle.setBounds(12, advancedToggleY, advancedToggleW, advancedToggleH);

    // Reset pill sits at the far right of the same header row, out of the way
    // of the eye and the knobs.
    advancedResetBtn.setBounds(getWidth() - 12 - 54, advancedToggleY, 54, advancedToggleH);

    const int advancedCardTop = advancedToggleY - 4;
    int advancedCardBottom    = 0;

    if (advancedExpanded)
    {
        // Mini knob row spans the FULL panel width (toggle is above it now).
        // Component natural size: 48 body + 17 shadow pad × 2 + 11 label
        //   = 82 wide × 93 tall.
        // 8-px gap below toggle (tightened from 14 to claw back vertical
        // space for the sampler strip — the mini knob's top shadow halo
        // is 17 px so it still clears the 16-px-deep title-notch dip).
        constexpr int miniRowY = advancedToggleY + advancedToggleH + 8;
        constexpr int miniW    = 82;
        constexpr int miniH    = 93;
        const int rowLeft  = 12;
        const int rowRight = getWidth() - 12;
        const int rowAvail = rowRight - rowLeft;
        const int n = (int) miniKnobs.size();

        // Evenly distribute knobs across the available width. Allow modest
        // shadow overlap (slotW < miniW is fine — bodies stay separate).
        const int slotW = (n > 0) ? (rowAvail - miniW) / juce::jmax(1, n - 1) : 0;
        int mx = rowLeft;
        int widthKnobX = rowLeft;   // captured for the binaural toggle below
        for (size_t i = 0; i < miniKnobs.size(); ++i)
        {
            miniKnobs[i]->setBounds(mx, miniRowY, miniW, miniH);
            // Width is the last mini-knob (index 13 — "binaural_width").
            if (i == miniKnobs.size() - 1)
                widthKnobX = mx;
            mx += slotW;
        }

        // Binaural quick toggle — sits in the 14 px gap directly above the
        // Width mini-knob. ~40 x 12, centred on the knob body (knob body is
        // 48 px wide inside the 82-px component bounds, so the body centre
        // is at widthKnobX + (miniW / 2)).
        constexpr int kBinW = 40;
        constexpr int kBinH = 12;
        const int binX = widthKnobX + (miniW - kBinW) / 2;
        const int binY = advancedToggleY + advancedToggleH + 2;
        binauralToggle.setBounds(binX, binY, kBinW, kBinH);

        advancedCardBottom = miniRowY + miniH + 6;
    }
    else
    {
        binauralToggle.setBounds(0, 0, 0, 0);  // hide while Advanced is collapsed
        advancedCardBottom = advancedToggleY + advancedToggleH + 8;
    }
    area.removeFromTop(advancedCardBottom - knobRowTop - knobRowHeight - cardPadY);

    advancedCardBounds = juce::Rectangle<int>(8, advancedCardTop,
                                               getWidth() - 16,
                                               advancedCardBottom - advancedCardTop);

    // Visualizers — bottom-anchored layout. Whole bottom row (oscilloscope
    // + meter column) is fixed in size and position; spectrum fills the
    // variable height between the Advanced row's bottom and the bottom
    // row's top. Collapsing Advanced only expands the spectrum upward.
    constexpr int kOscRowHeight     = 100;   // oscilloscope + meter column height
    constexpr int kVizSidePad       = 12;
    constexpr int kVizBottomPad     = 8;
    constexpr int kOscToSpecGap     = 6;
    constexpr int kMeterColWidth    = 56;
    constexpr int kMeterColPad      = 4;
    constexpr int kIndividualMeterW = 24;
    constexpr int kMeterHeight      = 88;     // fits within kOscRowHeight with 6 px margin
    constexpr int kSpectrumMinH     = 60;

    const int vizLeft   = kVizSidePad;
    const int vizRight  = getWidth() - kVizSidePad;
    const int vizBottom = getHeight() - kVizBottomPad;

    // Bottom row: oscilloscope on the left, meter column on the right.
    const int bottomRowTop = vizBottom - kOscRowHeight;
    const int meterColX    = vizRight - kMeterColWidth;
    const int oscRight     = meterColX - kMeterColPad;
    oscilloscope.setBounds(vizLeft, bottomRowTop,
                           oscRight - vizLeft, kOscRowHeight);

    // Meter column — two vertical IOMeters side-by-side, anchored bottom-right.
    constexpr int kMeterColGap = (kMeterColWidth - 2 * kIndividualMeterW) / 3;
    const int meterY      = bottomRowTop + (kOscRowHeight - kMeterHeight) / 2;
    const int inMeterXNew = meterColX + kMeterColGap;
    const int outMeterXNew = inMeterXNew + kIndividualMeterW + kMeterColGap;
    inMeter .setBounds(inMeterXNew,  meterY, kIndividualMeterW, kMeterHeight);
    outMeter.setBounds(outMeterXNew, meterY, kIndividualMeterW, kMeterHeight);

    // PitchDisplay + LevelReadout slot — sits between spectrum and the
    // bottom row. PitchDisplay is constrained to the oscilloscope's width
    // (left side); LevelReadout fills the meter-column width on the right.
    // Each is its own OLED card so digit-count changes inside one don't
    // shift the other.
    constexpr int kPitchSlotH        = 40;
    constexpr int kPitchSlotGapBelow = 6;

    const int pitchSlotBottom = bottomRowTop - kPitchSlotGapBelow;
    const int pitchSlotTop    = pitchSlotBottom - kPitchSlotH;
    pitchDisplay.setBounds(vizLeft, pitchSlotTop,
                            oscRight - vizLeft, kPitchSlotH);
    levelReadout.setBounds(meterColX, pitchSlotTop,
                            kMeterColWidth, kPitchSlotH);

    // Sampler strip — sits between the spectrum (above) and the pitch
    // slot (below). Fixed height + small gaps either side; the spectrum
    // gives up the equivalent vertical space from its bottom-anchored area.
    constexpr int kSamplerStripH   = 190;   // header 24 + marker strip 16 + waveform 60 + controls 90
    constexpr int kSamplerGapAbove = 8;
    constexpr int kSamplerGapBelow = 8;

    const int samplerTop = pitchSlotTop - kSamplerStripH - kSamplerGapBelow;
    samplerStrip.setBounds(vizLeft, samplerTop, vizRight - vizLeft, kSamplerStripH);

    // Spectrum — variable height. Bottom is fixed (just above the sampler
    // strip); top moves up or down based on advancedCardBottom.
    const int spectrumBottom = samplerTop - kSamplerGapAbove;
    const int spectrumTop    = advancedCardBottom + kOscToSpecGap;
    const int spectrumHeight = juce::jmax(kSpectrumMinH, spectrumBottom - spectrumTop);
    spectrum.setBounds(vizLeft, spectrumBottom - spectrumHeight,
                       vizRight - vizLeft, spectrumHeight);

    // Auto toggle — single etched word, centred on the PKE (In) knob's
    // body and tucked just below the Levels card so it sits in the empty
    // strip between the section card and the Advanced row.
    {
        const int  inBodyCx = inGainKnob.getX() + kMedium / 2;
        constexpr int kAutoW = 60;
        constexpr int kAutoH = 14;
        const int autoY = inGainKnob.getY() + kMedium - 18;
        autoGainToggle.setBounds(inBodyCx - kAutoW / 2, autoY, kAutoW, kAutoH);
    }
}

} // namespace kaigen::phantom
