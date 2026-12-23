#include "BeatDownloader.h"
#include "Security.h"

using Stage = BeatDownloader::Stage;
using Problem = BeatDownloader::Problem;

//==============================================================================
YouTubeLink YouTubeLink::parse (const juce::String& pasted)
{
    // the link may sit inside other text
    for (auto word : juce::StringArray::fromTokens (pasted.substring (0, 4000), " \t\r\n<>\"'()", {}))
    {
        if (word.startsWithIgnoreCase ("http://"))  word = word.substring (7);
        if (word.startsWithIgnoreCase ("https://")) word = word.substring (8);
        const auto host = word.upToFirstOccurrenceOf ("/", false, false).toLowerCase();
        const auto path = word.fromFirstOccurrenceOf ("/", false, false).upToFirstOccurrenceOf ("#", false, false);

        juce::String id;
        if (host == "youtu.be")
            id = path;
        else if (host == "youtube.com" || host == "www.youtube.com" || host == "m.youtube.com" || host == "music.youtube.com" || host == "www.youtube-nocookie.com")
        {
            for (auto* start : { "shorts/", "live/", "embed/", "v/" })
                if (path.startsWith (start)) id = path.fromFirstOccurrenceOf ("/", false, false);
            if (path.startsWith ("watch"))
                for (auto& p : juce::StringArray::fromTokens (path.fromFirstOccurrenceOf ("?", false, false), "&", {}))
                    if (p.startsWith ("v=")) id = p.substring (2);
        }
        id = id.initialSectionContainingOnly ("ABCDEFGHIJKLMNOPQRSTUVWXYZabcdefghijklmnopqrstuvwxyz0123456789_-");
        if (id.length() == 11) return { id };
    }
    return {};
}

//==============================================================================
namespace
{
struct Tool
{
    const char *zipName, *program, *base;
};

#if JUCE_WINDOWS
 const Tool ytDlp { "yt-dlp_win.zip", "yt-dlp.exe", "https://github.com/yt-dlp/yt-dlp/releases/latest/download/" };
 const Tool deno { "deno-x86_64-pc-windows-msvc.zip", "deno.exe", "https://github.com/denoland/deno/releases/latest/download/" };
#elif JUCE_MAC
 const Tool ytDlp { "yt-dlp_macos.zip", "yt-dlp_macos", "https://github.com/yt-dlp/yt-dlp/releases/latest/download/" };
 #if JUCE_ARM
  const Tool deno { "deno-aarch64-apple-darwin.zip", "deno", "https://github.com/denoland/deno/releases/latest/download/" };
 #else
  const Tool deno { "deno-x86_64-apple-darwin.zip", "deno", "https://github.com/denoland/deno/releases/latest/download/" };
 #endif
#else
 const Tool ytDlp { "yt-dlp_linux.zip", "yt-dlp_linux", "https://github.com/yt-dlp/yt-dlp/releases/latest/download/" };
 const Tool deno { "deno-x86_64-unknown-linux-gnu.zip", "deno", "https://github.com/denoland/deno/releases/latest/download/" };
#endif

constexpr const char* hex = "0123456789abcdef";

juce::File folderOf (const Tool& t) { return BeatDownloader::getToolsFolder().getChildFile (juce::String (t.program).upToLastOccurrenceOf (".exe", false, true)); }
juce::File programOf (const Tool& t) { return folderOf (t).getChildFile (t.program); }
juce::File stampOf (const Tool& t) { return folderOf (t).getSiblingFile (folderOf (t).getFileName() + ".sha256"); }   // hash of the installed zip; its date = last check
bool isReady (const Tool& t) { return programOf (t).existsAsFile() && stampOf (t).existsAsFile(); }

std::unique_ptr<juce::InputStream> open (const juce::String& address, juce::String& error)
{
    int status = 0;
    auto s = juce::URL (address).createInputStream (juce::URL::InputStreamOptions (juce::URL::ParameterHandling::inAddress)
                                                        .withConnectionTimeoutMs (8000).withNumRedirectsToFollow (8).withStatusCode (&status));
    if (s == nullptr) error = "No connection: " + address;
    else if (status != 0 && status != 200) { error = juce::String (status) + ": " + address; s.reset(); }
    return s;
}

// The published hash of the newest zip, empty when it can't be read
juce::String latestHash (const Tool& t, juce::String& error)
{
    const bool list = &t == &ytDlp;
    auto s = open (juce::String (t.base) + (list ? "SHA2-256SUMS" : juce::String (t.zipName) + ".sha256sum"), error);
    if (s == nullptr) return {};
    juce::MemoryBlock data;
    s->readIntoMemoryBlock (data, 65536);
    for (auto& line : juce::StringArray::fromLines (data.toString()))
    {
        if (list && ! line.trim().endsWith (" " + juce::String (t.zipName))) continue;
        for (auto& word : juce::StringArray::fromTokens (line, " \t:*", {}))   // Deno's Windows file is a PowerShell table
            if (word.length() == 64 && word.toLowerCase().containsOnly (hex)) return word.toLowerCase();
    }
    error = "No checksum for " + juce::String (t.zipName);
    return {};
}

bool install (const Tool& t, const juce::String& hash, const std::function<bool (float)>& progress, juce::String& error)
{
    const auto tools = BeatDownloader::getToolsFolder();
    const auto staging = tools.getChildFile ("new-" + juce::String::toHexString (juce::Random::getSystemRandom().nextInt64()));
    const juce::ScopeGuard clean { [&] { staging.deleteRecursively(); } };
    if (! staging.createDirectory()) { error = "disk: " + staging.getFullPathName(); return false; }

    const auto zip = staging.getChildFile ("tool.zip");
    {
        auto in = open (juce::String (t.base) + t.zipName, error);
        if (in == nullptr) return false;
        const auto total = in->getTotalLength();
        juce::FileOutputStream out (zip);
        if (! out.openedOk()) { error = "disk: " + zip.getFullPathName(); return false; }
        juce::HeapBlock<char> buf (65536);
        for (juce::int64 done = 0;;)
        {
            if (! progress (total > 0 ? (float) done / (float) total : -1.0f)) { error = "Cancelled"; return false; }
            const int n = in->read (buf.get(), 65536);
            if (n <= 0) break;
            if (! out.write (buf.get(), (size_t) n)) { error = "disk: " + zip.getFullPathName(); return false; }
            done += n;
            if (done > 400 * 1024 * 1024) { error = "Too big: " + juce::String (t.zipName); return false; }
        }
    }
    if (AethSecurity::sha256 (zip) != hash) { error = "Checksum mismatch: " + juce::String (t.zipName); return false; }

    const auto unpacked = staging.getChildFile ("tool");
    if (auto r = AethSecurity::extractZip (zip, unpacked); r.failed()) { error = "disk: " + r.getErrorMessage(); return false; }
    if (! unpacked.getChildFile (t.program).existsAsFile()) { error = "Unexpected contents: " + juce::String (t.zipName); return false; }
    unpacked.getChildFile (t.program).setExecutePermission (true);

    const auto place = folderOf (t);
    if (place.exists() && ! place.deleteRecursively()) { error = "disk: " + place.getFullPathName(); return false; }
    if (! unpacked.moveFileTo (place) || ! stampOf (t).replaceWithText (hash)) { error = "disk: " + place.getFullPathName(); return false; }
    return true;
}

// Makes sure both tools are there. force: look for a newer yt-dlp now. renewed: a new one was installed
bool prepare (bool force, bool& renewed, const std::function<void (Stage, float)>& progress, std::atomic<bool>& cancel, juce::String& error)
{
    renewed = false;
    BeatDownloader::getToolsFolder().createDirectory();
    juce::InterProcessLock lock ("AethIntakeTools");          // another window may be doing the same
    while (! lock.enter (200))
        if (cancel) { error = "Cancelled"; return false; }

    const Tool* const both[] = { &ytDlp, &deno };
    int missing = 0, done = 0;
    for (auto* t : both) missing += isReady (*t) ? 0 : 1;

    for (auto* t : both)
    {
        const bool ready = isReady (*t);
        // yt-dlp must follow YouTube's changes; Deno only when it is very old
        const auto age = juce::Time::getCurrentTime() - stampOf (*t).getLastModificationTime();
        if (ready && ! (t == &ytDlp ? force || age.inDays() > 3.0 : age.inDays() > 120.0)) continue;

        const auto show = [&] (float p)
        {
            progress (Stage::tools, p < 0.0f ? p : ((float) done + p) / (float) juce::jmax (1, missing));
            return ! cancel.load();
        };
        show (0.0f);
        const auto hash = latestHash (*t, error);
        if (hash.isEmpty()) { if (ready) continue; return false; }
        if (ready && hash == stampOf (*t).loadFileAsString().trim())
        {
            stampOf (*t).setLastModificationTime (juce::Time::getCurrentTime());
            continue;
        }
        if (! install (*t, hash, show, error))
        {
            if (cancel) return false;
            // a release may have appeared between the two requests
            const auto again = latestHash (*t, error);
            if ((again.isEmpty() || ! install (*t, again, show, error)) && ! isReady (*t)) return false;
        }
        else if (ready) renewed = true;
        if (! ready) ++done;
    }
    error.clear();
    return true;
}

BeatDownloader::Result run (const juce::String& url, const juce::File& folder, const std::function<void (Stage, float)>& progress, std::atomic<bool>& cancel)
{
    BeatDownloader::Result result;
    result.url = url;
    juce::StringArray args { programOf (ytDlp).getFullPathName(),
        "--ignore-config", "--no-playlist", "--no-update", "--no-mtime", "--newline", "--color", "never", "--encoding", "utf-8",
        "--js-runtimes", "deno:" + programOf (deno).getFullPathName(),
        "--cache-dir", BeatDownloader::getToolsFolder().getChildFile ("cache").getFullPathName(),
        "--socket-timeout", "20", "--retries", "3", "--fragment-retries", "3", "--fixup", "never",
        "--match-filters", "!is_live & duration<=?" + juce::String (BeatDownloader::maxMinutes * 60),
        "--max-filesize", "300M",
        // Opus in WebM is the best YouTube has; the others are there for videos without it
        "-f", "bestaudio[acodec=opus][ext=webm]/bestaudio[ext=webm]/bestaudio[ext=mp3]/bestaudio[ext=m4a]/bestaudio/best",
        "--progress-template", "download:AETH %(progress.downloaded_bytes)s %(progress.total_bytes)s %(progress.total_bytes_estimate)s",
        "--write-info-json", "-o", folder.getFullPathName().replace ("%", "%%") + juce::File::getSeparatorString() + "beat.%(ext)s", "--", url };

    juce::ChildProcess process;
    if (! process.start (args))
    {
        result.problem = Problem::tools;
        result.details = "Can't start " + args[0];
        return result;
    }

    // Reading blocks while yt-dlp is thinking, so "cancel" is watched from the side
    std::atomic<bool> finished { false };
    std::thread watch ([&] { while (! finished) { if (cancel) { process.kill(); return; } juce::Thread::sleep (50); } });
    std::string line;
    juce::StringArray log;
    progress (Stage::looking, -1.0f);
    for (char c = 0; process.readProcessOutput (&c, 1) == 1;)
    {
        if (c != '\n' && c != '\r') { line += c; continue; }
        const auto text = juce::String::fromUTF8 (line.data(), (int) line.size()).trim();
        line.clear();
        if (text.startsWith ("AETH "))
        {
            const auto n = juce::StringArray::fromTokens (text, " ", {});
            const double have = n[1].getDoubleValue(), all = n[2] != "NA" ? n[2].getDoubleValue() : n[3].getDoubleValue();
            progress (Stage::downloading, all > 0.0 ? (float) juce::jlimit (0.0, 1.0, have / all) : -1.0f);
        }
        else if (text.isNotEmpty())
        {
            log.add (text);
            if (log.size() > 60) log.remove (0);
        }
    }
    if (line.size() > 5) log.add (juce::String::fromUTF8 (line.data(), (int) line.size()));
    process.waitForProcessToFinish (5000);
    finished = true;
    watch.join();
    result.details = log.joinIntoString ("\n");
    if (cancel) { result.problem = Problem::cancelled; return result; }

    for (auto& f : folder.findChildFiles (juce::File::findFiles, false, "beat.*"))
    {
        if (f.getFileName() == "beat.info.json")
        {
            const auto info = juce::JSON::parse (f);
            result.title = info["title"].toString().trim();
            result.author = (info.hasProperty ("channel") ? info["channel"] : info["uploader"]).toString().trim();
        }
        else if (! f.hasFileExtension ("part;ytdl;json"))
            result.file = f;
    }
    if (process.getExitCode() != 0 || ! result.file.existsAsFile())
    {
        result.file = juce::File();
        result.problem = BeatDownloader::classify (result.details);
    }
    return result;
}
}

//==============================================================================
juce::File BeatDownloader::getToolsFolder()
{
    if (const auto custom = juce::SystemStats::getEnvironmentVariable ("AETH_INTAKE_TOOLS", {}); custom.isNotEmpty())
        return juce::File (custom);
   #if JUCE_WINDOWS
    auto dir = juce::File::getSpecialLocation (juce::File::windowsLocalAppData);
   #else
    auto dir = juce::File::getSpecialLocation (juce::File::userApplicationDataDirectory);
    #if JUCE_MAC
     dir = dir.getChildFile ("Application Support");
    #endif
   #endif
    return dir.getChildFile ("Aeth").getChildFile ("tools");
}

bool BeatDownloader::toolsReady() { return isReady (ytDlp) && isReady (deno); }

Problem BeatDownloader::classify (const juce::String& out)
{
    const auto has = [&] (std::initializer_list<const char*> words)
    {
        for (auto* w : words)
            if (out.containsIgnoreCase (w)) return true;
        return false;
    };
    if (has ({ "does not pass filter" })) return Problem::tooLong;      // or a live stream, the message is the same
    if (has ({ "live event will begin", "premieres in", "is live" })) return Problem::live;
    if (has ({ "confirm your age", "age-restricted", "members-only", "join this channel", "private video", "purchase", "payment" })) return Problem::restricted;
    if (has ({ "not a bot", "HTTP Error 403", "HTTP Error 429", "too many requests" })) return Problem::refused;
    if (has ({ "video unavailable", "is not available", "has been removed", "been terminated", "no longer available", "not made this video available", "HTTP Error 404", "HTTP Error 410" })) return Problem::unavailable;
    if (has ({ "getaddrinfo", "name resolution", "timed out", "connection refused", "network is unreachable", "failed to resolve", "unable to connect", "connection reset", "nodename nor servname",
               "WinError 100", "ssl:", "eof occurred", "remote end closed", "connection aborted", "handshake", "IncompleteRead" })) return Problem::offline;
    if (has ({ "no space left", "permission denied", "unable to open for writing", "errno 28" })) return Problem::disk;
    if (has ({ "requested format is not available", "no video formats", "larger than max-filesize" })) return Problem::noSound;
    return Problem::other;
}

BeatDownloader::Result BeatDownloader::fetchUrl (const juce::String& url, const std::function<void (Stage, float)>& progress, std::atomic<bool>& cancel)
{
    Result r;
    juce::String error;
    bool renewed = false;
    const auto toolProblem = [&]
    {
        r.details = error;
        r.problem = cancel ? Problem::cancelled : error.startsWith ("disk:") ? Problem::disk : error.startsWith ("No connection") ? Problem::offline : Problem::tools;
        return r;
    };
    if (! prepare (false, renewed, progress, cancel, error)) return toolProblem();

    const auto folder = juce::File::getSpecialLocation (juce::File::tempDirectory).getChildFile ("AethIntake-" + juce::String::toHexString (juce::Random::getSystemRandom().nextInt64()));
    if (! folder.createDirectory()) { r.problem = Problem::disk; return r; }

    r = run (url, folder, progress, cancel);
    // Refused or puzzled: YouTube may have changed since our yt-dlp was made
    if (r.problem == Problem::refused || r.problem == Problem::other || r.problem == Problem::noSound || r.problem == Problem::unavailable)
        if (prepare (true, renewed, progress, cancel, error) && renewed && ! cancel)
            r = run (url, folder, progress, cancel);
    // a hiccup of the network or of YouTube: once more before bothering the user
    if (r.problem == Problem::other || r.problem == Problem::offline)
    {
        for (int i = 0; i < 20 && ! cancel; ++i) juce::Thread::sleep (100);
        if (! cancel) r = run (url, folder, progress, cancel);
    }
    if (r.problem != Problem::none) folder.deleteRecursively();
    return r;
}

BeatDownloader::Result BeatDownloader::fetch (const YouTubeLink& link, const std::function<void (Stage, float)>& progress, std::atomic<bool>& cancel)
{
    if (! link.isValid()) { Result r; r.problem = Problem::unavailable; return r; }
    return fetchUrl (link.getUrl(), progress, cancel);
}
