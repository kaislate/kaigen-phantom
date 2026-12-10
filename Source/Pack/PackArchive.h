#pragma once
#include <juce_core/juce_core.h>

namespace kaigen::phantom
{

// PackArchive — small wrapper around juce::ZipFile / ZipFile::Builder for
// reading and writing .kaipack archives. A .kaipack is a renamed ZIP whose
// top-level entry is a single folder named after the pack:
//   <pack-name>/pack.json
//   <pack-name>/cover.png        (optional)
//   <pack-name>/*.fxp
//
// Imports are treated as untrusted input: pack names are validated, entries
// are path-checked (no absolute paths, drive letters, backslashes or ".."),
// only the pack's own entries are extracted, size/entry budgets apply, and
// extraction is staged so a corrupt archive can never destroy an existing
// pack.
class PackArchive
{
public:
    /** Entry-count and uncompressed-size budgets for an import. */
    struct Limits
    {
        int          maxEntries    { 4096 };
        juce::int64  maxTotalBytes { 512LL * 1024 * 1024 };   // 512 MB
    };

    // Zip every file inside packDir into destZipFile. The archive entries
    // are stored with paths relative to packDir.getParentDirectory() so the
    // pack-name folder is preserved inside the zip. destZipFile itself is
    // never added, even when it lives inside packDir.
    // Returns true on success; false if packDir is missing or write fails.
    static bool exportPack(const juce::File& packDir, const juce::File& destZipFile);

    // A pack folder name that is safe to use as a single directory name:
    // non-empty, not "."/"..", no separators, drive colons, control chars,
    // trailing dots/spaces, or reserved Windows device names.
    static bool isValidPackName(const juce::String& name);

    // Inspect a .kaipack: return the pack-folder name (the first path
    // segment of any real entry), or an empty string if the archive is
    // empty, malformed, over budget, or contains unsafe paths.
    static juce::String peekPackName(const juce::File& sourceZipFile);

    // Unzip a .kaipack into destRoot. The pack-name folder from inside the
    // archive becomes a sibling subdirectory of destRoot; entries outside
    // that folder are ignored. overwriteExisting=true replaces any prior
    // <destRoot>/<packName>/ only after the new pack has extracted
    // successfully. Returns the pack name on success, empty string on
    // failure (nothing is modified in that case).
    //
    // Two overloads instead of a defaulted `Limits{}` argument: Clang
    // rejects default member initializers of a nested struct used as a
    // default argument inside the enclosing class definition.
    static juce::String importPack(const juce::File& sourceZipFile,
                                   const juce::File& destRoot,
                                   bool overwriteExisting);

    static juce::String importPack(const juce::File& sourceZipFile,
                                   const juce::File& destRoot,
                                   bool overwriteExisting,
                                   const Limits& limits);
};

} // namespace kaigen::phantom
