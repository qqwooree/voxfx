#include "Security.h"
#include <juce_cryptography/juce_cryptography.h>

extern "C"
{
   #include "third_party/monocypher/monocypher-ed25519.h"
}

namespace AethSecurity
{

// Release public keys (base64, Ed25519). A second slot allows rotating the key:
// ship a launcher with old + new key first, then switch the CI secret.
static const char* const releaseKeys[] = {
    "BXIswnuojEZe+i6m2R8Mu2Vd+xOabCk83kEHh6qq0wc=",
};

bool devModeEnabled()
{
   #if AETH_DEV
    return true;
   #else
    return false;
   #endif
}

bool isTrustedUrl (const juce::URL& url)
{
    const auto s = url.toString (false);
    const auto scheme = s.upToFirstOccurrenceOf ("://", false, false).toLowerCase();
    const auto host = url.getDomain().toLowerCase().upToFirstOccurrenceOf (":", false, false);

    if (devModeEnabled() && scheme == "http" && (host == "127.0.0.1" || host == "localhost"))
        return true;

    if (scheme != "https")
        return false;

    static const char* const hosts[] = { "github.com", "raw.githubusercontent.com", "objects.githubusercontent.com",
                                         "release-assets.githubusercontent.com", "qqwooree.github.io" };
    for (auto* h : hosts)
        if (host == h)
            return true;
    return false;
}

bool isSocialUrl (const juce::URL& url)
{
    if (! url.toString (false).startsWith ("https://")) return false;
    const auto host = url.getDomain().toLowerCase();
    for (auto* h : { "t.me", "www.tiktok.com", "www.youtube.com", "www.instagram.com", "vk.com" })
        if (host == h)
            return true;
    return false;
}

bool verifySignature (const juce::MemoryBlock& message, const juce::String& signatureBase64)
{
    juce::MemoryOutputStream sig;
    if (! juce::Base64::convertFromBase64 (sig, signatureBase64.trim()) || sig.getDataSize() != 64)
        return false;

    juce::StringArray keys;
    for (auto* k : releaseKeys)
        keys.add (k);
    if (devModeEnabled())   // developer / CI test builds only: throw-away test key
        keys.addIfNotAlreadyThere (juce::SystemStats::getEnvironmentVariable ("AETH_DEV_PUBLIC_KEY", {}));
    keys.removeEmptyStrings();

    for (auto& keyText : keys)
    {
        juce::MemoryOutputStream key;
        if (! juce::Base64::convertFromBase64 (key, keyText) || key.getDataSize() != 32)
            continue;
        if (crypto_ed25519_check (static_cast<const uint8_t*> (sig.getData()),
                                  static_cast<const uint8_t*> (key.getData()),
                                  static_cast<const uint8_t*> (message.getData()), message.getSize()) == 0)
            return true;
    }
    return false;
}

juce::String sha256 (const juce::MemoryBlock& data)
{
    return juce::SHA256 (data).toHexString().toLowerCase();
}

juce::String sha256 (const juce::File& file)
{
    juce::FileInputStream in (file);
    if (! in.openedOk())
        return {};
    return juce::SHA256 (in).toHexString().toLowerCase();
}

bool isInside (const juce::File& child, const juce::File& parent)
{
    return child.isAChildOf (parent);
}

static juce::Result checkTree (const juce::File& root)
{
    for (const auto& entry : juce::RangedDirectoryIterator (root, true, "*", juce::File::findFilesAndDirectories, juce::File::FollowSymlinks::no))
    {
        const auto f = entry.getFile();
        if (! isInside (f, root))
            return juce::Result::fail ("Archive entry outside the target folder");
        if (f.isSymbolicLink())
        {
            auto target = f.getLinkedTarget();
            if (! juce::File::isAbsolutePath (target.getFullPathName()))
                target = f.getParentDirectory().getChildFile (target.getFullPathName());
            if (! isInside (target, root))
                return juce::Result::fail ("Archive contains a link pointing outside: " + f.getFileName());
        }
    }
    return juce::Result::ok();
}

juce::Result extractZip (const juce::File& zip, const juce::File& destination)
{
    if (destination.exists())
        destination.deleteRecursively();
    destination.createDirectory();
    if (! destination.isDirectory())
        return juce::Result::fail ("Can't create " + destination.getFullPathName());

    // validate entry names before touching the disk
    {
        juce::ZipFile z (zip);
        if (z.getNumEntries() == 0)
            return juce::Result::fail ("The package is empty or damaged");
        for (int i = 0; i < z.getNumEntries(); ++i)
        {
            const auto name = z.getEntry (i)->filename.replaceCharacter ('\\', '/');
            if (name.startsWith ("/") || name.containsChar (':') || name == ".." || name.startsWith ("../")
                || name.contains ("/../") || name.endsWith ("/.."))
                return juce::Result::fail ("Unsafe path in package: " + name);
        }
    }

   #if JUCE_MAC
    // ditto keeps symlinks, permissions and code signatures of bundles intact
    juce::ChildProcess cp;
    if (! cp.start (juce::StringArray { "/usr/bin/ditto", "-x", "-k", zip.getFullPathName(), destination.getFullPathName() })
        || ! cp.waitForProcessToFinish (300000) || cp.getExitCode() != 0)
        return juce::Result::fail ("Could not unpack the package");
   #else
    juce::ZipFile z (zip);
    auto r = z.uncompressTo (destination, true);
    if (r.failed())
        return r;
   #endif

    return checkTree (destination);
}

} // namespace AethSecurity
