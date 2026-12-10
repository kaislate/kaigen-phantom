// Source/UI/panels/TutorialOverlay.cpp
#include "TutorialOverlay.h"
#include "../Theme.h"

namespace kaigen::phantom
{

namespace
{
    constexpr int kCardWidth = 440;
    constexpr int kMargin    = 24;
    constexpr int kPad       = 20;
    constexpr int kBtnH      = 26;
    constexpr int kBtnGap    = 8;
    constexpr int kTitleH    = 20;
    constexpr int kTitleGap  = 8;
    constexpr int kFooterGap = 16;

    juce::Font titleFont()
    {
        return juce::Font (juce::FontOptions (Theme::uiFontFamily(), 15.0f, juce::Font::bold))
                   .withExtraKerningFactor (0.18f);
    }

    juce::Font bodyFont()
    {
        return juce::Font (juce::FontOptions (Theme::uiFontFamily(), 13.0f, juce::Font::plain));
    }

    juce::Font counterFont()
    {
        return juce::Font (juce::FontOptions (Theme::uiFontFamily(), 10.0f, juce::Font::bold))
                   .withExtraKerningFactor (0.20f);
    }

    int measureWrappedText (const juce::String& text, float width, const juce::Font& font)
    {
        juce::AttributedString as;
        as.setFont (font);
        as.setWordWrap (juce::AttributedString::byWord);
        as.append (text);

        juce::TextLayout layout;
        layout.createLayout (as, width);
        return juce::jmax (1, (int) std::ceil (layout.getHeight()));
    }
}

TutorialOverlay::TutorialOverlay()
{
    setInterceptsMouseClicks (true, true);
    setMouseClickGrabsKeyboardFocus (false);

    auto setupButton = [this] (juce::TextButton& b)
    {
        b.setColour (juce::TextButton::buttonColourId,   juce::Colours::transparentBlack);
        b.setColour (juce::TextButton::buttonOnColourId, juce::Colours::transparentBlack);
        b.setColour (juce::TextButton::textColourOffId,  Theme::textOnLightBody);
        b.setColour (juce::TextButton::textColourOnId,   Theme::textOnLightBody);
        addChildComponent (b);
        b.setVisible (false);
    };

    setupButton (backButton);
    setupButton (nextButton);
    setupButton (skipButton);

    backButton.onClick = [this] { showStep (current - 1); };
    nextButton.onClick = [this]
    {
        if (current + 1 >= (int) steps.size()) finish();
        else                                  showStep (current + 1);
    };
    skipButton.onClick = [this] { finish(); };
}

TutorialOverlay::~TutorialOverlay() = default;

void TutorialOverlay::setSteps (std::vector<Step> newSteps)
{
    steps = std::move (newSteps);
    if (running)
    {
        if (steps.empty()) stop();
        else               showStep (juce::jlimit (0, (int) steps.size() - 1, current));
    }
}

void TutorialOverlay::start (int stepIndex)
{
    if (steps.empty()) return;
    running = true;
    setVisible (true);
    showStep (stepIndex);
}

void TutorialOverlay::stop()
{
    running = false;
    setVisible (false);
}

void TutorialOverlay::finish()
{
    stop();
    if (onFinished) onFinished();
}

void TutorialOverlay::showStep (int index)
{
    if (steps.empty()) { finish(); return; }

    current = juce::jlimit (0, (int) steps.size() - 1, index);

    const bool isLast = (current + 1 >= (int) steps.size());
    backButton.setEnabled (current > 0);
    nextButton.setButtonText (isLast ? "Finish" : "Next");

    backButton.setVisible (true);
    nextButton.setVisible (true);
    skipButton.setVisible (true);

    layout();
    repaint();
}

juce::Rectangle<int> TutorialOverlay::spotlightBounds() const
{
    if (current < 0 || current >= (int) steps.size()) return {};
    const auto& step = steps[(size_t) current];

    if (step.target != nullptr && step.target->isVisible())
        return getLocalArea (step.target, step.target->getLocalBounds()).expanded (6);

    if (! step.targetBounds.isEmpty())
        return step.targetBounds.expanded (6);

    return {};
}

int TutorialOverlay::measureBodyHeight (const juce::String& text) const
{
    return measureWrappedText (text, (float) (kCardWidth - kPad * 2), bodyFont()) + 2;
}

juce::Rectangle<int> TutorialOverlay::placeCard (juce::Rectangle<int> target, int cardHeight) const
{
    const auto bounds = getLocalBounds().reduced (kMargin);

    if (target.isEmpty())
        return juce::Rectangle<int> (kCardWidth, cardHeight)
            .withCentre (getLocalBounds().getCentre());

    int x = target.getX();
    int y = 0;

    const bool fitsBelow = target.getBottom() + 16 + cardHeight <= bounds.getBottom();
    const bool fitsAbove = target.getY() - 16 - cardHeight >= bounds.getY();
    const bool fitsRight = target.getRight() + 16 + kCardWidth <= bounds.getRight();
    const bool fitsLeft  = target.getX() - 16 - kCardWidth >= bounds.getX();

    if (fitsBelow)      y = target.getBottom() + 16;
    else if (fitsAbove) y = target.getY() - 16 - cardHeight;
    else if (fitsRight) { x = target.getRight() + 16; y = target.getCentreY() - cardHeight / 2; }
    else if (fitsLeft)  { x = target.getX() - 16 - kCardWidth; y = target.getCentreY() - cardHeight / 2; }
    else
    {
        x = (getWidth() - kCardWidth) / 2;
        y = (getHeight() - cardHeight) / 2;
    }

    x = juce::jlimit (bounds.getX(), juce::jmax (bounds.getX(), bounds.getRight() - kCardWidth), x);
    y = juce::jlimit (bounds.getY(), juce::jmax (bounds.getY(), bounds.getBottom() - cardHeight), y);

    return { x, y, kCardWidth, cardHeight };
}

void TutorialOverlay::layout()
{
    if (current < 0 || current >= (int) steps.size()) return;

    const int bodyH = measureBodyHeight (steps[(size_t) current].body);
    const int cardH = kPad + kTitleH + kTitleGap + bodyH + kFooterGap + kBtnH + kPad;

    cardBounds = placeCard (spotlightBounds(), cardH);

    const int by = cardBounds.getBottom() - kPad - kBtnH;
    int       bx = cardBounds.getRight() - kPad;

    nextButton.setBounds (bx - 76, by, 76, kBtnH); bx -= 76 + kBtnGap;
    backButton.setBounds (bx - 64, by, 64, kBtnH);

    skipButton.setBounds (cardBounds.getX() + kPad, by, 64, kBtnH);
}

void TutorialOverlay::resized()
{
    layout();
}

void TutorialOverlay::paint (juce::Graphics& g)
{
    if (current < 0 || current >= (int) steps.size()) return;

    const auto spot = spotlightBounds();

    // Dim everything except the spotlight. Even-odd winding punches the hole.
    juce::Path scrim;
    scrim.setUsingNonZeroWinding (false);
    scrim.addRectangle (getLocalBounds().toFloat());
    if (! spot.isEmpty())
        scrim.addRoundedRectangle (spot.toFloat(), 10.0f);

    g.setColour (juce::Colour (0x99000000));   // 60% black
    g.fillPath (scrim);

    if (! spot.isEmpty())
    {
        g.setColour (Theme::accentBlue.withAlpha (0.9f));
        g.drawRoundedRectangle (spot.toFloat(), 10.0f, 1.5f);
    }

    // Card shadow + silver surface.
    {
        juce::Path shadow;
        shadow.addRoundedRectangle (cardBounds.toFloat(), 8.0f);
        juce::DropShadow (juce::Colour (0x40000000), 18, { 0, 6 }).drawForPath (g, shadow);
    }

    juce::ColourGradient grad (juce::Colour (0xffBBBDBF), cardBounds.toFloat().getTopLeft(),
                               juce::Colour (0xffAEAFB1), cardBounds.toFloat().getBottomRight(), false);
    g.setGradientFill (grad);
    g.fillRoundedRectangle (cardBounds.toFloat(), 8.0f);
    g.setColour (juce::Colour (0x26000000));
    g.drawRoundedRectangle (cardBounds.toFloat(), 8.0f, 1.0f);

    auto inner = cardBounds.reduced (kPad);

    // Title + step counter.
    auto titleArea = inner.removeFromTop (kTitleH);
    g.setColour (Theme::textOnLightBody);
    g.setFont (titleFont());
    g.drawText (steps[(size_t) current].title.toUpperCase(), titleArea,
                juce::Justification::centredLeft, false);

    g.setColour (Theme::textOnLightLabel);
    g.setFont (counterFont());
    g.drawText (juce::String (current + 1) + " / " + juce::String ((int) steps.size()),
                titleArea, juce::Justification::centredRight, false);

    inner.removeFromTop (kTitleGap);

    // Body.
    auto bodyArea = inner.removeFromTop (measureBodyHeight (steps[(size_t) current].body));
    g.setColour (Theme::textOnLightBody);
    g.setFont (bodyFont());
    g.drawFittedText (steps[(size_t) current].body, bodyArea,
                      juce::Justification::topLeft, 100, 1.0f);
}

void TutorialOverlay::mouseDown (const juce::MouseEvent&)
{
    // Modal by construction: swallow clicks on the scrim so the controls
    // underneath the overlay can't be operated while the tour is running.
}

} // namespace kaigen::phantom
