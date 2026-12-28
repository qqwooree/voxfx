#pragma once

#include "Installer.h"

struct AethJob
{
    enum class Kind { install, update, uninstall, launcher };
    enum class Phase { queued, downloading, installing, done, failed, cancelled };

    int id = 0;
    Kind kind = Kind::install;
    juce::String pluginId, title;
    juce::Time started;

    std::atomic<Phase> phase { Phase::queued };
    std::atomic<float> progress { 0.0f };
    std::atomic<juce::int64> bytesDone { 0 }, bytesTotal { 0 };
    std::atomic<bool> cancelRequested { false };

    juce::String getError() const { const juce::ScopedLock sl (lock); return error; }
    void setError (const juce::String& e) { const juce::ScopedLock sl (lock); error = e; }
    bool isActive() const { auto p = phase.load(); return p == Phase::queued || p == Phase::downloading || p == Phase::installing; }

private:
    juce::CriticalSection lock;
    juce::String error;
};

// Runs installs / updates / removals on background threads and reports progress.
class DownloadManager : public juce::ChangeBroadcaster
{
public:
    explicit DownloadManager (Installer&);
    ~DownloadManager() override;

    std::shared_ptr<AethJob> install (const AethPlugin&, bool isUpdate);
    std::shared_ptr<AethJob> uninstall (const AethPlugin&);
    std::shared_ptr<AethJob> updateLauncher (const AethCatalog&);

    std::vector<std::shared_ptr<AethJob>> getJobs() const;
    std::shared_ptr<AethJob> getActiveJobFor (const juce::String& pluginId) const;
    int getNumActive() const;
    // the newest job of a plug-in when it went wrong; without an id: the newest one of any plug-in
    std::shared_ptr<AethJob> getFailure (const juce::String& pluginId = {}) const;
    void clearFinished();
    void cancelAll();

    // called on the message thread when the launcher installer is downloaded and verified
    std::function<void (const juce::File&)> onLauncherReady;

private:
    std::shared_ptr<AethJob> addJob (AethJob::Kind, const juce::String& pluginId, const juce::String& title);
    void finished (const std::shared_ptr<AethJob>&, const juce::Result&);

    Installer& installer;
    juce::ThreadPool pool { 2 };
    mutable juce::CriticalSection lock;
    std::vector<std::shared_ptr<AethJob>> jobs;
    int nextId = 1;
    std::shared_ptr<std::atomic<bool>> alive = std::make_shared<std::atomic<bool>> (true);
};
