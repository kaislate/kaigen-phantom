// Source/EditorViewState.h
#pragma once
#include <juce_data_structures/juce_data_structures.h>

namespace kaigen::phantom
{

/** Editor-level view state. Persisted in <EditorView> as a sibling of
 *  <EngineFocus>/<SpectrumView>/<MatrixView> inside the <PluginState> wrapper.
 *  NOT preset state — preset switching doesn't change which editor opens. */
struct EditorViewState
{
    bool useNativeEditor       { false };
    bool packAnimationsEnabled { true };   // GIF cover playback in PresetBrowser
    bool tutorialCompleted     { false };  // first-run tour was finished or skipped
};

inline void writeEditorViewToTree(juce::ValueTree& parent, const EditorViewState& s)
{
    juce::ValueTree node("EditorView");
    node.setProperty("useNativeEditor",       s.useNativeEditor,       nullptr);
    node.setProperty("packAnimationsEnabled", s.packAnimationsEnabled, nullptr);
    node.setProperty("tutorialCompleted",     s.tutorialCompleted,     nullptr);
    parent.appendChild(node, nullptr);
}

inline EditorViewState readEditorViewFromTree(const juce::ValueTree& parent)
{
    EditorViewState s;
    auto node = parent.getChildWithName("EditorView");
    if (! node.isValid()) return s;
    if (node.hasProperty("useNativeEditor"))
        s.useNativeEditor = (bool) node.getProperty("useNativeEditor");
    if (node.hasProperty("packAnimationsEnabled"))
        s.packAnimationsEnabled = (bool) node.getProperty("packAnimationsEnabled");
    if (node.hasProperty("tutorialCompleted"))
        s.tutorialCompleted = (bool) node.getProperty("tutorialCompleted");
    return s;
}

} // namespace kaigen::phantom
