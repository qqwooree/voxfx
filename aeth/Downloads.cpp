#include "Downloads.h"

DownloadManager::DownloadManager (Installer& i) : installer (i) {}

DownloadManager::~DownloadManager()
{
    *alive = false;
    cancelAll();
    pool.removeAllJobs (true, 10000);
}

std::shared_ptr<AethJob> DownloadManager::addJob (AethJob::Kind kind, const juce::String& pluginId, const juce::String& title)
{
    auto job = std::make_shared<AethJob>();
    job->kind = kind;
    job->pluginId = pluginId;
    job->title = title;
    job->started = juce::Time::getCurrentTime();
    {
        const juce::ScopedLock sl (lock);
        job->id = nextId++;
        jobs.push_back (job);
    }
    sendChangeMessage();
    return job;
}

void DownloadManager::finished (const std::shared_ptr<AethJob>& job, const juce::Result& r)
{
    if (r.wasOk())
        job->phase = AethJob::Phase::done;
    else if (job->cancelRequested.load())
        job->phase = AethJob::Phase::cancelled;
    else
    {
        job->setError (r.getErrorMessage());
        job->phase = AethJob::Phase::failed;
    }
    sendChangeMessage();
}

std::shared_ptr<AethJob> DownloadManager::install (const AethPlugin& plugin, bool isUpdate)
{
    if (auto existing = getActiveJobFor (plugin.id))
        return existing;

    auto job = addJob (isUpdate ? AethJob::Kind::update : AethJob::Kind::install, plugin.id, plugin.name + " " + plugin.version);
    pool.addJob ([this, job, plugin]
    {
        const auto* pkg = plugin.packageForThisPlatform();
        if (pkg == nullptr)
            return finished (job, juce::Result::fail (juce::String::fromUTF8 ("Нет для этой системы")));

        job->phase = AethJob::Phase::downloading;
        job->bytesTotal = pkg->size;
        sendChangeMessage();
        auto r = installer.installPackage (plugin, *pkg,
            [this, job] (float p, juce::int64 done, juce::int64 total)
            {
                job->progress = p;
                job->bytesDone = done;
                job->bytesTotal = total;
                if (p >= 1.0f) job->phase = AethJob::Phase::installing;
                sendChangeMessage();
            },
            [job] { return ! job->cancelRequested.load(); });
        finished (job, r);
    });
    return job;
}

std::shared_ptr<AethJob> DownloadManager::uninstall (const AethPlugin& plugin)
{
    if (auto existing = getActiveJobFor (plugin.id))
        return existing;

    auto job = addJob (AethJob::Kind::uninstall, plugin.id, plugin.name);
    pool.addJob ([this, job, id = plugin.id]
    {
        job->phase = AethJob::Phase::installing;
        sendChangeMessage();
        finished (job, installer.uninstall (id));
    });
    return job;
}

std::shared_ptr<AethJob> DownloadManager::updateLauncher (const AethCatalog& catalog)
{
    if (auto existing = getActiveJobFor ("aeth"))
        return existing;

    const auto* pkgPtr = catalog.launcherPackageForThisPlatform();
    auto job = addJob (AethJob::Kind::launcher, "aeth", "Aeth " + catalog.launcherVersion);
    if (pkgPtr == nullptr)
    {
        finished (job, juce::Result::fail (juce::String::fromUTF8 ("Обновления Aeth для этой системы нет")));
        return job;
    }

    const AethPackage pkg = *pkgPtr;
    const auto version = catalog.launcherVersion;
    pool.addJob ([this, job, pkg, version]
    {
        job->phase = AethJob::Phase::downloading;
        job->bytesTotal = pkg.size;
        sendChangeMessage();

        auto folder = juce::File::getSpecialLocation (juce::File::userHomeDirectory).getChildFile ("Downloads");
        if (! folder.isDirectory()) folder = juce::File::getSpecialLocation (juce::File::tempDirectory);
       #if JUCE_MAC
        const auto target = folder.getChildFile ("Aeth-" + version + "-macOS.pkg");
       #elif JUCE_WINDOWS
        const auto target = folder.getChildFile ("Aeth-" + version + "-Windows-Setup.exe");
       #else
        const auto target = folder.getChildFile ("Aeth-" + version + "-Linux.zip");
       #endif

        auto r = Installer::downloadVerified (pkg, target,
            [this, job] (float p, juce::int64 done, juce::int64 total)
            {
                job->progress = p;
                job->bytesDone = done;
                job->bytesTotal = total;
                sendChangeMessage();
            },
            [job] { return ! job->cancelRequested.load(); });
        finished (job, r);

        if (r.wasOk())
            juce::MessageManager::callAsync ([this, target, flag = alive]
            {
                if (flag->load() && onLauncherReady != nullptr)
                    onLauncherReady (target);
            });
    });
    return job;
}

std::vector<std::shared_ptr<AethJob>> DownloadManager::getJobs() const
{
    const juce::ScopedLock sl (lock);
    return jobs;
}

std::shared_ptr<AethJob> DownloadManager::getActiveJobFor (const juce::String& pluginId) const
{
    const juce::ScopedLock sl (lock);
    for (auto& j : jobs)
        if (j->pluginId == pluginId && j->isActive())
            return j;
    return nullptr;
}

std::shared_ptr<AethJob> DownloadManager::getFailure (const juce::String& pluginId) const
{
    const juce::ScopedLock sl (lock);
    juce::StringArray seen;
    for (auto j = jobs.rbegin(); j != jobs.rend(); ++j)
    {
        if ((pluginId.isNotEmpty() && (*j)->pluginId != pluginId) || ! seen.addIfNotAlreadyThere ((*j)->pluginId)) continue;
        if ((*j)->phase.load() == AethJob::Phase::failed) return *j;
    }
    return nullptr;
}

int DownloadManager::getNumActive() const
{
    const juce::ScopedLock sl (lock);
    int n = 0;
    for (auto& j : jobs)
        if (j->isActive()) ++n;
    return n;
}

void DownloadManager::clearFinished()
{
    {
        const juce::ScopedLock sl (lock);
        jobs.erase (std::remove_if (jobs.begin(), jobs.end(), [] (auto& j) { return ! j->isActive(); }), jobs.end());
    }
    sendChangeMessage();
}

void DownloadManager::cancelAll()
{
    const juce::ScopedLock sl (lock);
    for (auto& j : jobs)
        j->cancelRequested = true;
}
