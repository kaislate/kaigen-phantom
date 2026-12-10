// Source/Update/UpdateChecker.h
#pragma once
#include <juce_core/juce_core.h>
#include <functional>
#include <thread>

namespace kaigen::phantom
{

/** Update manifest parsing + background download/verification.

    The plugin polls a small JSON manifest you host over HTTPS:

    {
      "version":  "0.9.1",
      "url":      "https://example.com/KaigenPhantom-0.9.1.vst3",
      "sha256":   "<hex digest of the download>",
      "notes":    "optional release notes",
      "mandatory": false
    }

    Integrity model: the manifest is fetched over HTTPS (the trust anchor),
    and the downloaded binary must match the manifest's SHA-256 exactly. The
    release binaries are also Authenticode-signed with Kaigen's certificate,
    so a future build can pin the signer on top of the hash check.

    No update is installed automatically: the file is staged under the
    per-user data folder and the user replaces the plugin while the DAW is
    closed (a loaded DLL cannot be overwritten on Windows).
*/
class UpdateChecker
{
public:
    struct Manifest
    {
        juce::String version;
        juce::String downloadUrl;
        juce::String sha256;      // lowercase hex
        juce::String notes;
        bool         mandatory { false };

        bool isValid() const noexcept
        {
            return version.isNotEmpty() && downloadUrl.isNotEmpty() && sha256.isNotEmpty();
        }
    };

    enum class Result
    {
        UpdateAvailable,
        UpToDate,
        InvalidManifest,
        NetworkError
    };

    struct CheckOutcome
    {
        Result   result { Result::NetworkError };
        Manifest manifest;
    };

    UpdateChecker();
    ~UpdateChecker();

    /** The running plugin's version (JucePlugin_VersionString, or "0.0.0"
        in targets that don't define it, e.g. tests). */
    static juce::String getCurrentVersion();

    /** Parses and validates a manifest JSON string. Returns an invalid
        Manifest (isValid()==false) on malformed input, missing fields or a
        non-HTTPS download URL. */
    static Manifest parseManifest (const juce::String& json);

    /** Dotted numeric comparison ("0.9.10" > "0.9.9", "1.0" == "1.0.0").
        Returns <0, 0 or >0. Pre-release suffixes after '-' are ignored. */
    static int compareVersions (const juce::String& a, const juce::String& b);

    static bool isNewerThanCurrent (const Manifest& m);

    /** Lowercase hex SHA-256 of a file; empty when unreadable. */
    static juce::String sha256OfFile (const juce::File& file);

    /** Manifest URL baked in at build time (KAIGEN_UPDATE_MANIFEST_URL),
        overridable with the KAIGEN_UPDATE_MANIFEST_URL environment variable.
        Empty means update checking is not configured. */
    static juce::String getManifestUrl();

    /** Hex SHA-1 thumbprint of the certificate allowed to sign update
        manifests (KAIGEN_UPDATE_SIGNER_THUMBPRINT). Empty = no pinning. */
    static juce::String getPinnedSignerThumbprint();

    /** Verifies an opaque CMS/PKCS#7 signature and extracts the signed
        content into `contentOut`.

        The signer certificate must match `pinnedSha1Thumbprint` (hex) and
        the signature itself must verify. Deliberately does NOT require the
        certificate to be trusted by the OS chain: the pin is the trust
        anchor, which is what makes self-signed certificates usable here.
        Returns false on unsupported platforms. */
    static bool verifyCmsSignature (const juce::MemoryBlock& signature,
                                    const juce::String& pinnedSha1Thumbprint,
                                    juce::MemoryBlock& contentOut);

    /** Where verified updates are staged:
        <user app data>/Kaigen/KaigenPhantom/Updates */
    static juce::File getUpdateStagingDir();

    /** Fetches + parses the manifest on a worker thread. `onFinished` is
        called on the message thread. */
    void checkForUpdate (const juce::URL& manifestUrl,
                         std::function<void (CheckOutcome)> onFinished);

    /** Like checkForUpdate, but fetches `<manifestUrl>.sig` (a detached
        opaque CMS signature of the manifest), verifies it against
        `pinnedSha1Thumbprint`, and parses the manifest from the VERIFIED
        content. Use this whenever a pin is configured. */
    void checkForUpdateSigned (const juce::URL& manifestUrl,
                               const juce::String& pinnedSha1Thumbprint,
                               std::function<void (CheckOutcome)> onFinished);

    /** Downloads `m.downloadUrl` into `destDir`, verifies the SHA-256 and
        calls back (message thread) with the file, or an empty File on any
        failure (network, write, hash mismatch). */
    void downloadUpdate (const Manifest& m, const juce::File& destDir,
                         std::function<void (juce::File)> onFinished);

private:
    // Worker pool: its destructor joins running jobs, so the checker can be
    // destroyed safely while a check/download is in flight.
    juce::ThreadPool pool { 1 };

    JUCE_DECLARE_NON_COPYABLE (UpdateChecker)
};

} // namespace kaigen::phantom
