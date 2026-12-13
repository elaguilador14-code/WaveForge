#include <juce_audio_utils/juce_audio_utils.h>
#include "MainComponent.h"

class WaveForgeApp : public juce::JUCEApplication
{
public:
    const juce::String getApplicationName() override    { return "WaveForge"; }
    const juce::String getApplicationVersion() override { return "0.1.0"; }
    bool moreThanOneInstanceAllowed() override          { return true; }

    void initialise (const juce::String&) override
    {
        mainWindow = std::make_unique<MainWindow> (getApplicationName());
    }

    void shutdown() override { mainWindow = nullptr; }

    void systemRequestedQuit() override
    {
        if (mainWindow != nullptr) mainWindow->tryClose();
        else quit();
    }

    class MainWindow : public juce::DocumentWindow
    {
    public:
        explicit MainWindow (const juce::String& name)
            : DocumentWindow (name, juce::Colour (0xff15151c), DocumentWindow::allButtons)
        {
            setUsingNativeTitleBar (true);
            comp = new MainComponent();
            comp->onTitleChange = [this] (const juce::String& t) { setName (t); };
            setContentOwned (comp, true);
            setResizable (true, true);
            setResizeLimits (760, 420, 4000, 3000);
            centreWithSize (getWidth(), getHeight());
            setVisible (true);
            comp->grabKeyboardFocus();
        }

        void closeButtonPressed() override { tryClose(); }

        void tryClose()
        {
            if (comp != nullptr && comp->isModified())
            {
                auto* aw = new juce::AlertWindow ("WaveForge",
                                                  "Hay cambios sin guardar. Salir igual?",
                                                  juce::MessageBoxIconType::WarningIcon);
                aw->addButton ("Salir sin guardar", 1);
                aw->addButton ("Cancelar", 0, juce::KeyPress (juce::KeyPress::escapeKey));
                aw->enterModalState (true,
                                     juce::ModalCallbackFunction::create ([] (int r)
                                     {
                                         if (r == 1) juce::JUCEApplication::quit();
                                     }),
                                     true);
            }
            else
            {
                juce::JUCEApplication::quit();
            }
        }

    private:
        MainComponent* comp = nullptr;
    };

private:
    std::unique_ptr<MainWindow> mainWindow;
};

START_JUCE_APPLICATION (WaveForgeApp)
