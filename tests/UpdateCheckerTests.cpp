#include <catch2/catch_test_macros.hpp>
#include "Update/UpdateChecker.h"

using namespace kaigen::phantom;

TEST_CASE("UpdateChecker: compareVersions", "[update]")
{
    CHECK (UpdateChecker::compareVersions ("0.9.0", "0.9.0") == 0);
    CHECK (UpdateChecker::compareVersions ("0.9.10", "0.9.9") > 0);
    CHECK (UpdateChecker::compareVersions ("0.9.9", "0.9.10") < 0);
    CHECK (UpdateChecker::compareVersions ("1.0", "1.0.0") == 0);
    CHECK (UpdateChecker::compareVersions ("1.0.1", "1.1") < 0);
    CHECK (UpdateChecker::compareVersions ("0.9.0-rc1", "0.9.0") == 0);
}

TEST_CASE("UpdateChecker: parseManifest accepts a valid manifest", "[update]")
{
    auto m = UpdateChecker::parseManifest (R"({
        "version": "0.9.1",
        "url": "https://example.com/KaigenPhantom-0.9.1.vst3",
        "sha256": "aaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaa",
        "notes": "bug fixes",
        "mandatory": true
    })");

    REQUIRE (m.isValid());
    CHECK (m.version == "0.9.1");
    CHECK (m.notes == "bug fixes");
    CHECK (m.mandatory);
}

TEST_CASE("UpdateChecker: parseManifest rejects bad input", "[update]")
{
    CHECK_FALSE (UpdateChecker::parseManifest ("").isValid());
    CHECK_FALSE (UpdateChecker::parseManifest ("not json").isValid());

    // Missing / short hash.
    CHECK_FALSE (UpdateChecker::parseManifest (
        R"({"version":"1.0","url":"https://x/y","sha256":"short"})").isValid());

    // Plaintext download URL is refused even if the rest is well-formed.
    CHECK_FALSE (UpdateChecker::parseManifest (
        R"({"version":"1.0","url":"http://insecure/y","sha256":"aaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaa"})").isValid());
}

TEST_CASE("UpdateChecker: sha256OfFile", "[update]")
{
    auto tmp = juce::File::createTempFile ("sha256");
    tmp.replaceWithText ("abc");

    CHECK (UpdateChecker::sha256OfFile (tmp)
           == "ba7816bf8f01cfea414140de5dae2223b00361a396177a9cb410ff61f20015ad");

    tmp.deleteFile();
    CHECK (UpdateChecker::sha256OfFile (tmp).isEmpty());
}
