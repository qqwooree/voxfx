#include "AethUI.h"

class AethApplication : public juce::JUCEApplication
{
public:
    const juce::String getApplicationName() override { return "Aeth"; }
    const juce::String getApplicationVersion() override { return JUCE_APPLICATION_VERSION_STRING; }
    bool moreThanOneInstanceAllowed() override { return true; }   // needed for the elevated helper on Windows

    void initialise (const juce::String& commandLine) override
    {
        // elevated helper mode (Windows UAC): copy / remove one bundle and exit
        int code = 0;
        if (PluginManager::handleHelperCommand (commandLine, code))
        {
            setApplicationReturnValue (code);
            quit();
            return;
        }

        // --aeth-snapshot <file.png> renders the window to an image (used for testing)
        juce::StringArray args;
        args.addTokens (commandLine, true);
        if (args[0] == "--aeth-snapshot" && args.size() > 1)
        {
            MainComponent mc;
            auto img = mc.createComponentSnapshot (mc.getLocalBounds(), true, 2.0f);
            juce::File out (args[1].unquoted());
            out.deleteFile();
            juce::FileOutputStream os (out);
            juce::PNGImageFormat().writeImageToStream (img, os);
            quit();
            return;
        }

        // --aeth-install-all / --aeth-uninstall-all: silent mode (used by installers and tests)
        if (args[0] == "--aeth-install-all" || args[0] == "--aeth-uninstall-all")
        {
            PluginManager pm;
            int failed = 0;
            int formats = 0;
            for (auto f : PluginManager::getSupportedFormats()) formats |= f;
            for (auto& p : pm.getPlugins())
            {
                const auto r = args[0] == "--aeth-install-all" ? pm.install (p, formats) : pm.uninstall (p);
                std::cout << p.name << ": " << (r.wasOk() ? juce::String ("ok") : r.getErrorMessage()) << std::endl;
                if (r.failed()) ++failed;
            }
            setApplicationReturnValue (failed);
            quit();
            return;
        }

        mainWindow = std::make_unique<MainWindow>();
    }

    void shutdown() override { mainWindow = nullptr; }
    void systemRequestedQuit() override { quit(); }
    void anotherInstanceStarted (const juce::String&) override {}

private:
    class MainWindow : public juce::DocumentWindow
    {
    public:
        MainWindow() : DocumentWindow ("Aeth", juce::Colour (0xff06050b), DocumentWindow::allButtons)
        {
            setUsingNativeTitleBar (true);
            setContentOwned (new MainComponent(), true);
            setResizable (false, false);
            centreWithSize (getWidth(), getHeight());
            setVisible (true);
        }

        void closeButtonPressed() override { JUCEApplication::getInstance()->systemRequestedQuit(); }
    };

    std::unique_ptr<MainWindow> mainWindow;
};

START_JUCE_APPLICATION (AethApplication)
