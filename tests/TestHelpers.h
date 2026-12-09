// tests/TestHelpers.h
#pragma once
#include <juce_core/juce_core.h>

/** Isolated presets root for PresetManager tests.

 *  Each test gets a unique temp directory instead of writing into the
 *  user's real %APPDATA%/Kaigen/KaigenPhantom/Presets folder, so a test can
 *  never damage installed presets and parallel runs can't collide.

 *  Declare it BEFORE the PresetManager in a test: locals are destroyed in
 *  reverse order, so the manager (and its 2 s rescan timer) must die before
 *  the directory is removed. */
struct TempPresetRoot
{
    juce::File root;

    TempPresetRoot()
        : root (juce::File::getSpecialLocation (juce::File::tempDirectory)
                    .getChildFile ("kaigen-presets-" + juce::Uuid().toString()))
    {
        root.createDirectory();
    }

    ~TempPresetRoot() { root.deleteRecursively(); }

    TempPresetRoot (const TempPresetRoot&) = delete;
    TempPresetRoot& operator= (const TempPresetRoot&) = delete;
};
