#include <catch2/catch_test_macros.hpp>
#include "../Source/Pack/PackArchive.h"

using namespace kaigen::phantom;

namespace
{
    // Build a temporary pack folder with pack.json + one .fxp + cover.png.
    juce::File makeFixturePack(const juce::File& parent)
    {
        auto packDir = parent.getChildFile("FixturePack");
        packDir.deleteRecursively();
        packDir.createDirectory();

        packDir.getChildFile("pack.json").replaceWithText(
            R"({"name":"FixturePack","description":"d","designer":"me"})");
        packDir.getChildFile("Preset One.fxp").replaceWithText(
            "<KaigenPhantomState/>");
        packDir.getChildFile("cover.png").replaceWithData(
            "\x89PNG\r\n\x1a\n", 8);
        return packDir;
    }
}

TEST_CASE("PackArchive: exportPack writes a valid .kaipack containing the pack folder", "[pack-archive]")
{
    auto tmp = juce::File::createTempFile("kaipack-test");
    tmp.deleteFile();
    tmp.createDirectory();

    const auto packDir = makeFixturePack(tmp);
    const auto destZip = tmp.getChildFile("FixturePack.kaipack");

    REQUIRE(PackArchive::exportPack(packDir, destZip));
    REQUIRE(destZip.existsAsFile());
    REQUIRE(destZip.getSize() > 0);
    CHECK(PackArchive::peekPackName(destZip) == "FixturePack");

    tmp.deleteRecursively();
}

TEST_CASE("PackArchive: roundtrip preserves files and metadata", "[pack-archive]")
{
    auto tmp = juce::File::createTempFile("kaipack-rt");
    tmp.deleteFile();
    tmp.createDirectory();

    const auto packDir = makeFixturePack(tmp);
    const auto destZip = tmp.getChildFile("Roundtrip.kaipack");
    REQUIRE(PackArchive::exportPack(packDir, destZip));

    // Import into a fresh sibling folder.
    auto importRoot = tmp.getChildFile("imported");
    importRoot.createDirectory();
    const auto packName = PackArchive::importPack(destZip, importRoot, /*overwrite*/ true);
    REQUIRE(packName == "FixturePack");

    const auto extracted = importRoot.getChildFile("FixturePack");
    CHECK(extracted.getChildFile("pack.json").existsAsFile());
    CHECK(extracted.getChildFile("Preset One.fxp").existsAsFile());
    CHECK(extracted.getChildFile("cover.png").existsAsFile());

    tmp.deleteRecursively();
}

TEST_CASE("PackArchive: importPack refuses to overwrite when flag is false", "[pack-archive]")
{
    auto tmp = juce::File::createTempFile("kaipack-noov");
    tmp.deleteFile();
    tmp.createDirectory();

    const auto packDir = makeFixturePack(tmp);
    const auto destZip = tmp.getChildFile("Pack.kaipack");
    REQUIRE(PackArchive::exportPack(packDir, destZip));

    auto importRoot = tmp.getChildFile("imported");
    importRoot.createDirectory();
    REQUIRE(PackArchive::importPack(destZip, importRoot, /*overwrite*/ true) == "FixturePack");
    // Second import with overwrite=false must fail.
    CHECK(PackArchive::importPack(destZip, importRoot, /*overwrite*/ false).isEmpty());

    tmp.deleteRecursively();
}

TEST_CASE("PackArchive: malformed archive returns empty pack name", "[pack-archive]")
{
    auto tmp = juce::File::createTempFile("kaipack-bad");
    tmp.deleteFile();
    tmp.replaceWithText("not a zip");

    CHECK(PackArchive::peekPackName(tmp).isEmpty());
    CHECK(PackArchive::importPack(tmp, tmp.getParentDirectory(), true).isEmpty());

    tmp.deleteFile();
}

TEST_CASE("PackArchive: peekPackName skips __MACOSX entries", "[pack-archive]")
{
    auto tmp = juce::File::createTempFile("kaipack-macosx");
    tmp.deleteFile();
    tmp.createDirectory();

    // Build a zip whose first entry is __MACOSX metadata, second is the
    // real pack folder. peekPackName must return "RealPack", not "__MACOSX".
    auto metaSrc = tmp.getChildFile("metadata_blob");
    metaSrc.replaceWithText("macos resource fork");
    auto realSrc = tmp.getChildFile("pack.json");
    realSrc.replaceWithText(R"({"name":"RealPack"})");

    juce::ZipFile::Builder builder;
    builder.addFile(metaSrc, 9, "__MACOSX/somefile");
    builder.addFile(realSrc, 9, "RealPack/pack.json");

    const auto destZip = tmp.getChildFile("MixedTopLevel.kaipack");
    {
        juce::FileOutputStream out(destZip);
        REQUIRE(out.openedOk());
        REQUIRE(builder.writeToStream(out, nullptr));
    }

    CHECK(PackArchive::peekPackName(destZip) == "RealPack");

    tmp.deleteRecursively();
}

// ── Hardening tests ─────────────────────────────────────────────────────

namespace
{
    juce::File writeZip (const juce::File& parent,
                         const juce::String& archiveName,
                         const std::vector<std::pair<juce::String, juce::String>>& entries)
    {
        auto src = parent.getChildFile ("zip-src-" + juce::Uuid().toString());
        src.createDirectory();

        juce::ZipFile::Builder builder;
        int i = 0;
        for (const auto& [entryName, content] : entries)
        {
            auto f = src.getChildFile ("f" + juce::String (i++));
            f.replaceWithText (content);
            builder.addFile (f, 9, entryName);
        }

        auto dest = parent.getChildFile (archiveName);
        dest.deleteFile();
        juce::FileOutputStream out (dest);
        REQUIRE (out.openedOk());
        REQUIRE (builder.writeToStream (out, nullptr));
        return dest;
    }
}

TEST_CASE("PackArchive: isValidPackName rejects unsafe folder names", "[pack-archive]")
{
    CHECK (PackArchive::isValidPackName ("Good Pack (2026)"));
    CHECK (PackArchive::isValidPackName ("packs_v2"));

    CHECK_FALSE (PackArchive::isValidPackName (""));
    CHECK_FALSE (PackArchive::isValidPackName ("."));
    CHECK_FALSE (PackArchive::isValidPackName (".."));
    CHECK_FALSE (PackArchive::isValidPackName ("a/b"));
    CHECK_FALSE (PackArchive::isValidPackName ("a\\b"));
    CHECK_FALSE (PackArchive::isValidPackName ("C:evil"));
    CHECK_FALSE (PackArchive::isValidPackName ("CON"));
    CHECK_FALSE (PackArchive::isValidPackName ("trailing."));
    CHECK_FALSE (PackArchive::isValidPackName (" leading"));
}

TEST_CASE("PackArchive: path traversal entries are rejected", "[pack-archive]")
{
    auto tmp = juce::File::createTempFile("kaipack-traversal");
    tmp.deleteFile();
    tmp.createDirectory();

    for (const auto& hostile : { "../Evil/pack.json",
                                 "Evil/../../escape.fxp",
                                 "/Absolute/pack.json",
                                 "Evil\\..\\..\\win.fxp" })
    {
        const auto zip = writeZip (tmp, "hostile.kaipack", { { hostile, "<x/>" } });
        INFO ("entry: " << hostile);
        CHECK (PackArchive::peekPackName (zip).isEmpty());

        auto importRoot = tmp.getChildFile ("imported");
        importRoot.createDirectory();
        CHECK (PackArchive::importPack (zip, importRoot, true).isEmpty());
        CHECK (importRoot.getNumberOfChildFiles (juce::File::findFilesAndDirectories) == 0);
    }

    tmp.deleteRecursively();
}

TEST_CASE("PackArchive: import extracts only the pack's own entries", "[pack-archive]")
{
    auto tmp = juce::File::createTempFile("kaipack-mixed");
    tmp.deleteFile();
    tmp.createDirectory();

    const auto zip = writeZip (tmp, "mixed.kaipack", {
        { "GoodPack/pack.json", "{}" },
        { "GoodPack/One.fxp",   "<x/>" },
        { "OtherPack/evil.fxp", "<x/>" },
        { "stray-root-file",    "junk" },
    });

    auto importRoot = tmp.getChildFile ("imported");
    importRoot.createDirectory();

    CHECK (PackArchive::importPack (zip, importRoot, true) == "GoodPack");
    CHECK (importRoot.getChildFile ("GoodPack/pack.json").existsAsFile());
    CHECK (importRoot.getChildFile ("GoodPack/One.fxp").existsAsFile());
    CHECK_FALSE (importRoot.getChildFile ("OtherPack").exists());
    CHECK_FALSE (importRoot.getChildFile ("stray-root-file").existsAsFile());

    tmp.deleteRecursively();
}

TEST_CASE("PackArchive: entry and size budgets are enforced", "[pack-archive]")
{
    auto tmp = juce::File::createTempFile("kaipack-limits");
    tmp.deleteFile();
    tmp.createDirectory();

    const auto zip = writeZip (tmp, "budget.kaipack", {
        { "BudgetPack/pack.json", "{}" },
        { "BudgetPack/One.fxp",   "0123456789" },
    });

    auto importRoot = tmp.getChildFile ("imported");
    importRoot.createDirectory();

    PackArchive::Limits entryLimit;
    entryLimit.maxEntries = 1;
    CHECK (PackArchive::importPack (zip, importRoot, true, entryLimit).isEmpty());

    PackArchive::Limits byteLimit;
    byteLimit.maxTotalBytes = 4;
    CHECK (PackArchive::importPack (zip, importRoot, true, byteLimit).isEmpty());

    // Nothing was extracted by the rejected attempts.
    CHECK_FALSE (importRoot.getChildFile ("BudgetPack").exists());

    tmp.deleteRecursively();
}

TEST_CASE("PackArchive: failed import leaves the existing pack untouched", "[pack-archive]")
{
    auto tmp = juce::File::createTempFile("kaipack-rollback");
    tmp.deleteFile();
    tmp.createDirectory();

    auto importRoot = tmp.getChildFile ("imported");
    importRoot.createDirectory();
    auto existing = importRoot.getChildFile ("KeepPack");
    existing.createDirectory();
    existing.getChildFile ("precious.fxp").replaceWithText ("<keep/>");

    const auto goodZip = writeZip (tmp, "keep.kaipack", { { "KeepPack/pack.json", "{}" } });
    REQUIRE (PackArchive::importPack (goodZip, importRoot, true) == "KeepPack");
    CHECK (existing.getChildFile ("pack.json").existsAsFile());

    // Add a file that only exists in the current pack, then try to replace
    // the pack with a malformed archive (overwrite=true).
    existing.getChildFile ("precious.fxp").replaceWithText ("<keep/>");

    const auto badZip = tmp.getChildFile ("bad.kaipack");
    badZip.replaceWithText ("not a zip");
    CHECK (PackArchive::importPack (badZip, importRoot, true).isEmpty());
    CHECK (existing.getChildFile ("pack.json").existsAsFile());
    CHECK (existing.getChildFile ("precious.fxp").existsAsFile());

    tmp.deleteRecursively();
}

TEST_CASE("PackArchive: exportPack never archives its own output", "[pack-archive]")
{
    auto tmp = juce::File::createTempFile("kaipack-self");
    tmp.deleteFile();
    tmp.createDirectory();

    const auto packDir = makeFixturePack (tmp);
    const auto destZip = packDir.getChildFile ("self.kaipack");
    REQUIRE (PackArchive::exportPack (packDir, destZip));

    auto importRoot = tmp.getChildFile ("imported");
    importRoot.createDirectory();
    REQUIRE (PackArchive::importPack (destZip, importRoot, true) == "FixturePack");
    CHECK_FALSE (importRoot.getChildFile ("FixturePack/self.kaipack").existsAsFile());

    tmp.deleteRecursively();
}
