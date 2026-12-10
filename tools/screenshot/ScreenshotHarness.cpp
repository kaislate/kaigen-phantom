// tools/screenshot/ScreenshotHarness.cpp
//
// Offscreen screenshot renderer for the native editor.
//
// Instantiates the real PhantomProcessor + native editor, drives a bass note
// through processBlock, lets the editor's widget timers run, then renders the
// editor into a PNG (no screen capture, so no other desktop window can end up
// in the image).
//
// Build (dev only):
//   cmake -S . -B build -DKAIGEN_BUILD_SCREENSHOT_TOOL=ON
//   cmake --build build --target KaigenScreenshot --config Release
//   build/KaigenScreenshot_artefacts/Release/KaigenScreenshot.exe [--silent]
//
// Output: dist/screenshots/editor.png (or editor-silent.png with --silent).
//
// Caveat: the live meters/spectrum depend on widget timers reading processor
// atomics. The harness feeds the processor and lets the timers run, but the
// window is not on screen, so anything that relies on actual on-screen paints
// (cached buffers) may render at its initial state. Diffing the normal and
// --silent renders is the quickest way to see what actually changed.

#include <juce_audio_utils/juce_audio_utils.h>
#include "../../Source/PluginProcessor.h"

namespace
{
    constexpr double kSampleRate = 44100.0;
    constexpr int    kBlockSize  = 512;

    // Sustained A1 bass with a few harmonics and a slow tremolo.
    struct ToneDriver : juce::Timer
    {
        explicit ToneDriver (PhantomProcessor& p) : processor (p), buffer (2, kBlockSize) {}

        void renderBlock()
        {
            buffer.clear();
            for (int i = 0; i < kBlockSize; ++i)
            {
                const double t = timeSeconds + (double) i / kSampleRate;
                const double trem = 0.75 + 0.25 * std::sin (t * 3.0);
                phase += 2.0 * juce::MathConstants<double>::pi * 55.0 / kSampleRate;
                if (phase > 2.0 * juce::MathConstants<double>::pi)
                    phase -= 2.0 * juce::MathConstants<double>::pi;

                const float s = (float) (trem * (0.55 * std::sin (phase)
                                              + 0.28 * std::sin (2.0 * phase)
                                              + 0.12 * std::sin (3.0 * phase)
                                              + 0.05 * std::sin (4.0 * phase)));
                buffer.setSample (0, i, s);
                buffer.setSample (1, i, s);
            }
            timeSeconds += (double) kBlockSize / kSampleRate;

            processor.processBlock (buffer, midi);
        }

        void timerCallback() override
        {
            for (int i = 0; i < 3; ++i)   // keep up with real time at 60 Hz
                renderBlock();

            if (++ticks > 90)            // ~1.5 s wall clock
            {
                stopTimer();
                juce::MessageManager::getInstance()->stopDispatchLoop();
            }
        }

        PhantomProcessor& processor;
        juce::AudioBuffer<float> buffer;
        juce::MidiBuffer midi;
        double phase = 0.0;
        double timeSeconds = 0.0;
        int ticks = 0;
    };

    struct QuitTimer : juce::Timer
    {
        void timerCallback() override
        {
            stopTimer();
            juce::MessageManager::getInstance()->stopDispatchLoop();
        }
    };
}

int main (int argc, char** argv)
{
    juce::ScopedJuceInitialiser_GUI init;

    const bool driveAudio = ! (argc > 1 && juce::String (argv[1]) == "--silent");

    PhantomProcessor processor;

    // Clean marketing shot: tour already seen, pack art enabled.
    kaigen::phantom::EditorViewState view;
    view.packAnimationsEnabled = true;
    view.tutorialCompleted     = true;
    processor.setEditorView (view);

    processor.setPlayConfigDetails (2, 2, kSampleRate, kBlockSize);
    processor.prepareToPlay (kSampleRate, kBlockSize);

    auto* editor = processor.createEditorIfNeeded();
    if (editor == nullptr)
    {
        juce::Logger::outputDebugString ("no editor");
        return 1;
    }
    editor->setSize (1300, 1050);

    // Widgets only tick while showing, so host the editor in a temporary
    // desktop window for the duration of the render.
    editor->addToDesktop (juce::ComponentPeer::windowHasTitleBar
                          | juce::ComponentPeer::windowIsTemporary);
    editor->setVisible (true);
    editor->toFront (true);

    // Drive audio while the message loop lets the editor's timers update.
    ToneDriver driver (processor);
    if (driveAudio)
        driver.startTimerHz (60);
    else
        juce::Timer::callAfterDelay (1500, [] { juce::MessageManager::getInstance()->stopDispatchLoop(); });

    juce::MessageManager::getInstance()->runDispatchLoop();

    // Let widget timers absorb the final state before the snapshot.
    {
        QuitTimer settle;
        settle.startTimer (300);
        juce::MessageManager::getInstance()->runDispatchLoop();
    }

    // Drop cached component images so the snapshot paints live state.
    std::function<void (juce::Component&)> disableBuffers = [&] (juce::Component& c)
    {
        c.setBufferedToImage (false);
        for (auto* child : c.getChildren())
            disableBuffers (*child);
    };
    disableBuffers (*editor);

    const auto image = editor->createComponentSnapshot (editor->getLocalBounds(), true, 1.0f);

    auto out = juce::File::getCurrentWorkingDirectory()
                   .getChildFile ("dist").getChildFile ("screenshots")
                   .getChildFile (driveAudio ? "editor.png" : "editor-silent.png");
    out.getParentDirectory().createDirectory();

    bool ok = false;
    if (auto stream = std::unique_ptr<juce::FileOutputStream> (out.createOutputStream()))
        ok = juce::PNGImageFormat().writeImageToStream (image, *stream);

    processor.editorBeingDeleted (editor);
    editor->removeFromDesktop();
    delete editor;

    juce::Logger::outputDebugString (ok ? "wrote " + out.getFullPathName()
                                       : "failed to write " + out.getFullPathName());
    return ok ? 0 : 1;
}
