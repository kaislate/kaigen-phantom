// Source/UI/panels/ModulationPanel.h
#pragma once
#include <functional>
#include <juce_audio_processors/juce_audio_processors.h>
#include <juce_gui_basics/juce_gui_basics.h>
#include "../widgets/ModSlot.h"

class PhantomProcessor;

namespace kaigen::phantom
{

/** Bottom panel housing the modulation system UI:
 *  - Mode bar: SLOTS / MATRIX toggle buttons + counter
 *  - Slot row: 11 modulator slots (Task 2 wires)
 *  - Matrix view: overlay component (Task 3 wires)
 *
 *  Replaces the WebView2 modulation-panel.js + matrix.js. */
class ModulationPanel : public juce::Component
{
public:
    ModulationPanel(PhantomProcessor& processor,
                    juce::AudioProcessorValueTreeState& apvts);
    ~ModulationPanel() override;

    /** Fires when the user clicks MATRIX. Boolean argument: new active state. */
    std::function<void(bool)> onMatrixToggle;

    /** Fires when the slot row is shown/hidden via the Modulations toggle. */
    std::function<void(bool)> onSlotsExpandedChanged;

    /** True if MATRIX mode is active (slot row collapsed, mode bar only). */
    bool isMatrixActive() const noexcept { return matrixActive; }

    /** True if the Modulations slot row is expanded (visible). Default false. */
    bool isSlotsExpanded() const noexcept { return slotsExpanded; }

    /** Footer height when the slot row is collapsed. */
    static constexpr int kCollapsedHeight = 48;

    /** Update the routing counter (called by NativePluginEditor on state change). */
    void setRoutingCount(int count);

    // Region bounds (panel-local) for the guided tour's spotlights.
    juce::Rectangle<int> getSlotsButtonBounds()  const noexcept { return slotsButton.getBounds(); }
    juce::Rectangle<int> getMatrixButtonBounds() const noexcept { return matrixButton.getBounds(); }
    juce::Rectangle<int> getMacroSlotBounds(int macroIdx) const;
    juce::Rectangle<int> getMorphSlotBounds() const;

    /** Allows external code (NativePluginEditor) to install onSlotClicked
     *  handlers on each slot. */
    juce::OwnedArray<ModSlot>& getSlots() noexcept { return slots; }

    void paint(juce::Graphics& g) override;
    void resized() override;

private:
    PhantomProcessor& processor;
    juce::AudioProcessorValueTreeState& apvts;

    juce::TextButton slotsButton  { "MODULATIONS" };
    juce::TextButton matrixButton { "MATRIX"      };
    juce::Label      counterLabel;
    bool matrixActive  { false };
    bool slotsExpanded { false };   // hidden into footer by default

    juce::OwnedArray<ModSlot> slots;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR(ModulationPanel)
};

} // namespace kaigen::phantom
