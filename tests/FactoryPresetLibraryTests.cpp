// tests/FactoryPresetLibraryTests.cpp
//
// Validates the shipped Factory preset library against the REAL parameter
// layout (Source/Parameters.h), not a stub:
//   * every preset parses and uses the production state root type;
//   * every preset carries exactly one PARAM child per APVTS parameter,
//     with no unknown ids;
//   * every value is inside its parameter's NormalisableRange;
//   * replaceState() round-trips every value (proves raw-value encoding).
//
// The preset files are read from KAIGEN_FACTORY_PRESET_DIR, a compile
// definition pointing at Source/FactoryPacks/Factory, so the test sees the
// same files the build embeds into the Factory pack.

#include <catch2/catch_test_macros.hpp>
#include <catch2/catch_approx.hpp>

#include "../Source/Parameters.h"
#include "../Source/PresetManager.h"
#include "TestHelpers.h"

#include <juce_audio_processors/juce_audio_processors.h>
#include <set>

using namespace kaigen::phantom;

namespace {

class StubPresetProcessor : public juce::AudioProcessor
{
public:
    StubPresetProcessor()
        : AudioProcessor (BusesProperties()
            .withInput ("In",  juce::AudioChannelSet::stereo(), true)
            .withOutput("Out", juce::AudioChannelSet::stereo(), true))
    {}

    const juce::String getName() const override            { return "StubPresetProcessor"; }
    void prepareToPlay (double, int) override               {}
    void releaseResources() override                        {}
    void processBlock (juce::AudioBuffer<float>&, juce::MidiBuffer&) override {}
    juce::AudioProcessorEditor* createEditor() override     { return nullptr; }
    bool hasEditor() const override                         { return false; }
    bool acceptsMidi() const override                       { return false; }
    bool producesMidi() const override                      { return false; }
    double getTailLengthSeconds() const override            { return 0.0; }
    int  getNumPrograms() override                          { return 1; }
    int  getCurrentProgram() override                       { return 0; }
    void setCurrentProgram (int) override                   {}
    const juce::String getProgramName (int) override        { return {}; }
    void changeProgramName (int, const juce::String&) override {}
    void getStateInformation (juce::MemoryBlock&) override   {}
    void setStateInformation (const void*, int) override     {}
};

juce::File factoryPresetDir()
{
    return juce::File (KAIGEN_FACTORY_PRESET_DIR);
}

struct ParsedPreset
{
    juce::File    file;
    juce::ValueTree tree;
};

std::vector<ParsedPreset> loadAllPresets()
{
    std::vector<ParsedPreset> presets;
    const auto dir = factoryPresetDir();
    REQUIRE (dir.isDirectory());

    for (const auto& f : dir.findChildFiles (juce::File::findFiles, false, "*.fxp"))
    {
        auto xml = juce::parseXML (f);
        REQUIRE (xml != nullptr);
        auto tree = juce::ValueTree::fromXml (*xml);
        REQUIRE (tree.isValid());
        presets.push_back ({ f, tree });
    }
    return presets;
}

} // namespace

TEST_CASE ("Factory library ships at least 50 presets", "[factory-presets]")
{
    const auto presets = loadAllPresets();
    CHECK (presets.size() >= 50);

    std::set<juce::String> names;
    for (const auto& p : presets)
    {
        auto meta = p.tree.getChildWithName ("Metadata");
        REQUIRE (meta.isValid());
        const auto name = meta.getProperty ("name").toString();
        CHECK (name.isNotEmpty());
        CHECK (names.insert (name).second);   // no duplicates
        CHECK (meta.getProperty ("description").toString().isNotEmpty());
        CHECK (meta.getProperty ("designer").toString().isNotEmpty());
    }
}

TEST_CASE ("Every factory preset matches the production APVTS schema", "[factory-presets]")
{
    StubPresetProcessor stub;
    juce::AudioProcessorValueTreeState apvts (stub, nullptr, "PHANTOM_STATE",
                                             createParameterLayout());

    const auto expectedIds = getAllParameterIDs();

    for (const auto& p : loadAllPresets())
    {
        INFO ("preset: " << p.file.getFileName());

        // Root type must match the live APVTS state type, otherwise
        // PresetManager::loadPreset() rejects it in the real plugin.
        CHECK (p.tree.getType() == apvts.state.getType());

        std::set<juce::String> seen;
        for (int i = 0; i < p.tree.getNumChildren(); ++i)
        {
            auto child = p.tree.getChild (i);
            if (! child.hasType ("PARAM")) continue;

            const auto id = child.getProperty ("id").toString();
            INFO ("param: " << id);
            CHECK (apvts.getParameter (id) != nullptr);   // no unknown ids
            CHECK (seen.insert (id).second);              // no duplicates
        }

        CHECK (seen.size() == expectedIds.size());
        for (const auto& id : expectedIds)
        {
            INFO ("missing: " << id);
            CHECK (seen.count (id) == 1);
        }
    }
}

TEST_CASE ("Every factory preset value is legal and round-trips through APVTS",
           "[factory-presets]")
{
    StubPresetProcessor stub;
    juce::AudioProcessorValueTreeState apvts (stub, nullptr, "PHANTOM_STATE",
                                             createParameterLayout());

    for (const auto& p : loadAllPresets())
    {
        INFO ("preset: " << p.file.getFileName());

        // Legality check on the authored values before applying: a value is
        // legal if converting to normalised and back reproduces it (catches
        // out-of-range values AND off-grid stepped/choice values).
        for (int i = 0; i < p.tree.getNumChildren(); ++i)
        {
            auto child = p.tree.getChild (i);
            if (! child.hasType ("PARAM")) continue;
            const auto id = child.getProperty ("id").toString();
            auto* param = apvts.getParameter (id);
            if (param == nullptr) continue;   // covered by the schema test

            const float value = (float) (double) child.getProperty ("value");
            const float back  = param->convertFrom0to1 (param->convertTo0to1 (value));
            INFO ("param " << id << " = " << value << " round-trips to " << back);
            CHECK (back == Catch::Approx (value).margin (1.0e-3));
        }

        apvts.replaceState (p.tree);

        for (int i = 0; i < p.tree.getNumChildren(); ++i)
        {
            auto child = p.tree.getChild (i);
            if (! child.hasType ("PARAM")) continue;
            const auto id = child.getProperty ("id").toString();
            auto* raw = apvts.getRawParameterValue (id);
            if (raw == nullptr) continue;

            const float expected = (float) (double) child.getProperty ("value");
            INFO ("param " << id << " expected " << expected
                  << " got " << raw->load());
            CHECK (raw->load() == Catch::Approx (expected).margin (1.0e-3));
        }
    }
}

TEST_CASE ("Every factory preset metadata type is a known browser type",
           "[factory-presets]")
{
    const juce::StringArray validTypes { "Piano", "Drone", "Synth", "Bass", "Experimental" };

    for (const auto& p : loadAllPresets())
    {
        auto meta = p.tree.getChildWithName ("Metadata");
        const auto type = meta.getProperty ("type", "Experimental").toString();
        INFO ("preset: " << p.file.getFileName() << " type: " << type);
        CHECK (validTypes.contains (type));
    }
}

TEST_CASE ("Every factory preset loads through PresetManager into a real APVTS",
           "[factory-presets]")
{
    // Isolated presets root (never the user's APPDATA folder).
    TempPresetRoot tmpRoot;

    StubPresetProcessor stub;
    juce::AudioProcessorValueTreeState apvts (stub, nullptr, "PHANTOM_STATE",
                                             createParameterLayout());

    // Seed the isolated Factory pack with the shipped preset files so the
    // normal scan/load path (metadata parse -> migration -> type check ->
    // replaceState) runs exactly as it does in the plugin.
    auto factoryDir = factoryPresetDir();
    auto destDir = tmpRoot.root.getChildFile ("Factory");
    REQUIRE (destDir.createDirectory().wasOk());

    std::vector<std::pair<juce::String, juce::File>> presets;
    for (const auto& f : factoryDir.findChildFiles (juce::File::findFiles, false, "*.fxp"))
    {
        const auto dest = destDir.getChildFile (f.getFileName());
        REQUIRE (f.copyFileTo (dest));

        auto xml = juce::parseXML (dest);
        REQUIRE (xml != nullptr);
        auto tree = juce::ValueTree::fromXml (*xml);
        auto meta = tree.getChildWithName ("Metadata");
        presets.push_back ({ meta.getProperty ("name").toString(), dest });
    }
    REQUIRE (presets.size() >= 50);

    PresetManager pm (tmpRoot.root);
    pm.initialize();

    for (const auto& [name, file] : presets)
    {
        INFO ("preset: " << file.getFileName());
        REQUIRE (pm.loadPreset (apvts, name, "Factory"));
        // Metadata survives the load inside the APVTS state.
        CHECK (apvts.state.getChildWithName ("Metadata").isValid());
    }
}
