// Source/Update/UpdateChecker.cpp
#include "UpdateChecker.h"
#include <juce_events/juce_events.h>
#include <juce_cryptography/juce_cryptography.h>

namespace kaigen::phantom
{

UpdateChecker::UpdateChecker() = default;

UpdateChecker::~UpdateChecker()
{
    // juce::ThreadPool's destructor waits for running jobs, so captures of
    // `this` inside them stay valid until they finish.
    pool.removeAllJobs (true, 5000);
}

juce::String UpdateChecker::getCurrentVersion()
{
   #if defined(JucePlugin_VersionString)
    return JucePlugin_VersionString;
   #else
    return "0.0.0";
   #endif
}

juce::String UpdateChecker::getManifestUrl()
{
    const auto fromEnv = juce::SystemStats::getEnvironmentVariable (
        "KAIGEN_UPDATE_MANIFEST_URL", {});
    if (fromEnv.isNotEmpty())
        return fromEnv;

   #if defined(KAIGEN_UPDATE_MANIFEST_URL)
    return KAIGEN_UPDATE_MANIFEST_URL;
   #else
    return {};
   #endif
}

juce::File UpdateChecker::getUpdateStagingDir()
{
    return juce::File::getSpecialLocation (juce::File::userApplicationDataDirectory)
               .getChildFile ("Kaigen")
               .getChildFile ("KaigenPhantom")
               .getChildFile ("Updates");
}

int UpdateChecker::compareVersions (const juce::String& a, const juce::String& b)
{
    auto parts = [] (const juce::String& v)
    {
        juce::StringArray out;
        out.addTokens (v.trim().upToFirstOccurrenceOf ("-", false, false), ".", "");
        return out;
    };

    const auto pa = parts (a);
    const auto pb = parts (b);
    const int n = juce::jmax (pa.size(), pb.size());

    for (int i = 0; i < n; ++i)
    {
        const int va = i < pa.size() ? pa[i].getIntValue() : 0;
        const int vb = i < pb.size() ? pb[i].getIntValue() : 0;
        if (va != vb)
            return va < vb ? -1 : 1;
    }
    return 0;
}

UpdateChecker::Manifest UpdateChecker::parseManifest (const juce::String& json)
{
    Manifest m;

    const auto parsed = juce::JSON::parse (json);
    auto* obj = parsed.getDynamicObject();
    if (obj == nullptr) return {};

    m.version     = obj->getProperty ("version").toString().trim();
    m.downloadUrl = obj->getProperty ("url").toString().trim();
    m.sha256      = obj->getProperty ("sha256").toString().trim().toLowerCase();
    m.notes       = obj->getProperty ("notes").toString().trim();
    m.mandatory   = (bool) obj->getProperty ("mandatory");

    if (! m.isValid()) return {};

    // Manifest fields are attacker-controlled if the server is ever
    // compromised; refuse plaintext downloads.
    if (! m.downloadUrl.startsWithIgnoreCase ("https://")) return {};
    if (m.sha256.length() != 64) return {};

    return m;
}

bool UpdateChecker::isNewerThanCurrent (const Manifest& m)
{
    return compareVersions (m.version, getCurrentVersion()) > 0;
}

juce::String UpdateChecker::sha256OfFile (const juce::File& file)
{
    juce::MemoryBlock mb;
    if (! file.loadFileAsData (mb) || mb.getSize() == 0)
        return {};
    return juce::SHA256 (mb.getData(), mb.getSize()).toHexString().toLowerCase();
}

void UpdateChecker::checkForUpdate (const juce::URL& manifestUrl,
                                    std::function<void (CheckOutcome)> onFinished)
{
    pool.addJob ([manifestUrl, onFinished = std::move (onFinished)]
    {
        CheckOutcome outcome;

        const bool secure = manifestUrl.getScheme() == "https"
                         || manifestUrl.getDomain() == "localhost"
                         || manifestUrl.getDomain() == "127.0.0.1";

        if (! secure)
        {
            outcome.result = Result::InvalidManifest;
        }
        else
        {
            const auto options =
                juce::URL::InputStreamOptions (juce::URL::ParameterHandling::inAddress)
                    .withConnectionTimeoutMs (5000)
                    .withExtraHeaders ("Accept: application/json\r\n");

            std::unique_ptr<juce::InputStream> in (manifestUrl.createInputStream (options));
            if (in == nullptr)
            {
                outcome.result = Result::NetworkError;
            }
            else
            {
                outcome.manifest = parseManifest (in->readEntireStreamAsString());
                outcome.result = ! outcome.manifest.isValid() ? Result::InvalidManifest
                               : isNewerThanCurrent (outcome.manifest) ? Result::UpdateAvailable
                               : Result::UpToDate;
            }
        }

        juce::MessageManager::callAsync ([onFinished, outcome]
        {
            if (onFinished) onFinished (outcome);
        });
    });
}

void UpdateChecker::downloadUpdate (const Manifest& m,
                                    const juce::File& destDir,
                                    std::function<void (juce::File)> onFinished)
{
    pool.addJob ([m, destDir, onFinished = std::move (onFinished)]
    {
        juce::File result;

        if (m.isValid() && destDir.createDirectory().wasOk())
        {
            const juce::URL url (m.downloadUrl);
            const auto options =
                juce::URL::InputStreamOptions (juce::URL::ParameterHandling::inAddress)
                    .withConnectionTimeoutMs (10000);

            std::unique_ptr<juce::InputStream> in (url.createInputStream (options));
            if (in != nullptr)
            {
                auto fileName = m.downloadUrl.fromLastOccurrenceOf ("/", false, false);
                if (fileName.isEmpty())
                    fileName = "KaigenPhantom-" + m.version + ".vst3";

                const auto dest = destDir.getChildFile (fileName);
                juce::TemporaryFile temp (dest);

                bool ok = false;
                {
                    juce::FileOutputStream out (temp.getFile());
                    if (out.openedOk())
                    {
                        out.writeFromInputStream (*in, -1);
                        out.flush();
                        ok = out.getStatus().wasOk();
                    }
                }

                // Only a byte-exact match may be staged: a partial or
                // tampered download must never look installable.
                if (ok && sha256OfFile (temp.getFile()) == m.sha256)
                    if (temp.overwriteTargetFileWithTemporary())
                        result = dest;
            }
        }

        juce::MessageManager::callAsync ([onFinished, result]
        {
            if (onFinished) onFinished (result);
        });
    });
}

} // namespace kaigen::phantom
