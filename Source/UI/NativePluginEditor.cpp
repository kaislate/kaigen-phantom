// Source/UI/NativePluginEditor.cpp
#include "NativePluginEditor.h"
#include "../PluginProcessor.h"
#include "Theme.h"

namespace kaigen::phantom
{

namespace
{
    // Wireframe panel positions. Phase 1+ replaces these with real child Components.
    constexpr int editorWidth         = 1300;
    constexpr int editorHeight        = 1050;  // 50 topbar + 48 modPanel + ~942 LeftPanel filter-bottom + margin
    constexpr int topBarHeight        = 50;
    constexpr int modPanelHeight      = 150;
    constexpr int leftPanelWidth      = 420;

}

NativePluginEditor::NativePluginEditor(PhantomProcessor& p,
                                       juce::AudioProcessorValueTreeState& a)
    : juce::AudioProcessorEditor(&p), processor(p), apvts(a),
      rightPanel(a, p), leftPanel(a, p), topBar(p, a), presetBrowser(p, a),
      settingsOverlay(a),
      presetDropdown(p, a), modulationPanel(p, a), matrixView(p, a)
{
    setLookAndFeel(&lookAndFeel);
    setSize(editorWidth, editorHeight);

    addAndMakeVisible(rightPanel);
    addAndMakeVisible(leftPanel);
    addAndMakeVisible(topBar);

    addAndMakeVisible(modulationPanel);

    addAndMakeVisible(matrixView);
    matrixView.setVisible(false);
    matrixView.toFront(false);

    // Single source of truth for persisting matrix mode + re-laying out.
    auto persistMatrixMode = [this](bool active) {
        auto state = processor.getMatrixView();
        state.mode = active ? kaigen::phantom::MatrixMode::Matrix
                            : kaigen::phantom::MatrixMode::Slots;
        processor.setMatrixView(state);
        processor.updateHostDisplay();
    };

    // Wire ModulationPanel's MATRIX toggle to show/hide matrixView.
    // Mutual exclusion: opening matrix dismisses the preset browser if open.
    modulationPanel.onMatrixToggle = [this, persistMatrixMode](bool active) {
        if (active && presetBrowser.isVisible())
            presetBrowser.setVisible(false);
        matrixView.setVisible(active);
        if (active) matrixView.toFront(false);
        resized();  // Slot row collapses → bottom panel shrinks → re-layout left/right panels.
        persistMatrixMode(active);
    };

    // Click-outside-the-card dismiss → persist Slots mode.
    matrixView.onDismissed = [this, persistMatrixMode] {
        resized();
        persistMatrixMode(false);
    };

    // Modulations toggle → relayout (panel grows/shrinks for the slot row).
    modulationPanel.onSlotsExpandedChanged = [this](bool) { resized(); };

    // Browser is added but starts hidden; clicked-to-show by Browse button.
    addAndMakeVisible(presetBrowser);
    presetBrowser.setVisible(false);
    presetBrowser.toFront(false);  // ensure it's painted on top of other panels

    addAndMakeVisible(settingsOverlay);
    settingsOverlay.setVisible(false);
    settingsOverlay.toFront(false);

#if DEVELOPER_MODE
    addAndMakeVisible(coverEditor);
    coverEditor.setVisible(false);
    coverEditor.toFront(false);
    coverEditor.onDismiss = [this] { coverEditor.setVisible(false); };
    coverEditor.onSave = [this](juce::String packName, juce::File source,
                                  bool isGif, float scale, float ox, float oy)
    {
        juce::ignoreUnused(isGif);   // setPackCoverWithCrop branches on ext
        processor.getPresetManager().setPackCoverWithCrop(
            packName, source, scale, ox, oy);
    };
    presetBrowser.onSetCoverRequested = [this](juce::String packName)
    {
        const auto existing = processor.getPresetManager().getPackCoverFile(packName);
        coverEditor.setBounds(getLocalBounds());
        coverEditor.openForPack(packName, existing);
    };
#endif

    settingsOverlay.onDismiss = [this] {
        settingsOverlay.setVisible(false);
    };

    // Tutorial overlay — full-editor guided tour, hidden by default.
    // Shown on demand from the top-bar ? button, and once on first run
    // (tutorialCompleted lives in EditorViewState).
    addAndMakeVisible(tutorialOverlay);
    tutorialOverlay.setVisible(false);
    tutorialOverlay.onFinished = [this] {
        tutorialOverlay.setVisible(false);
        markTutorialCompleted();
    };
    topBar.onHelpRequested = [this] { showTutorial(); };

    // Pack-animations preference lives in EditorViewState (not APVTS).
    // Sync the toggle on construction and persist user changes back to
    // the processor; broadcasting causes PresetBrowser to update its
    // GIF cache.
    settingsOverlay.setPackAnimationsEnabled(processor.getEditorView().packAnimationsEnabled);
    settingsOverlay.onPackAnimationsToggled = [this](bool enabled) {
        auto s = processor.getEditorView();
        s.packAnimationsEnabled = enabled;
        processor.setEditorView(s);
    };

    // TopBar's gear button → open the overlay with mutual exclusion against
    // the preset browser, dropdown, and matrix overlay.
    topBar.onSettingsRequested = [this, persistMatrixMode] {
        // Settings overlays on top of whatever's already shown — we
        // don't hide the preset browser so the user lands back in their
        // browse context after dismissing settings. Matrix is mutually
        // exclusive because both fill the whole editor area; the
        // dropdown's pill anchor would look orphaned behind settings.
        if (matrixView.isVisible())
        {
            matrixView.setVisible(false);
            resized();
            persistMatrixMode(false);
        }
        presetDropdown.setVisible(false);
        settingsOverlay.setBounds(getLocalBounds());
        settingsOverlay.setVisible(true);
        settingsOverlay.toFront(false);
    };

    // Quick-pick dropdown: visible-on-demand, full-editor overlay, only the
    // card sub-rect actually paints. Hidden by default.
    addAndMakeVisible(presetDropdown);
    presetDropdown.setVisible(false);
    presetDropdown.toFront(false);

    // Wire PresetSelector callbacks via TopBar.
    topBar.getPresetSelector().onBrowseRequested = [this, persistMatrixMode]
    {
        // Click-to-toggle: if the browser is already open, close it.
        if (presetBrowser.isVisible())
        {
            presetBrowser.setVisible(false);
            return;
        }
        // Mutual exclusion: opening the browser dismisses matrix + dropdown.
        if (matrixView.isVisible())
        {
            matrixView.setVisible(false);
            resized();
            persistMatrixMode(false);
        }
        presetDropdown.setVisible(false);
        presetBrowser.setVisible(true);
        presetBrowser.toFront(false);
    };
    topBar.getPresetSelector().onQuickPickRequested = [this](juce::Rectangle<int> pillLocal)
    {
        // Translate pill bounds from PresetSelector → editor coordinates so
        // the dropdown's anchor lines up with the actual pill on screen.
        const auto anchor = getLocalArea(&topBar.getPresetSelector(), pillLocal);
        presetBrowser.setVisible(false);     // mutual exclusion
        presetDropdown.setBounds(getLocalBounds());
        presetDropdown.anchorBelow(anchor);
        presetDropdown.setVisible(true);
        presetDropdown.toFront(false);
    };
    presetBrowser.onPresetSelected = [this](juce::String name, juce::String pack)
    {
        topBar.getPresetSelector().setCurrentPreset(name, pack);
    };
    presetDropdown.onPresetSelected = [this](juce::String name, juce::String pack)
    {
        topBar.getPresetSelector().setCurrentPreset(name, pack);
    };

    // (Slot-click → matrix handoff removed — macros are always visible in
    // the footer now, so a click should drag the value, not open matrix.
    // Use the MATRIX button to toggle the overlay.)

    // Restore persisted matrix mode.
    const auto persisted = processor.getMatrixView();
    if (persisted.mode == kaigen::phantom::MatrixMode::Matrix)
    {
        matrixView.setVisible(true);
        matrixView.toFront(false);
        resized();
    }

    // Engine focus — apply persisted state on open + subscribe for future
    // changes from the EngineTabsWidget / WebView bindings.
    processor.getEngineFocusBroadcaster().addChangeListener(this);
    applyEngineFocus();

    // DSP status tag — small green badge in the top-right corner. Matches
    // the webview's position:fixed top:2 right:2 #0a0 marker. Overlays
    // everything so it stays visible whatever else is on screen.
    dspStatusTag = std::make_unique<BuildTagPill>("RC1",
                                                    juce::Colour(0xff00aa00));
    addAndMakeVisible(*dspStatusTag);
    dspStatusTag->toFront(false);

    // First-run tour. Deferred one message loop so the editor has real bounds
    // when the overlay computes its spotlight rectangles.
    if (! processor.getEditorView().tutorialCompleted)
        juce::MessageManager::callAsync(
            [safe = juce::Component::SafePointer<NativePluginEditor>(this)]
            {
                if (safe != nullptr) safe->showTutorial();
            });
}

void NativePluginEditor::showTutorial()
{
    // Spotlight the live layout region each card talks about. Steps that
    // have no single region (welcome / finish) stay centred.
    auto stepFor = [](juce::Component& target,
                      juce::String title, juce::String body)
    {
        TutorialOverlay::Step s;
        s.target = &target;
        s.title  = std::move (title);
        s.body   = std::move (body);
        return s;
    };

    auto stepAt = [this](juce::Component& parent, juce::Rectangle<int> localBounds,
                         juce::String title, juce::String body)
    {
        TutorialOverlay::Step s;
        s.targetBounds = getLocalArea (&parent, localBounds);
        s.title = std::move (title);
        s.body  = std::move (body);
        return s;
    };

    auto message = [](juce::String title, juce::String body)
    {
        TutorialOverlay::Step s;
        s.title = std::move (title);
        s.body  = std::move (body);
        return s;
    };

    const auto modButtons = modulationPanel.getSlotsButtonBounds()
                                .getUnion (modulationPanel.getMatrixButtonBounds());
    const auto macroMorph = modulationPanel.getMacroSlotBounds(0)
                                .getUnion (modulationPanel.getMorphSlotBounds());

    std::vector<TutorialOverlay::Step> steps = {
        message ("Welcome to Kaigen Phantom",
            "Phantom is a wavelet resynthesis effect: it listens to the low band below the Crossover, detects its pitch, and rebuilds that band out of harmonics you shape. Everything above the crossover passes through untouched. This tour walks the main sections in 14 cards - skip anytime and reopen it with the ? button."),

        stepFor (topBar.getPresetSelector(), "Preset library",
            "The glass pill opens the quick picker; the ||| glyph opens the full browser with search, packs, favorites and cover art. It changes the whole plugin state at once (both engines, morph, reverb). Use it as a starting point instead of dialing from scratch. Example: load Factory > Bass > Sub Foundation, then press the down arrow to audition Finger Round against it."),

        stepFor (topBar.getEngineTabs(), "Engine tabs",
            "A and B are two complete engines with their own parameters; the tab chooses which one the editor shows, and LINK mirrors every edit to both. Example: keep A clean, switch to B and build an aggressive version, then blend the two with Morph (near the end of this tour)."),

        stepFor (topBar.getModeToggle(), "EFFECT / RESYN",
            "EFFECT is a continuous harmonic shaper that adds H2-H8 on top of the detected pitch. RESYN rebuilds each detected waveset from scratch and unlocks H1, Sub, Gate and Wavelet Length. Example: use EFFECT for a tight octave-style bass, RESYN for gated, glitchy or pad-like textures."),

        stepAt (leftPanel, leftPanel.getRecipeCardBounds(), "The recipe wheel",
            "Each spoke sets the level of one harmonic (H2-H8) in the rebuilt band. Low harmonics are warm and round; high ones add edge and grit. Example: drag H2 down and H3 up for a hollow, woody bass, then save it to a Custom slot with the pill under the wheel."),

        stepAt (leftPanel, leftPanel.getGhostCardBounds(), "Ghost, Crossover, Strength",
            "Ghost blends the rebuilt band against the dry one: Replace swaps it, Combine adds it, Phantom Only mutes the dry band. Crossover decides which frequencies get rebuilt; Strength scales the harmonics. Example: on a 40 Hz bass, 100% Replace is fully synthetic while 40% Combine keeps finger noise and pick attack."),

        stepAt (leftPanel, leftPanel.getFilterCardBounds(), "Filters",
            "LPF and HPF band-limit only the synthesized harmonics, never your dry signal, and the chain button moves both together. Example: LPF around 900 Hz with the 24 dB slope gives an acid-style squelch; 12 dB at 4 kHz just tucks in the fizz."),

        stepAt (rightPanel, rightPanel.getHarmonicCardBounds(), "Harmonic engine",
            "Saturation adds post-synthesis drive, Shape pushes the waveform from sine toward square, and Skip uses every Nth waveset for a pulsed, grittier tone. These change the shape of the harmonics rather than which ones are present. Example: Shape 30% + Skip 1 turns a round sub into a pulsing synth bass."),

        stepAt (rightPanel, rightPanel.getLevelsCardBounds(), "Levels & reverb",
            "In/Out trim the signal, Auto rides input gain for the pitch detector (targeting -12 dBFS, never making anything louder), and Reverb is a single-knob send whose PHNTM source hears only the synth. Use Auto when quiet notes stop tracking. Example: Reverb 20% with PHNTM on gives a tail without washing out the dry bass."),

        stepAt (rightPanel, rightPanel.getVisualizerBounds(), "Visualizers & sampler",
            "The spectrum shows input, output and the synth-only contribution; the oscilloscope shows the live waveform; the sampler strip turns Phantom into a MIDI instrument. These are feedback while you tweak. Example: load a one-shot in the sampler, set Input Source to Sampler, and play slices from a MIDI clip."),

        stepAt (rightPanel, rightPanel.getAdvancedCardBounds(), "Advanced controls",
            "Wavelet Length, Gate, H1, Sub, Min/Max waveset, Tracking, Punch, Boost, envelope times and binaural all live in this card. They decide how cleanly the engine tracks and how much character it adds. Example: if soft notes stutter, lower Gate; if attacks sound gritty, lower Tracking Speed. RESET restores this engine's defaults."),

        stepAt (modulationPanel, modButtons, "Modulation",
            "MODULATIONS expands the slot row; MATRIX opens a routing grid where any macro drives any parameter with a depth. It changes parameters over time instead of leaving them fixed. Example: route Macro 1 to the Crossover and sweep it while playing to hear the processed band move."),

        stepAt (modulationPanel, macroMorph, "Macros & Morph",
            "Macros (the small rings either side of Morph) are drag-to-set sources for the matrix; Morph crossfades engine A into B. Use them for performance control rather than a static sound. Example: bind Macro 2 to Reverb, set Morph to 0.3 for a blended A/B tone, then automate Morph in your DAW."),

        message ("You're set",
            "Start from a Factory preset and change one thing at a time. The ? button reopens this tour, the gear opens settings (binaural, MIDI trigger, advanced-card default), and docs/TUTORIAL.md plus docs/sound-design-guide.md cover the rest. Have fun!"),
    };

    tutorialOverlay.setSteps (std::move (steps));
    tutorialOverlay.setBounds (getLocalBounds());
    tutorialOverlay.toFront (false);
    tutorialOverlay.start (0);
}

void NativePluginEditor::markTutorialCompleted()
{
    auto state = processor.getEditorView();
    if (state.tutorialCompleted) return;
    state.tutorialCompleted = true;
    processor.setEditorView (state);
    processor.updateHostDisplay();
}

void NativePluginEditor::changeListenerCallback(juce::ChangeBroadcaster* source)
{
    if (source == &processor.getEngineFocusBroadcaster())
        applyEngineFocus();
}

void NativePluginEditor::applyEngineFocus()
{
    const auto focus = processor.getEngineFocus();
    const auto activePrefix = (focus.activeTab == kaigen::phantom::ActiveTab::B) ? "b_" : "a_";
    const auto mirrorPrefix = focus.linkOn
        ? juce::String((focus.activeTab == kaigen::phantom::ActiveTab::B) ? "a_" : "b_")
        : juce::String{};

    leftPanel .setEnginePrefix(activePrefix, mirrorPrefix);
    rightPanel.setEnginePrefix(activePrefix, mirrorPrefix);
    topBar.getModeToggle().setEnginePrefix(activePrefix, mirrorPrefix);
    settingsOverlay.setEnginePrefix(activePrefix, mirrorPrefix);
}

NativePluginEditor::~NativePluginEditor()
{
    processor.getEngineFocusBroadcaster().removeChangeListener(this);
    setLookAndFeel(nullptr);
}

void NativePluginEditor::paint(juce::Graphics& g)
{
    // Outer body — dark behind the modulation panel and behind any overlay edges.
    // TopBar, LeftPanel, RightPanel, and ModulationPanel all paint their own surfaces.
    g.fillAll(Theme::editorBg);
}

void NativePluginEditor::resized()
{
    auto area = getLocalBounds();

    auto topBarArea = area.removeFromTop(topBarHeight);
    topBar.setBounds(topBarArea);

    // Mod panel is its collapsed mode-bar-only height unless the user has
    // explicitly expanded the slot row via the MODULATIONS button.
    const bool modExpanded = modulationPanel.isSlotsExpanded() && ! modulationPanel.isMatrixActive();
    const int currentModPanelHeight = modExpanded
        ? modPanelHeight
        : ModulationPanel::kCollapsedHeight;
    auto modPanelArea = area.removeFromBottom(currentModPanelHeight);
    modulationPanel.setBounds(modPanelArea);

    auto leftBounds = area.removeFromLeft(leftPanelWidth);
    leftPanel.setBounds(leftBounds);
    rightPanel.setBounds(area);

    // Preset browser sits BELOW the top bar so the user can still see the
    // preset name pill, engine tabs, and gear / advanced buttons while
    // browsing. The other overlays (dropdown, matrix, settings) still
    // cover everything — they're shorter / centred cards that benefit
    // from the dimmed-everywhere backdrop.
    presetBrowser  .setBounds(getLocalBounds().withTrimmedTop(topBarHeight));
    presetDropdown .setBounds(getLocalBounds());
    matrixView     .setBounds(getLocalBounds());
    settingsOverlay.setBounds(getLocalBounds());
    tutorialOverlay.setBounds(getLocalBounds());

    // DSP status tag overlay at top-right corner — 2 px from the edges.
    if (dspStatusTag)
    {
        const auto natural = dspStatusTag->getNaturalBounds();
        dspStatusTag->setBounds(getWidth()  - natural.getWidth()  - 2, 2,
                                 natural.getWidth(), natural.getHeight());
        dspStatusTag->toFront(false);
    }
}

} // namespace kaigen::phantom
