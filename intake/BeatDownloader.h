#pragma once

#include <juce_core/juce_core.h>
#include <atomic>

// A checked link to one YouTube video. Only the 11 characters of the video id are taken
// from what the user pasted, so nothing else can reach the command line.
struct YouTubeLink
{
    juce::String videoId;
    bool isValid() const { return videoId.isNotEmpty(); }
    juce::String getUrl() const { return "https://www.youtube.com/watch?v=" + videoId; }

    static YouTubeLink parse (const juce::String& text);
};

// Fetches the sound of a video with yt-dlp, the open-source downloader, and Deno, which it needs
// to talk to YouTube. Both are downloaded from their own GitHub releases on first use, checked
// against the published SHA-256 and kept in the user's Aeth folder. yt-dlp is renewed when a new
// version is out, because YouTube keeps changing.
class BeatDownloader
{
public:
    enum class Stage { tools, looking, downloading };
    enum class Problem { none, cancelled, offline, tools, unavailable, restricted, live, tooLong, refused, noSound, disk, other };

    struct Result
    {
        Problem problem = Problem::none;
        juce::String details;          // technical text, for the "details" menu
        juce::File file;               // in a temporary folder of its own; the caller deletes the folder
        juce::String title, author, url;
    };

    static constexpr int maxMinutes = 15;

    // Blocking, call from a worker thread. progress: stage and 0..1, or -1 when unknown
    static Result fetch (const YouTubeLink&, const std::function<void (Stage, float)>& progress, std::atomic<bool>& cancel);

    static bool toolsReady();
    static juce::File getToolsFolder();

    // tests: a direct address instead of a YouTube page
    static Result fetchUrl (const juce::String& url, const std::function<void (Stage, float)>& progress, std::atomic<bool>& cancel);
    static Problem classify (const juce::String& output);
};
