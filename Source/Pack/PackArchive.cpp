#include "PackArchive.h"

namespace kaigen::phantom
{

namespace
{
    // RAII cleanup for a staging directory: any early return removes it.
    struct TempDirCleanup
    {
        juce::File dir;
        ~TempDirCleanup()
        {
            if (dir != juce::File())
                dir.deleteRecursively();
        }
    };

    // An entry path is safe when it is relative, uses zip-standard forward
    // slashes, has no drive/stream colon, and contains no ".." segment.
    // Anything else is treated as a hostile archive, not just skipped.
    bool isSafeEntryPath (const juce::String& path)
    {
        if (path.isEmpty()) return false;
        if (path.startsWithChar ('/') || path.startsWithChar ('\\')) return false;
        if (path.length() >= 2 && path[1] == ':') return false;
        if (path.containsChar ('\\')) return false;
        if (path.containsChar (':')) return false;

        for (const auto& seg : juce::StringArray::fromTokens (path, "/", ""))
            if (seg == "..") return false;

        return true;
    }

    struct ScanResult
    {
        bool         valid { false };
        juce::String packName;
        int          entryCount { 0 };
        juce::int64  totalBytes { 0 };
    };

    ScanResult scanArchive (juce::ZipFile& zip, const PackArchive::Limits& limits)
    {
        ScanResult scan;

        for (int i = 0; i < zip.getNumEntries(); ++i)
        {
            const auto* entry = zip.getEntry (i);
            if (entry == nullptr) return scan;          // malformed directory

            const auto& path = entry->filename;
            if (! isSafeEntryPath (path)) return scan;  // hostile path

            ++scan.entryCount;
            if (entry->uncompressedSize < 0) return scan;
            scan.totalBytes += entry->uncompressedSize;

            if (scan.entryCount > limits.maxEntries
                || scan.totalBytes > limits.maxTotalBytes)
                return scan;

            // The pack is the first real top-level folder. Root-level files
            // and macOS resource-fork folders don't define a pack.
            if (scan.packName.isEmpty())
            {
                const int firstSlash = path.indexOfChar ('/');
                if (firstSlash > 0)
                {
                    const auto firstSegment = path.substring (0, firstSlash);
                    if (! firstSegment.startsWith ("__")
                        && PackArchive::isValidPackName (firstSegment))
                        scan.packName = firstSegment;
                }
            }
        }

        scan.valid = scan.packName.isNotEmpty();
        return scan;
    }
}

bool PackArchive::isValidPackName (const juce::String& name)
{
    if (name.isEmpty() || name != name.trim()) return false;
    if (name == "." || name == "..") return false;
    if (name.containsAnyOf ("/\\:<>\"|?*")) return false;
    if (name.endsWithChar ('.') || name.endsWithChar (' ')) return false;

    for (const auto c : name)
        if (c < 32) return false;

    static const char* const reserved[] = {
        "CON", "PRN", "AUX", "NUL",
        "COM1", "COM2", "COM3", "COM4", "COM5", "COM6", "COM7", "COM8", "COM9",
        "LPT1", "LPT2", "LPT3", "LPT4", "LPT5", "LPT6", "LPT7", "LPT8", "LPT9"
    };
    const auto stem = name.upToFirstOccurrenceOf (".", false, false).toUpperCase();
    for (const auto* r : reserved)
        if (stem == r) return false;

    return true;
}

bool PackArchive::exportPack (const juce::File& packDir, const juce::File& destZipFile)
{
    if (! packDir.isDirectory()) return false;

    juce::ZipFile::Builder builder;

    // Find every regular file under packDir recursively.
    juce::Array<juce::File> files;
    packDir.findChildFiles (files, juce::File::findFiles, /*recursive*/ true);

    for (const auto& f : files)
    {
        // Never archive the destination zip into itself when it lives inside
        // the pack folder.
        if (f == destZipFile) continue;

        // Store path relative to packDir's parent so the archive contains
        // <pack-name>/<rel-path> entries.
        const auto rel = f.getRelativePathFrom (packDir.getParentDirectory());
        // JUCE's ZipFile uses forward slashes regardless of host OS.
        const auto normalized = rel.replaceCharacter ('\\', '/');
        builder.addFile (f, /*compression*/ 9, normalized);
    }

    if (! destZipFile.getParentDirectory().createDirectory().wasOk())
        return false;

    destZipFile.deleteFile();
    juce::FileOutputStream out (destZipFile);
    if (! out.openedOk()) return false;

    return builder.writeToStream (out, nullptr);
}

juce::String PackArchive::peekPackName (const juce::File& sourceZipFile)
{
    if (! sourceZipFile.existsAsFile()) return {};

    juce::ZipFile zip (sourceZipFile);
    if (zip.getNumEntries() == 0) return {};

    return scanArchive (zip, Limits{}).packName;
}

juce::String PackArchive::importPack (const juce::File& sourceZipFile,
                                      const juce::File& destRoot,
                                      bool overwriteExisting)
{
    return importPack (sourceZipFile, destRoot, overwriteExisting, Limits{});
}

juce::String PackArchive::importPack (const juce::File& sourceZipFile,
                                      const juce::File& destRoot,
                                      bool overwriteExisting,
                                      const Limits& limits)
{
    if (! sourceZipFile.existsAsFile()) return {};
    if (! destRoot.isDirectory() && ! destRoot.createDirectory().wasOk()) return {};

    juce::ZipFile zip (sourceZipFile);

    const auto scan = scanArchive (zip, limits);
    if (! scan.valid) return {};

    const auto packName = scan.packName;
    const auto target   = destRoot.getChildFile (packName);
    if (target.exists() && ! overwriteExisting) return {};

    // Extract into a private staging folder first: a corrupt or hostile
    // archive must never be able to destroy the pack it would replace.
    const auto staging = destRoot.getChildFile (".kaipack-staging-" + juce::Uuid().toString());
    if (! staging.createDirectory().wasOk()) return {};

    TempDirCleanup cleanup { staging };

    juce::int64 remainingBytes = limits.maxTotalBytes;
    int extractedFiles = 0;

    for (int i = 0; i < zip.getNumEntries(); ++i)
    {
        const auto* entry = zip.getEntry (i);
        if (entry == nullptr) return {};

        const auto& path = entry->filename;

        // Only extract the chosen pack's entries. Sibling top-level folders
        // in a mixed archive are ignored (never planted into destRoot).
        const auto prefix = packName + "/";
        if (! path.startsWith (prefix)) continue;

        // Directory entry (or the pack folder itself) has no payload.
        if (path.endsWithChar ('/')) continue;

        // Normalise the relative path, dropping empty and "." segments.
        juce::StringArray parts;
        for (const auto& seg : juce::StringArray::fromTokens (path.substring (prefix.length()), "/", ""))
            if (seg.isNotEmpty() && seg != ".")
                parts.add (seg);

        if (parts.isEmpty()) continue;

        auto outFile = staging;
        for (const auto& p : parts)
            outFile = outFile.getChildFile (p);

        // Defense in depth: the normalised path must stay inside staging.
        if (! outFile.isAChildOf (staging)) return {};

        if (! outFile.getParentDirectory().createDirectory().wasOk()) return {};

        juce::FileOutputStream out (outFile);
        if (! out.openedOk()) return {};

        std::unique_ptr<juce::InputStream> in (zip.createStreamForEntry (i));
        if (in == nullptr) return {};

        // Never trust the directory's size field: cap real bytes written.
        const auto written = out.writeFromInputStream (*in, remainingBytes + 1);
        if (written > remainingBytes) return {};
        remainingBytes -= written;

        out.flush();
        if (out.getStatus().failed()) return {};

        ++extractedFiles;
    }

    if (extractedFiles == 0) return {};

    // Swap the staged pack into place. With overwrite enabled the old pack is
    // renamed aside first and restored if the swap fails.
    juce::File backup;
    if (target.exists())
    {
        backup = destRoot.getChildFile ("." + packName + ".backup-" + juce::Uuid().toString());
        if (! target.moveFileTo (backup)) return {};
    }

    if (! staging.moveFileTo (target))
    {
        if (backup != juce::File())
            backup.moveFileTo (target);   // best-effort restore
        return {};
    }

    if (backup != juce::File())
        backup.deleteRecursively();

    cleanup.dir = juce::File();   // the staging folder has been renamed; nothing to clean
    return packName;
}

} // namespace kaigen::phantom
