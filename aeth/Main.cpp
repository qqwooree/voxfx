#include "AethUI.h"
#include "WindowChrome.h"

class AethApplication : public juce::JUCEApplication
{
public:
    const juce::String getApplicationName() override { return "Aeth"; }
    const juce::String getApplicationVersion() override { return JUCE_APPLICATION_VERSION_STRING; }
    // a second start brings the open window forward; only the helper and the test commands run beside it
    bool moreThanOneInstanceAllowed() override { return getCommandLineParameters().contains ("--aeth-"); }

    void initialise (const juce::String& commandLine) override
    {
        int code = 0;
        if (Installer::handleHelperCommand (commandLine, code))
            return finish (code);

        juce::StringArray args;
        args.addTokens (commandLine, true);
        args.removeEmptyStrings();
        for (auto& a : args) a = a.unquoted();

        // --aeth-snapshot <file.png> [library|updates|discover|downloads|settings] [WxH]  (testing / screenshots)
        if (args[0] == "--aeth-snapshot" && args.size() > 1)
        {
            Animated::instantMode = true;
            MainComponent mc (true);
            if (args[3].contains ("x")) mc.setSize (args[3].getIntValue(), args[3].fromFirstOccurrenceOf ("x", false, false).getIntValue());
            if (args[2] == "updates") mc.showUpdates();
            if (args[2] == "discover") mc.showPage (MainComponent::PageId::discover);
            if (args[2] == "downloads") mc.showPage (MainComponent::PageId::downloads);
            if (args[2] == "settings") mc.showPage (MainComponent::PageId::settings);
            auto img = mc.createComponentSnapshot (mc.getLocalBounds(), true, 2.0f);
            juce::File out (juce::File::getCurrentWorkingDirectory().getChildFile (args[1]));
            out.deleteFile();
            juce::FileOutputStream os (out);
            juce::PNGImageFormat().writeImageToStream (img, os);
            return finish (0);
        }

        // --aeth-splash-frames <out-prefix> t1 t2 ...: renders frames of the launch animation (testing)
        if (args[0] == "--aeth-splash-frames" && args.size() > 2)
        {
            SplashComponent splash;
            splash.setSize (1236, 720);
            for (int i = 2; i < args.size(); ++i)
            {
                splash.setTime (args[i].getDoubleValue());
                juce::Image img (juce::Image::RGB, 1236, 720, true);
                juce::Graphics g (img);
                g.fillAll (AethColours::bg);
                splash.paintEntireComponent (g, true);
                juce::File out (juce::File::getCurrentWorkingDirectory().getChildFile (args[1] + args[i] + ".png"));
                out.deleteFile();
                juce::FileOutputStream os (out);
                juce::PNGImageFormat().writeImageToStream (img, os);
            }
            return finish (0);
        }

        // --aeth-ui-install <out-prefix>: installs everything through the UI's download queue (testing)
        if (args[0] == "--aeth-ui-install" && args.size() > 1)
        {
            uiTest = std::make_unique<UiInstallTest> (juce::File::getCurrentWorkingDirectory().getChildFile (args[1]).getFullPathName());
            return;
        }

        // --aeth-list | --aeth-install <id|all> | --aeth-uninstall-all   (headless, used by tests)
        if (args[0] == "--aeth-list" || args[0] == "--aeth-install" || args[0] == "--aeth-uninstall-all")
            return finish (runHeadless (args));

       #if AETH_DEV
        if (auto z = juce::SystemStats::getEnvironmentVariable ("AETH_ZOOM", {}).getFloatValue(); z > 0.0f)
            juce::Desktop::getInstance().setGlobalScaleFactor (z);
       #endif
        mainWindow = std::make_unique<MainWindow>();
    }

    void shutdown() override { uiTest = nullptr; mainWindow = nullptr; }
    void systemRequestedQuit() override { quit(); }
    void anotherInstanceStarted (const juce::String&) override
    {
        if (mainWindow == nullptr) return;
        if (mainWindow->isMinimised()) mainWindow->setMinimised (false);
        mainWindow->toFront (true);
    }

private:
    void finish (int code)
    {
        setApplicationReturnValue (code);
        quit();
    }

    static int runHeadless (const juce::StringArray& args)
    {
        CatalogService catalogService;
        Installer installer;
        const bool fresh = catalogService.refreshNow();   // exit code 3 when the online check failed
        if (! fresh)
            std::cout << "catalog: " << catalogService.getLastError() << (catalogService.hasCatalog() ? " (using cached copy)" : "") << std::endl;
        if (! catalogService.hasCatalog())
            return 2;

        const auto cat = catalogService.getCatalog();
        std::cout << "catalog #" << cat.sequence << " verified, " << (int) cat.plugins.size() << " plug-in(s), launcher " << cat.launcherVersion << std::endl;

        int failed = 0;
        if (args[0] == "--aeth-uninstall-all")
        {
            for (auto& id : installer.getInstalledIds())
            {
                auto r = installer.uninstall (id);
                std::cout << "uninstall " << id << ": " << (r.wasOk() ? juce::String ("ok") : r.getErrorMessage()) << std::endl;
                failed += r.failed() ? 1 : 0;
            }
            return failed > 0 ? 1 : (fresh ? 0 : 3);
        }

        for (auto& p : cat.plugins)
        {
            const auto st = installer.getState (p);
            const char* names[] = { "not installed", "installed", "update available", "needs newer Aeth", "not for this OS" };
            std::cout << "  " << p.id << " " << p.version << " - " << names[(int) st] << std::endl;

            // "all" takes what is missing or old; a plug-in asked for by name is put in place again
            if (args[0] == "--aeth-install" && (args[1] == "all" || args[1] == p.id)
                && (st == Installer::State::notInstalled || st == Installer::State::updateAvailable
                    || (st == Installer::State::installed && args[1] == p.id)))
            {
                auto r = installer.installPackage (p, *p.packageForThisPlatform(), nullptr, nullptr);
                std::cout << "    install: " << (r.wasOk() ? juce::String ("ok") : r.getErrorMessage()) << std::endl;
                failed += r.failed() ? 1 : 0;
            }
        }
        return failed > 0 ? 1 : (fresh ? 0 : 3);
    }

    class MainWindow : public juce::DocumentWindow
    {
    public:
        MainWindow() : DocumentWindow ("AETH", AethColours::bg, DocumentWindow::allButtons)
        {
            setUsingNativeTitleBar (true);
            auto* mc = new MainComponent();
            setContentOwned (mc, true);
            setResizable (true, false);
            setResizeLimits (1040, 640, 2400, 1600);
            centreWithSize (getWidth(), getHeight());
            aethTintTitleBar (*this, AethColours::sideTop, AethColours::ink);
            setVisible (true);
            mc->playSplash();
        }

        void closeButtonPressed() override { JUCEApplication::getInstance()->systemRequestedQuit(); }
    };

    struct UiInstallTest : private juce::Timer
    {
        explicit UiInstallTest (const juce::String& prefix) : outPrefix (prefix) { startTimer (100); }

        void timerCallback() override
        {
            ++ticks;
            if (! started && ! mc.catalog.plugins.empty() && mc.catalogService.getStatus() == CatalogService::Status::online)
            {
                started = true;
                for (auto& p : mc.listPlugins())
                    mc.installOrUpdate (p);
                mc.showPage (MainComponent::PageId::downloads);
                snap ("-progress.png");
            }
            if ((started && mc.downloads.getNumActive() == 0) || ticks > 600)
            {
                stopTimer();
                snap ("-downloads.png");
                mc.showPage (MainComponent::PageId::library);
                snap ("-plugins.png");
                int failed = 0;
                for (auto& j : mc.downloads.getJobs())
                {
                    std::cout << j->title << ": " << (j->phase.load() == AethJob::Phase::done ? juce::String ("done") : j->getError()) << std::endl;
                    failed += j->phase.load() == AethJob::Phase::done ? 0 : 1;
                }
                JUCEApplication::getInstance()->setApplicationReturnValue (started ? failed : 99);
                JUCEApplication::getInstance()->quit();
            }
        }

        void snap (const juce::String& suffix)
        {
            auto img = mc.createComponentSnapshot (mc.getLocalBounds(), true, 1.0f);
            juce::File out (outPrefix + suffix);
            out.deleteFile();
            juce::FileOutputStream os (out);
            juce::PNGImageFormat().writeImageToStream (img, os);
        }

        MainComponent mc;
        juce::String outPrefix;
        bool started = false;
        int ticks = 0;
    };

    std::unique_ptr<MainWindow> mainWindow;
    std::unique_ptr<UiInstallTest> uiTest;
};

START_JUCE_APPLICATION (AethApplication)
