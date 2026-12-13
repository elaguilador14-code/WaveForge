#pragma once
#include <juce_audio_utils/juce_audio_utils.h>
#include "AudioDocument.h"
#include "Player.h"
#include "WaveformView.h"

class PluginWindow;

class MainComponent : public juce::Component,
                      public juce::FileDragAndDropTarget,
                      private juce::Timer,
                      private juce::ChangeListener
{
public:
    MainComponent();
    ~MainComponent() override;

    void paint (juce::Graphics&) override;
    void resized() override;
    bool keyPressed (const juce::KeyPress&) override;

    bool isInterestedInFileDrag (const juce::StringArray&) override { return true; }
    void filesDropped (const juce::StringArray& files, int, int) override;

    bool isModified() const { return doc.modified; }
    std::function<void (const juce::String&)> onTitleChange;

private:
    void timerCallback() override;
    void changeListenerCallback (juce::ChangeBroadcaster*) override;

    void addButton (const juce::String& text, std::function<void()> fn);

    // archivo
    void openFile();
    void saveFile (bool saveAs);
    void loadFile (const juce::File&);
    void showError (const juce::String&);

    // edicion
    void cut();
    void copy();
    void paste();
    void deleteSel();
    void doUndo();
    void doRedo();
    void afterEdit();

    // procesos
    void normalizeAudio();
    void fade (bool fadeIn);
    void applyGain (float db);
    void silenceSel();
    void reverseSel();

    // reproduccion
    void togglePlay();

    // plugins
    void scanPlugins();
    void choosePlugin();
    void loadPlugin (const juce::PluginDescription&);
    void editPlugin();
    void clearPlugin();
    void applyPlugin();
    void savePluginList();

    juce::AudioFormatManager formats;
    juce::AudioPluginFormatManager pluginFormats;
    juce::KnownPluginList knownPlugins;
    juce::File pluginListFile;

    AudioDocument doc;
    Player player { doc };
    WaveformView view { doc, player };

    juce::AudioDeviceManager deviceManager;
    juce::AudioSourcePlayer sourcePlayer;

    juce::AudioBuffer<float> clipboard;
    juce::OwnedArray<juce::TextButton> buttons;
    juce::TextButton* playButton = nullptr;
    juce::TextButton* loopButton = nullptr;
    juce::Label status;
    juce::String lastTitle;

    std::unique_ptr<juce::FileChooser> chooser;
    std::unique_ptr<PluginWindow> pluginWindow;
    juce::String pluginName;

    int toolbarHeight = 70;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (MainComponent)
};
