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
    dspStatusTag = std::make_unique<BuildTagPill>("DSP-11",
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
    // Targets are the live layout regions, so the spotlight follows the
    // actual component bounds rather than hard-coded rectangles.
    std::vector<TutorialOverlay::Step> steps = {
        { nullptr,
          "Welcome to Kaigen Phantom",
          "Kaigen Phantom is a wavelet resynthesis effect for bass and low-end material. It detects the pitch of everything below the Crossover, then rebuilds that band from the harmonics you shape on the recipe wheel. The high band passes through untouched. This tour takes about a minute; skip it and reopen it anytime with the ? button." },
        { &topBar.getPresetSelector(),
          "Preset library",
          "The glass pill is your preset library: click it for the quick picker, or the ||| glyph for the full browser with search, favorites and pack covers. The up/down arrows step through presets, the heart favorites the current one, and the save glyph stores your sound in the User pack." },
        { &topBar.getEngineTabs(),
          "Two engines, one editor",
          "Phantom runs two complete engines, A and B. A/B chooses which one the editor shows; LINK mirrors every edit to both. Use EFFECT for harmonic shaping of the low band, and RESYN to rebuild it from detected pitch - that is where the wheel, gate and wavelet controls come alive." },
        { &leftPanel,
          "The recipe wheel",
          "Each spoke is a harmonic H2-H8 of the detected fundamental. Drag spokes to taste, or jump to Warm / Aggr / Hollow / Dense / Stable / Weird. The pills under the wheel store your own recipes in three Custom slots." },
        { &leftPanel,
          "Ghost, crossover & strength",
          "Ghost decides how the processed band is mixed back: Replace (100% wet), Combine (dry + phantom) or Phantom Only. Crossover sets where processing starts - raise it to leave more of the original low end alone. Strength scales the synthesised harmonics." },
        { &leftPanel,
          "Filters",
          "LPF and HPF shape the synth output only, never your dry signal. The chain button moves both filters together. Start with the 12 dB slope; 24 dB is for carving out a narrow band." },
        { &rightPanel,
          "Harmonics & levels",
          "Saturation adds even-harmonic drive, Shape drives the waveform from sine toward square, and Skip thins out wavesets for a grittier pulse. The Levels card handles input/output gain, auto-gain, the reverb send (and whether reverb hears only the phantom signal) plus meters." },
        { &rightPanel,
          "Visualizers & sampler",
          "The spectrum shows input, output and the synth-only contribution; the oscilloscope shows the live waveform. The sampler strip turns Phantom into a MIDI-playable instrument - load a sample there and set the input source to Sampler." },
        { &rightPanel,
          "Advanced controls",
          "The chevron in the top bar opens the advanced card: wavelet length, gate, pitch-tracking speed, punch/envelope and binaural width. These decide how cleanly the engine tracks and how much character it adds. docs/sound-design-guide.md has safe starting values." },
        { &modulationPanel,
          "Modulation",
          "Macros 1-4 are drag-to-set modulation sources. Expand MODULATIONS for the full slot row, or MATRIX to route a macro to any parameter with a depth. The LFO and Random slots are placeholders for a later update." },
        { &modulationPanel,
          "Morph",
          "The Morph slot crossfades engine A into engine B - build two very different engines and blend them. A classic move: keep A clean and push B aggressive, then ride Morph." },
        { &topBar,
          "You're set",
          "That is the tour. Start from a factory preset and change one thing at a time. The ? button reopens this tour, and the sound-design guide under docs/ covers clean-sound troubleshooting in depth. Have fun!" },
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
