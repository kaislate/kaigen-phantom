// Source/Update/UpdateChecker.cpp
#include "UpdateChecker.h"
#include <juce_events/juce_events.h>
#include <juce_cryptography/juce_cryptography.h>
#include <cstring>

#if JUCE_WINDOWS
 #include <windows.h>
 #include <wincrypt.h>
 #pragma comment(lib, "crypt32.lib")
#endif

namespace kaigen::phantom
{

namespace
{
    bool isSecureUrl (const juce::URL& url)
    {
        return url.getScheme() == "https"
            || url.getDomain() == "localhost"
            || url.getDomain() == "127.0.0.1";
    }

    std::unique_ptr<juce::InputStream> openUrlStream (const juce::URL& url, int timeoutMs)
    {
        const auto options =
            juce::URL::InputStreamOptions (juce::URL::ParameterHandling::inAddress)
                .withConnectionTimeoutMs (timeoutMs);
        return std::unique_ptr<juce::InputStream> (url.createInputStream (options));
    }

    UpdateChecker::CheckOutcome outcomeForManifest (const juce::String& json)
    {
        UpdateChecker::CheckOutcome o;
        o.manifest = UpdateChecker::parseManifest (json);
        o.result = ! o.manifest.isValid()        ? UpdateChecker::Result::InvalidManifest
                 : UpdateChecker::isNewerThanCurrent (o.manifest) ? UpdateChecker::Result::UpdateAvailable
                 : UpdateChecker::Result::UpToDate;
        return o;
    }

    void postOutcome (std::function<void (UpdateChecker::CheckOutcome)> cb,
                      UpdateChecker::CheckOutcome outcome)
    {
        juce::MessageManager::callAsync ([cb = std::move (cb), outcome]
        {
            if (cb) cb (outcome);
        });
    }
}

UpdateChecker::UpdateChecker() = default;

UpdateChecker::~UpdateChecker()
{
    // Cancels queued jobs; running ones are joined by the ThreadPool
    // destructor. Jobs never capture `this`, so this is safe either way.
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

juce::String UpdateChecker::getPinnedSignerThumbprint()
{
    const auto fromEnv = juce::SystemStats::getEnvironmentVariable (
        "KAIGEN_UPDATE_SIGNER_THUMBPRINT", {});
    if (fromEnv.isNotEmpty())
        return fromEnv.trim();

   #if defined(KAIGEN_UPDATE_SIGNER_THUMBPRINT)
    return KAIGEN_UPDATE_SIGNER_THUMBPRINT;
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

bool UpdateChecker::verifyCmsSignature (const juce::MemoryBlock& signature,
                                        const juce::String& pinnedSha1Thumbprint,
                                        juce::MemoryBlock& contentOut)
{
   #if JUCE_WINDOWS
    if (signature.getSize() == 0 || pinnedSha1Thumbprint.isEmpty())
        return false;

    CRYPT_DATA_BLOB blob { (DWORD) signature.getSize(),
                           const_cast<BYTE*> (static_cast<const BYTE*> (signature.getData())) };

    DWORD encodingType = 0, msgType = 0, formatType = 0;
    HCERTSTORE store = nullptr;
    HCRYPTMSG  msg   = nullptr;

    if (! CryptQueryObject (CERT_QUERY_OBJECT_BLOB, &blob,
                            CERT_QUERY_CONTENT_FLAG_PKCS7_SIGNED,
                            CERT_QUERY_FORMAT_FLAG_BINARY, 0,
                            &encodingType, &msgType, &formatType,
                            &store, &msg, nullptr))
        return false;

    struct Guards
    {
        HCERTSTORE store;
        HCRYPTMSG  msg;
        PCCERT_CONTEXT cert { nullptr };
        ~Guards()
        {
            if (cert != nullptr)  CertFreeCertificateContext (cert);
            if (msg != nullptr)   CryptMsgClose (msg);
            if (store != nullptr) CertCloseStore (store, 0);
        }
    } guards { store, msg };

    // Signer identity recorded in the message.
    DWORD signerSize = 0;
    if (! CryptMsgGetParam (msg, CMSG_SIGNER_INFO_PARAM, 0, nullptr, &signerSize)
        || signerSize == 0)
        return false;

    std::vector<BYTE> signerBuf (signerSize);
    if (! CryptMsgGetParam (msg, CMSG_SIGNER_INFO_PARAM, 0, signerBuf.data(), &signerSize))
        return false;
    auto* signer = reinterpret_cast<CMSG_SIGNER_INFO*> (signerBuf.data());

    // Resolve the signer's certificate from the message's own store.
    // CERT_FIND_SUBJECT_CERT can't be used directly: it matches the *Subject*
    // of the passed CERT_INFO, while CMS SignerInfo carries the certificate's
    // *Issuer* (same only for self-signed certs). Compare issuer + serial
    // explicitly instead.
    for (auto* c = CertEnumCertificatesInStore (store, nullptr);
         c != nullptr; )
    {
        const bool issuerMatches = CertCompareCertificateName (
            X509_ASN_ENCODING, &c->pCertInfo->Issuer, &signer->Issuer);
        const bool serialMatches =
            c->pCertInfo->SerialNumber.cbData == signer->SerialNumber.cbData
            && std::memcmp (c->pCertInfo->SerialNumber.pbData,
                            signer->SerialNumber.pbData,
                            signer->SerialNumber.cbData) == 0;

        if (issuerMatches && serialMatches)
        {
            guards.cert = c;   // owned now; freed by Guards
            break;
        }

        c = CertEnumCertificatesInStore (store, c);   // frees c
    }

    if (guards.cert == nullptr)
        return false;
    auto* cert = guards.cert;

    // Pinned identity: only the Kaigen certificate may sign updates.
    {
        BYTE hash[20] {};
        DWORD hashLen = (DWORD) sizeof (hash);
        if (! CryptHashCertificate (0, CALG_SHA1, 0,
                                    cert->pbCertEncoded, cert->cbCertEncoded,
                                    hash, &hashLen))
            return false;

        const auto hex = juce::String::toHexString (hash, (int) hashLen, 0).toLowerCase();
        if (hex != pinnedSha1Thumbprint.trim().toLowerCase())
            return false;
    }

    // Cryptographic verification of the signature over the message digest.
    // No chain trust is required: the pin above is the trust anchor, which
    // is what makes a self-signed certificate usable here.
    if (! CryptMsgControl (msg, 0, CMSG_CTRL_VERIFY_SIGNATURE, cert->pCertInfo))
        return false;

    // Hand back the content that was actually signed.
    DWORD contentSize = 0;
    if (! CryptMsgGetParam (msg, CMSG_CONTENT_PARAM, 0, nullptr, &contentSize)
        || contentSize == 0)
        return false;

    contentOut.setSize (contentSize);
    if (! CryptMsgGetParam (msg, CMSG_CONTENT_PARAM, 0, contentOut.getData(), &contentSize))
        return false;

    return true;
   #else
    juce::ignoreUnused (signature, pinnedSha1Thumbprint, contentOut);
    return false;
   #endif
}

void UpdateChecker::checkForUpdate (const juce::URL& manifestUrl,
                                    std::function<void (CheckOutcome)> onFinished)
{
    pool.addJob ([manifestUrl, onFinished = std::move (onFinished)]
    {
        CheckOutcome outcome;
        if (! isSecureUrl (manifestUrl))
        {
            outcome.result = Result::InvalidManifest;
        }
        else if (auto in = openUrlStream (manifestUrl, 5000))
        {
            outcome = outcomeForManifest (in->readEntireStreamAsString());
        }
        else
        {
            outcome.result = Result::NetworkError;
        }

        postOutcome (onFinished, outcome);
    });
}

void UpdateChecker::checkForUpdateSigned (const juce::URL& manifestUrl,
                                          const juce::String& pinnedSha1Thumbprint,
                                          std::function<void (CheckOutcome)> onFinished)
{
    pool.addJob ([manifestUrl, pinnedSha1Thumbprint, onFinished = std::move (onFinished)]
    {
        CheckOutcome outcome;
        const juce::URL signatureUrl (manifestUrl.toString (false) + ".sig");

        if (pinnedSha1Thumbprint.isEmpty()
            || ! isSecureUrl (manifestUrl) || ! isSecureUrl (signatureUrl))
        {
            outcome.result = Result::InvalidManifest;
        }
        else if (auto sigIn = openUrlStream (signatureUrl, 5000))
        {
            juce::MemoryOutputStream sigBuf;
            sigBuf.writeFromInputStream (*sigIn, -1);

            juce::MemoryBlock signature (sigBuf.getData(), sigBuf.getDataSize());
            juce::MemoryBlock verifiedContent;

            if (verifyCmsSignature (signature, pinnedSha1Thumbprint, verifiedContent))
                outcome = outcomeForManifest (
                    juce::String::fromUTF8 ((const char*) verifiedContent.getData(),
                                            (int) verifiedContent.getSize()));
            else
                outcome.result = Result::InvalidManifest;
        }
        else
        {
            outcome.result = Result::NetworkError;
        }

        postOutcome (onFinished, outcome);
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
            if (auto in = openUrlStream (url, 10000))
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
