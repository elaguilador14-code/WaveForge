#pragma once
#include <juce_audio_utils/juce_audio_utils.h>
#include "AudioDocument.h"

// Reproduce el documento y pasa el audio por un plugin VST3 (opcional)
class Player : public juce::AudioSource
{
public:
    explicit Player (AudioDocument& d) : doc (d) {}

    void prepareToPlay (int samplesPerBlock, double sampleRate) override;
    void releaseResources() override {}
    void getNextAudioBlock (const juce::AudioSourceChannelInfo&) override;

    void play (juce::int64 startSample, juce::int64 endSample, bool loop);
    void stop() { playing = false; }
    bool isPlaying() const { return playing.load(); }
    void setLooping (bool l) { looping = l; }
    double getPos() const { return pos.load(); }

    // plugin de efecto
    void setPlugin (std::unique_ptr<juce::AudioPluginInstance> p);
    juce::AudioPluginInstance* getPlugin() const { return plugin.get(); }
    bool processOffline (juce::AudioBuffer<float>& stereo, double sourceRate);

    double getDeviceRate() const { return deviceSR; }
    int getDeviceBlock() const { return deviceBlock; }

private:
    AudioDocument& doc;

    std::atomic<bool> playing { false };
    std::atomic<bool> looping { false };
    std::atomic<double> pos { 0.0 };
    std::atomic<juce::int64> startPos { 0 }, endPos { 0 };

    double deviceSR = 44100.0;
    int deviceBlock = 512;

    juce::CriticalSection pluginLock;
    std::unique_ptr<juce::AudioPluginInstance> plugin;
};
