#pragma once

#include <juce_core/juce_core.h>

// Everything the launcher downloads is checked here.
//
//  * catalog.json must carry a valid Ed25519 signature made with the Aeth release key
//    (the public half is compiled into the launcher, the private half only lives in
//    the GitHub secret AETH_SIGNING_KEY used by the release workflow)
//  * every package / image / installer listed in the catalog must match its SHA-256
//  * downloads only go over HTTPS to an allow-list of hosts
//  * archives are unpacked into a fresh staging folder; entries that try to escape
//    it (absolute paths, "..", links pointing outside) are rejected
namespace AethSecurity
{
    bool isTrustedUrl (const juce::URL&);
    bool isSocialUrl (const juce::URL&);        // pages of the author: only opened in the browser, never downloaded from
    bool verifySignature (const juce::MemoryBlock& message, const juce::String& signatureBase64);

    juce::String sha256 (const juce::MemoryBlock&);
    juce::String sha256 (const juce::File&);

    juce::Result extractZip (const juce::File& zip, const juce::File& destination);
    bool isInside (const juce::File& child, const juce::File& parent);

    // dev builds only (AETH_DEV=1): lets AETH_CATALOG_URL point at a local test server
    bool devModeEnabled();
}
