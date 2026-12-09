#pragma once

#include <juce_core/juce_core.h>
#include <juce_events/juce_events.h>
#include <juce_audio_processors/juce_audio_processors.h>
#include <vector>
#include <map>
#include <set>

namespace kaigen::phantom
{

// PR1 (2026-05-04) unified the dual-SKU split into a single always-on
// dual-engine binary. The legacy AB / ABMorph save kinds — which depended
// on ABSlotManager and the per-slot APVTS clones it used to maintain —
// are gone; every save is a Single now. Old presets that still carry
// <SlotB> / <MorphConfig> children are still loadable: PresetMigration
// folds them back into the new a_/b_ prefixed APVTS layout on load.
enum class PresetKind
{
    Single
};

juce::String presetKindToString(PresetKind);
PresetKind   presetKindFromString(const juce::String&);

struct PresetMetadata
{
    juce::String name;         // "Warm Bass Boost"
    juce::String type;         // "Piano" | "Drone" | "Synth" | "Bass" | "Experimental"
    juce::String designer;     // "Kai Slate" | user name
    juce::String description;  // Optional free-form notes from the designer
    juce::String packName;     // "Factory" | "User" | pack folder name
    bool isFactory = false;
    bool isFavorite = false;
    PresetKind   presetKind = PresetKind::Single;
};

// Parameter values extracted from a preset for the browser preview spectrum.
// Populated once at scan time so hovering a preset triggers no disk I/O.
struct PreviewData
{
    float h[7]       {};       // recipe_h2 .. recipe_h8, normalized 0..1
    float crossover  = 120.0f; // phantom_threshold in Hz (matches APVTS default in Parameters.h)
    int   skip       = 0;      // synth_skip, 0..8 (matches APVTS default)
};

struct PresetInfo
{
    PresetMetadata metadata;
    PreviewData    preview;
    juce::File     file;            // Empty when sourced from embedded BinaryData
    juce::MemoryBlock embeddedData; // Non-empty only for embedded factory packs
};

// A preset pack = any directory under Presets/. Factory and User are the
// built-in packs; third-party packs live in their own sibling folders.
// Optional `pack.json` in the folder provides display metadata; optional
// `cover.png` provides album art. Both are optional.
struct PackInfo
{
    juce::String name;          // Folder name (also the pack's key)
    juce::String displayName;   // From pack.json, or name if absent
    juce::String description;
    juce::String designer;
    bool         hasCoverArt = false;  // Whether cover.png exists in the pack folder
    bool         isReadOnly  = false;   // Embedded factory packs are read-only
    int          presetCount = 0;
};

// Preset library manager. Owned by the AudioProcessor (not the Editor) so
// its lifetime matches the plugin's, not the UI's.
//
// On-disk format: each preset is a single .fxp file containing XML from a
// juce::ValueTree. The tree's root is the APVTS state; a <Metadata> child
// node holds name/type/designer. Favorites live in a separate
// `favorites.index` JSON file at the presets root so favorites work even
// when the preset lives in a read-only pack directory.
class PresetManager : public juce::Timer,
                       public juce::ChangeBroadcaster
{
public:
    PresetManager();
    /** Test/embedding constructor: use `presetsRoot` instead of the
     *  per-user application-data location. */
    explicit PresetManager(juce::File presetsRoot);
    ~PresetManager() override;

    // Create directories, scan the disk, load favorites index.
    void initialize();

    // All presets, grouped by pack. Cheap copy (cached in memory).
    std::map<juce::String, std::vector<PresetInfo>> getAllPresets() const;

    // Returns the File for a preset, or a non-existent File if not found.
    juce::File getPresetFile(const juce::String& presetName,
                             const juce::String& packName) const;

    // Load a preset into the given APVTS. Must be called on the message thread.
    // Returns true on success, false if file missing / parse error.
    //
    // Legacy <SlotB> / <MorphConfig> children in pre-PR1 presets are folded
    // back into the new a_/b_ prefixed APVTS layout by PresetMigration before
    // the state is applied. Idempotent on already-new presets.
    bool loadPreset(juce::AudioProcessorValueTreeState& apvts,
                    const juce::String& presetName,
                    const juce::String& packName);

    // Save APVTS state as a new preset in User/. If overwrite=false and a
    // preset with this name exists, a numeric suffix is appended.
    // Returns the saved preset's name (possibly disambiguated), or empty on failure.
    juce::String savePreset(juce::AudioProcessorValueTreeState& apvts,
                            const juce::String& presetName,
                            const juce::String& type,
                            const juce::String& designer,
                            const juce::String& description,
                            bool overwrite);

    // Delete a user preset (factory/pack presets cannot be deleted).
    bool deletePreset(const juce::String& presetName,
                      const juce::String& packName);

#if DEVELOPER_MODE
    // ── Pack authoring (designer build only) ──────────────────────────
    //
    // All authoring ops refuse PackInfo::isReadOnly packs (embedded
    // factory packs + the on-disk Factory pack). Names are sanitised to
    // safe folder names. Each successful op triggers a rescan + change
    // broadcast so the browser refreshes. Call from the message thread
    // only — these mutate the in-memory packs map that timerCallback
    // also reads.

    bool createPack(const juce::String& packName,
                    const juce::String& description,
                    const juce::String& designer);

    // Renames the pack folder AND overwrites pack.json's displayName to
    // match the trimmed newName. If a caller wants to preserve a custom
    // displayName across a folder rename, follow up with setPackMetadata.
    bool renamePack(const juce::String& oldName, const juce::String& newName);

    bool setPackMetadata(const juce::String& packName,
                         const juce::String& description,
                         const juce::String& designer);

    bool deletePack(const juce::String& packName);

    // Copies the source image (PNG/JPG/GIF) into the pack as-is. PNG
    // alpha, JPG colour fidelity, and GIF animation are preserved.
    // Replaces any existing cover.* in the pack folder.
    bool setPackCover(const juce::String& packName, const juce::File& sourceImage);

    // Like setPackCover but applies a square crop. For static sources
    // (PNG/JPG) the crop is BAKED into the saved PNG. For GIF sources
    // the original file is copied as-is and a cover.crop.json sidecar
    // is written with {scale, offsetX, offsetY} so the render path can
    // apply the crop as a clip+transform mask (preserves animation).
    //
    // scale/offsetX/offsetY use the editor's source-image-pixel
    // coordinate system: scale multiplies source dimensions; offsets
    // position the scaled image relative to the frame's top-left.
    bool setPackCoverWithCrop(const juce::String& packName,
                              const juce::File& sourceImage,
                              float scale, float offsetX, float offsetY);

    // Saves the current APVTS state as <packDir>/<presetName>.fxp.
    // Returns the saved (possibly disambiguated) preset name, empty on failure.
    juce::String savePresetIntoPack(juce::AudioProcessorValueTreeState& apvts,
                                    const juce::String& packName,
                                    const juce::String& presetName,
                                    const juce::String& type,
                                    const juce::String& designer,
                                    const juce::String& description);

    // Zips the pack folder into destZipFile. Returns true on success.
    bool exportPack(const juce::String& packName, const juce::File& destZipFile);

    // Unzips a .kaipack into the User-presets root. Returns the imported
    // pack name on success, or empty string when:
    //   - the archive is missing / malformed
    //   - the pack already exists and overwriteExisting is false
    //   - the pack would shadow a read-only pack (embedded factory) — even
    //     with overwriteExisting=true, isReadOnly is not bypassed
    //   - the pack name is the reserved "Factory" or "User"
    juce::String importPack(const juce::File& sourceZipFile, bool overwriteExisting);
#endif

    // Crop transform stored alongside an animated GIF cover. Empty
    // (valid==false) for non-GIF covers or covers saved without crop.
    // READ side is available in both DEV and ship builds since paint-
    // time code (drawPackCover) needs it to render the crop mask.
    struct CoverCrop
    {
        bool  valid   { false };
        float scale   { 1.0f };
        float offsetX { 0.0f };
        float offsetY { 0.0f };
    };
    CoverCrop getPackCoverCrop(const juce::String& packName) const;

    // Favorites (persisted in favorites.index).
    void setFavorite(const juce::String& presetName,
                     const juce::String& packName,
                     bool isFavorite);
    bool isFavorite(const juce::String& presetName,
                    const juce::String& packName) const;

    // Rescan disk (call after external file changes). Sends a change
    // notification if the preset list actually changed.
    void rescan();

    /** Timer callback (every 2 s) — checks the modification times of each
     *  pack directory and triggers a rescan + change notification when any
     *  diff is detected. Catches presets saved/deleted by another instance
     *  of the plugin without needing a project reload. */
    void timerCallback() override;

    // Packs (including Factory and User, plus any third-party pack dirs).
    std::vector<PackInfo> getAllPacks() const;

    // Cover art file for a pack (returns non-existent File if none present).
    juce::File getPackCoverFile(const juce::String& packName) const;

    // Path accessors.
    juce::File getPresetsRootDirectory() const;
    juce::File getUserPresetsDirectory() const;
    juce::File getFactoryPresetsDirectory() const;

    // Extract the preview parameter values from a preset's APVTS state tree.
    // Missing recipe params default to 0; missing crossover defaults to 120 Hz.
    static PreviewData readPreviewFromState(const juce::ValueTree& state);

private:
    void ensureDirectoryStructure();
    void scanPresetsFromDisk();
    void loadFactoryPacksFromBinaryData();

    void loadFavoritesIndex();
    void saveFavoritesIndex();
    juce::String favoriteKey(const juce::String& presetName,
                             const juce::String& packName) const;

    // Build the Metadata child ValueTree.
    static juce::ValueTree buildMetadataTree(const juce::String& name,
                                             const juce::String& type,
                                             const juce::String& designer,
                                             const juce::String& description);

    // Extract metadata from a preset file, if present.
    static PresetMetadata readMetadataFromFile(const juce::File& file);

    std::map<juce::String, std::vector<PresetInfo>> allPresets;
    std::map<juce::String, PackInfo> packs;  // keyed by folder name
    std::set<juce::String> favorites;        // keys: "packName/presetName"

    /** Non-empty in tests/embedded use: overrides the per-user location. */
    juce::File presetsRootOverride;

    /** Snapshot of last-modified times per pack directory, used by the
     *  filesystem-watcher Timer to detect external changes. */
    std::map<juce::String, juce::Time> packModTimes;
    void refreshPackModTimes();
};

} // namespace kaigen::phantom
