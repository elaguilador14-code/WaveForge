#pragma once
#include <juce_audio_utils/juce_audio_utils.h>
#include <deque>

// Guarda el audio abierto y sabe editarlo, con deshacer/rehacer
class AudioDocument
{
public:
    juce::AudioBuffer<float> buffer;
    double sampleRate = 44100.0;
    juce::File file;
    bool modified = false;
    juce::CriticalSection lock;   // protege el buffer frente al hilo de audio

    juce::int64 length() const   { return buffer.getNumSamples(); }
    int numChannels() const      { return buffer.getNumChannels(); }

    bool load (const juce::File&, juce::AudioFormatManager&, juce::String& error);
    bool save (const juce::File&, juce::String& error);

    // deshacer / rehacer (guarda copias del audio, con tope de memoria)
    void pushUndo();
    bool undo();
    bool redo();
    bool canUndo() const { return ! undoStack.empty(); }
    bool canRedo() const { return ! redoStack.empty(); }

    // ediciones
    juce::AudioBuffer<float> copyRange (juce::int64 start, juce::int64 end) const;
    void deleteRange (juce::int64 start, juce::int64 end);
    void insert (juce::int64 at, const juce::AudioBuffer<float>& clip);
    void silence (juce::int64 start, juce::int64 end);
    void gain (juce::int64 start, juce::int64 end, float g);
    void ramp (juce::int64 start, juce::int64 end, float g0, float g1);
    void reverse (juce::int64 start, juce::int64 end);
    void replaceRange (juce::int64 start, const juce::AudioBuffer<float>& src);
    float peak (juce::int64 start, juce::int64 end) const;

private:
    void trimUndo();
    static size_t bytesOf (const juce::AudioBuffer<float>& b)
    {
        return (size_t) b.getNumChannels() * (size_t) b.getNumSamples() * sizeof (float);
    }

    std::deque<juce::AudioBuffer<float>> undoStack, redoStack;
};
