#include <catch2/catch_test_macros.hpp>
#include "../Source/EditorViewState.h"

using namespace kaigen::phantom;

TEST_CASE("EditorViewState defaults", "[editor-view]")
{
    EditorViewState s;
    REQUIRE(s.packAnimationsEnabled);
    REQUIRE_FALSE(s.tutorialCompleted);
}

TEST_CASE("writeEditorViewToTree + readEditorViewFromTree round-trip",
          "[editor-view][persistence]")
{
    juce::ValueTree wrapper("PluginState");
    EditorViewState in;
    in.packAnimationsEnabled = false;
    in.tutorialCompleted     = true;
    writeEditorViewToTree(wrapper, in);

    auto out = readEditorViewFromTree(wrapper);
    REQUIRE_FALSE(out.packAnimationsEnabled);
    REQUIRE(out.tutorialCompleted);
}

TEST_CASE("readEditorViewFromTree returns defaults when child absent",
          "[editor-view][persistence]")
{
    juce::ValueTree wrapper("PluginState");
    auto out = readEditorViewFromTree(wrapper);
    REQUIRE(out.packAnimationsEnabled);
    REQUIRE_FALSE(out.tutorialCompleted);
}
