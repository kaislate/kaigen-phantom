// Source/UI/panels/TutorialOverlay.h
#pragma once
#include <juce_gui_basics/juce_gui_basics.h>
#include <functional>
#include <vector>

namespace kaigen::phantom
{

/** First-run / on-demand guided tour.

 *  A full-editor overlay that dims everything except an optional spotlight
 *  around a target component, and shows a step card with title, body text,
 *  Back / Next / Skip controls.

 *  Steps are supplied by the editor (it knows the layout regions); this
 *  component owns only presentation and step navigation. Visibility follows
 *  the same pattern as SettingsOverlay: owned by NativePluginEditor, added
 *  hidden, fronted when shown. */
class TutorialOverlay : public juce::Component
{
public:
    struct Step
    {
        /** Component to highlight. May be nullptr when targetBounds is set
         *  or for a centred message. */
        juce::Component* target { nullptr };

        /** Alternative spotlight, in the overlay's coordinate space (the
         *  whole editor). Used to highlight a sub-region of a panel. */
        juce::Rectangle<int> targetBounds;

        juce::String title;
        juce::String body;
    };

    TutorialOverlay();
    ~TutorialOverlay() override;

    void setSteps (std::vector<Step> newSteps);

    /** Shows the tour starting at `stepIndex`. */
    void start (int stepIndex = 0);

    /** Hides the tour without firing onFinished. */
    void stop();

    bool isRunning() const noexcept { return running; }

    /** Fired when the tour reaches the last step's Finish button or Skip. */
    std::function<void()> onFinished;

    void paint (juce::Graphics& g) override;
    void resized() override;
    void mouseDown (const juce::MouseEvent& e) override;

private:
    void showStep (int index);
    void finish();
    void layout();

    juce::Rectangle<int> spotlightBounds() const;
    juce::Rectangle<int> placeCard (juce::Rectangle<int> target, int cardHeight) const;
    int measureBodyHeight (const juce::String& text) const;

    std::vector<Step> steps;
    int  current { -1 };
    bool running { false };

    juce::Rectangle<int> cardBounds;

    juce::TextButton backButton { "Back" };
    juce::TextButton nextButton { "Next" };
    juce::TextButton skipButton { "Skip" };

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR(TutorialOverlay)
};

} // namespace kaigen::phantom
