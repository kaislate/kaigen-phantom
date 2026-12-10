// Source/UI/widgets/PresetDropdown.cpp
#include "PresetDropdown.h"
#include "../Theme.h"
#include "../../PluginProcessor.h"
#include "../../PresetManager.h"
#include <set>
#include <map>

namespace kaigen::phantom
{

namespace
{
    inline juce::ColourGradient cardGradient(juce::Rectangle<float> b)
    {
        return { juce::Colour(0xffBBBDBF), b.getX(),     b.getY(),
                 juce::Colour(0xffAEAFB1), b.getRight(), b.getBottom(), false };
    }
    inline juce::ColourGradient sidebarGradient(juce::Rectangle<float> b)
    {
        return { juce::Colour(0xffC5C7C9), b.getX(),     b.getY(),
                 juce::Colour(0xffBBBDBF), b.getRight(), b.getBottom(), false };
    }

    constexpr juce::uint32 kTextStrong  = 0xd9000000;
    constexpr juce::uint32 kTextBody    = 0xb3000000;
    constexpr juce::uint32 kTextLabel   = 0x80000000;
    constexpr juce::uint32 kTextDim     = 0x66000000;
    constexpr juce::uint32 kRowHover    = 0x0f000000;
    constexpr juce::uint32 kRowActive   = 0x1a000000;
    constexpr juce::uint32 kBorderSoft  = 0x1f000000;
}

PresetDropdown::PresetDropdown(PhantomProcessor& p, juce::AudioProcessorValueTreeState& a)
    : processor(p), apvts(a)
{
    // The component itself is the full-editor overlay; only the cardBounds
    // sub-rect actually paints. Backdrop must be transparent so the rest
    // of the editor stays visible behind the dropdown.
    setOpaque(false);
    setVisible(false);
    processor.getPresetManager().addChangeListener(this);
}

PresetDropdown::~PresetDropdown()
{
    processor.getPresetManager().removeChangeListener(this);
}

void PresetDropdown::changeListenerCallback(juce::ChangeBroadcaster*)
{
    if (! isVisible()) return;
    rebuildList();
    applyCategoryFilter();
    repaint();
}

void PresetDropdown::anchorBelow(juce::Rectangle<int> anchorInEditor)
{
    const int x = juce::jmax(8,
                  juce::jmin(getWidth() - kCardW - 8,
                             anchorInEditor.getCentreX() - kCardW / 2));
    int y = anchorInEditor.getBottom() + kAnchorGap;
    if (y + kCardH > getHeight() - 8)
        y = juce::jmax(8, anchorInEditor.getY() - kAnchorGap - kCardH);

    cardBounds = { x, y, kCardW, kCardH };
    repaint();
}

void PresetDropdown::visibilityChanged()
{
    if (! isVisible())
    {
        hoverPresetIdx = -1;
        hoverCategoryIdx = -1;
        return;
    }
    rebuildList();
    applyCategoryFilter();
    repaint();
}

void PresetDropdown::rebuildList()
{
    allPresets.clear();
    categories.clear();

    // Collect every preset + their unique types.
    std::set<juce::String> typeSet;
    int  totalCount      = 0;
    int  favoritesCount  = 0;
    std::map<juce::String, int> typeCounts;
    std::map<juce::String, int> packCounts;

    const auto packs = processor.getPresetManager().getAllPresets();
    for (const auto& [packName, presets] : packs)
    {
        for (const auto& p : presets)
        {
            PresetEntry e;
            e.name       = p.metadata.name;
            e.pack       = packName;
            e.type       = p.metadata.type;
            e.isFavorite = p.metadata.isFavorite;
            allPresets.push_back(std::move(e));

            ++totalCount;
            if (p.metadata.isFavorite) ++favoritesCount;
            if (p.metadata.type.isNotEmpty()) ++typeCounts[p.metadata.type];
            ++packCounts[packName];
            if (p.metadata.type.isNotEmpty()) typeSet.insert(p.metadata.type);
        }
    }

    // All ↑ Favorites ↑ Types... ↑ Packs...
    categories.push_back({ CategoryKind::All,       "All",       {},  totalCount });
    if (favoritesCount > 0)
        categories.push_back({ CategoryKind::Favorites, "Favorites", {}, favoritesCount });

    for (const auto& t : typeSet)
        categories.push_back({ CategoryKind::Type, t, t, typeCounts[t] });

    for (const auto& [packName, presets] : packs)
        categories.push_back({ CategoryKind::Pack, packName, packName, (int) presets.size() });

    if (activeCategoryIdx >= (int) categories.size())
        activeCategoryIdx = 0;
}

void PresetDropdown::applyCategoryFilter()
{
    filteredPresets.clear();
    scrollOffset = 0;
    if (activeCategoryIdx < 0 || activeCategoryIdx >= (int) categories.size()) return;
    const auto& c = categories[(size_t) activeCategoryIdx];

    for (const auto& p : allPresets)
    {
        switch (c.kind)
        {
            case CategoryKind::All:                                       break;
            case CategoryKind::Favorites: if (! p.isFavorite) continue;   break;
            case CategoryKind::Type:      if (p.type != c.filter) continue; break;
            case CategoryKind::Pack:      if (p.pack != c.filter) continue; break;
        }
        filteredPresets.push_back(p);
    }
    clampScroll();
}

// ── Scrolling helpers ────────────────────────────────────────────────

int PresetDropdown::visibleRowCount() const noexcept
{
    return juce::jmax(1, (kCardH - 8) / kRowH);
}

void PresetDropdown::clampScroll()
{
    const int maxOffset = juce::jmax(0, (int) filteredPresets.size() - visibleRowCount());
    scrollOffset = juce::jlimit(0, maxOffset, scrollOffset);
}

int PresetDropdown::rowIndexAt(juce::Point<int> pos) const noexcept
{
    const auto list = cardBounds.withTrimmedLeft(kSidebarW);
    if (! list.contains(pos)) return -1;

    const int rel = pos.y - (list.getY() + 4);
    if (rel < 0) return -1;

    const int row = rel / kRowH;
    if (row < 0 || row >= visibleRowCount()) return -1;

    const int idx = scrollOffset + row;
    return idx < (int) filteredPresets.size() ? idx : -1;
}

void PresetDropdown::mouseWheelMove(const juce::MouseEvent& e,
                                    const juce::MouseWheelDetails& wheel)
{
    if (! cardBounds.contains(e.getPosition())) return;
    if ((int) filteredPresets.size() <= visibleRowCount()) return;

    const int delta = wheel.deltaY > 0.0f ? -3 : 3;
    const int before = scrollOffset;
    scrollOffset += delta;
    clampScroll();

    if (scrollOffset != before)
    {
        hoverPresetIdx = -1;
        repaint();
    }
}


void PresetDropdown::loadPresetAt(int filteredIdx)
{
    if (filteredIdx < 0 || filteredIdx >= (int) filteredPresets.size()) return;
    const auto& p = filteredPresets[(size_t) filteredIdx];
    if (processor.loadPreset(p.name, p.pack))
    {
        if (onPresetSelected) onPresetSelected(p.name, p.pack);
        setVisible(false);
    }
}

void PresetDropdown::paint(juce::Graphics& g)
{
    if (cardBounds.isEmpty()) return;
    const auto cardF = cardBounds.toFloat();
    constexpr float corner = 4.0f;

    // Drop shadow under the card.
    {
        juce::DropShadow ds(juce::Colour(0x40000000), 12, { 0, 4 });
        juce::Path p; p.addRoundedRectangle(cardF, corner);
        ds.drawForPath(g, p);
    }

    // Card body.
    g.setGradientFill(cardGradient(cardF));
    g.fillRoundedRectangle(cardF, corner);
    g.setColour(juce::Colour(0x26000000));
    g.drawRoundedRectangle(cardF.reduced(0.5f), corner, 1.0f);

    // ── Sidebar ─────────────────────────────────────────────────────────
    auto sidebar = cardBounds.withWidth(kSidebarW);
    g.setGradientFill(sidebarGradient(sidebar.toFloat()));
    g.fillRoundedRectangle(sidebar.toFloat(), corner);
    // Paint over the right two corners so they don't round (sidebar is
    // adjacent to the list — should be a sharp inner edge there).
    g.fillRect(juce::Rectangle<float>((float) (sidebar.getRight() - corner),
                                       (float) sidebar.getY(),
                                       (float) corner,
                                       (float) sidebar.getHeight()));

    g.setColour(juce::Colour(kBorderSoft));
    g.drawLine((float) sidebar.getRight(), (float) sidebar.getY(),
                (float) sidebar.getRight(), (float) sidebar.getBottom(), 1.0f);

    // Category rows.
    {
        auto y = sidebar.getY() + 4;
        for (size_t i = 0; i < categories.size(); ++i)
        {
            const auto& c = categories[i];
            const bool isActive = ((int) i == activeCategoryIdx);
            const bool isHover  = ((int) i == hoverCategoryIdx);

            const auto rowBounds = juce::Rectangle<int>(sidebar.getX() + 4, y,
                                                         sidebar.getWidth() - 8, kCatRowH);

            if (isActive || isHover)
            {
                g.setColour(juce::Colour(isActive ? kRowActive : kRowHover));
                g.fillRoundedRectangle(rowBounds.toFloat(), 3.0f);
            }

            // Active checkmark.
            if (isActive)
            {
                g.setColour(juce::Colour(0xff4a7a4a));
                g.setFont(juce::FontOptions(Theme::uiFontFamily(), 10.0f, juce::Font::bold));
                g.drawText(juce::String(juce::CharPointer_UTF8("\xE2\x9C\x93")),
                           rowBounds.withWidth(14).translated(4, 0),
                           juce::Justification::centred, false);
            }

            g.setColour(juce::Colour(isActive ? kTextStrong : kTextBody));
            g.setFont(juce::FontOptions(Theme::uiFontFamily(), 11.0f,
                                         isActive ? juce::Font::bold : juce::Font::plain));
            g.drawText(c.label,
                       rowBounds.withTrimmedLeft(20),
                       juce::Justification::centredLeft, false);

            if (c.count > 0)
            {
                g.setColour(juce::Colour(kTextDim));
                g.setFont(juce::FontOptions(Theme::uiFontFamily(), 10.0f, juce::Font::plain));
                g.drawText("(" + juce::String(c.count) + ")",
                           rowBounds.withTrimmedRight(8),
                           juce::Justification::centredRight, false);
            }
            y += kCatRowH;
            if (y + kCatRowH > sidebar.getBottom()) break;
        }
    }

    // ── Preset list (scrolled window into filteredPresets) ─────────────
    auto list = cardBounds.withTrimmedLeft(kSidebarW);
    if (filteredPresets.empty())
    {
        g.setColour(juce::Colour(kTextDim));
        g.setFont(juce::FontOptions(Theme::uiFontFamily(), 11.0f, juce::Font::plain));
        g.drawText("No presets in this category",
                   list.reduced(12),
                   juce::Justification::centredTop, true);
        return;
    }

    {
        const int first = scrollOffset;
        const int last  = juce::jmin((int) filteredPresets.size(),
                                    first + visibleRowCount());

        auto y = list.getY() + 4;
        for (int i = first; i < last; ++i)
        {
            const auto rowBounds = juce::Rectangle<int>(list.getX() + 4, y,
                                                         list.getWidth() - 8, kRowH);

            if (i == hoverPresetIdx)
            {
                g.setColour(juce::Colour(kRowHover));
                g.fillRoundedRectangle(rowBounds.toFloat(), 3.0f);
            }
            g.setColour(juce::Colour(kTextStrong));
            g.setFont(juce::FontOptions(Theme::uiFontFamily(), 11.0f, juce::Font::plain));
            g.drawText(filteredPresets[(size_t) i].name,
                       rowBounds.reduced(10, 0),
                       juce::Justification::centredLeft, false);

            y += kRowH;
        }

        // Thin scroll indicator when the list overflows.
        const int total = (int) filteredPresets.size();
        if (total > visibleRowCount())
        {
            const auto track = juce::Rectangle<float>(
                (float) list.getRight() - 5.0f, (float) list.getY() + 6.0f,
                2.0f, (float) list.getHeight() - 12.0f);
            g.setColour(juce::Colour(0x22000000));
            g.fillRoundedRectangle(track, 1.0f);

            const float fracStart = (float) scrollOffset / (float) total;
            const float fracSize  = (float) visibleRowCount() / (float) total;
            const float handleY   = track.getY() + track.getHeight() * fracStart;
            const float handleH   = juce::jmax(8.0f, track.getHeight() * fracSize);
            g.setColour(juce::Colour(0x66000000));
            g.fillRoundedRectangle(track.getX(), handleY, track.getWidth(), handleH, 1.0f);
        }
    }
}

void PresetDropdown::resized()
{
    // Component fills the editor; cardBounds is set by anchorBelow().
}

void PresetDropdown::mouseMove(const juce::MouseEvent& e)
{
    int newCat = -1;
    int newPreset = -1;

    if (cardBounds.contains(e.getPosition()))
    {
        // Sidebar?
        const auto sidebar = cardBounds.withWidth(kSidebarW);
        if (sidebar.contains(e.getPosition()))
        {
            int y = sidebar.getY() + 4;
            for (size_t i = 0; i < categories.size(); ++i)
            {
                if (e.y >= y && e.y < y + kCatRowH) { newCat = (int) i; break; }
                y += kCatRowH;
            }
        }
        else
        {
            newPreset = rowIndexAt(e.getPosition());
        }
    }

    if (newCat != hoverCategoryIdx || newPreset != hoverPresetIdx)
    {
        hoverCategoryIdx = newCat;
        hoverPresetIdx   = newPreset;
        repaint();
    }
}

void PresetDropdown::mouseExit(const juce::MouseEvent&)
{
    if (hoverCategoryIdx != -1 || hoverPresetIdx != -1)
    {
        hoverCategoryIdx = -1;
        hoverPresetIdx   = -1;
        repaint();
    }
}

void PresetDropdown::mouseDown(const juce::MouseEvent& e)
{
    if (! cardBounds.contains(e.getPosition()))
    {
        setVisible(false);
        return;
    }

    const auto sidebar = cardBounds.withWidth(kSidebarW);
    if (sidebar.contains(e.getPosition()))
    {
        int y = sidebar.getY() + 4;
        for (size_t i = 0; i < categories.size(); ++i)
        {
            if (e.y >= y && e.y < y + kCatRowH)
            {
                if ((int) i != activeCategoryIdx)
                {
                    activeCategoryIdx = (int) i;
                    applyCategoryFilter();
                    hoverPresetIdx = -1;
                    repaint();
                }
                return;
            }
            y += kCatRowH;
        }
        return;
    }

    const int idx = rowIndexAt(e.getPosition());
    if (idx >= 0)
        loadPresetAt(idx);
}

} // namespace kaigen::phantom
