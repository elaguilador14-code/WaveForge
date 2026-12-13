#include "AudioDocument.h"

using namespace juce;

bool AudioDocument::load (const File& f, AudioFormatManager& fm, String& error)
{
    std::unique_ptr<AudioFormatReader> reader (fm.createReaderFor (f));
    if (reader == nullptr)
    {
        error = "No se pudo abrir el archivo (formato no soportado o danado).";
        return false;
    }
    if (reader->lengthInSamples <= 0 || reader->numChannels == 0)
    {
        error = "El archivo no tiene audio.";
        return false;
    }
    if (reader->lengthInSamples > (int64) 1500000000)
    {
        error = "El archivo es demasiado grande.";
        return false;
    }

    AudioBuffer<float> nb ((int) reader->numChannels, (int) reader->lengthInSamples);
    reader->read (&nb, 0, (int) reader->lengthInSamples, 0, true, true);

    {
        const ScopedLock sl (lock);
        buffer = std::move (nb);
        sampleRate = reader->sampleRate;
    }
    file = f;
    modified = false;
    undoStack.clear();
    redoStack.clear();
    return true;
}

bool AudioDocument::save (const File& f, String& error)
{
    if (buffer.getNumSamples() == 0)
    {
        error = "No hay audio para guardar.";
        return false;
    }

    std::unique_ptr<AudioFormat> fmt;
    if (f.hasFileExtension ("flac"))
        fmt = std::make_unique<FlacAudioFormat>();
    else
        fmt = std::make_unique<WavAudioFormat>();

    f.deleteFile();
    std::unique_ptr<FileOutputStream> out (f.createOutputStream());
    if (out == nullptr)
    {
        error = "No se pudo crear el archivo (revisa los permisos).";
        return false;
    }

    std::unique_ptr<AudioFormatWriter> writer (
        fmt->createWriterFor (out.get(), sampleRate, (unsigned int) buffer.getNumChannels(), 24, {}, 0));
    if (writer == nullptr)
    {
        error = "No se pudo crear el escritor de audio.";
        return false;
    }
    out.release(); // el writer se queda con el stream

    writer->writeFromAudioSampleBuffer (buffer, 0, buffer.getNumSamples());
    writer.reset();

    file = f;
    modified = false;
    return true;
}

void AudioDocument::trimUndo()
{
    const size_t limit = (size_t) 400 * 1024 * 1024;
    auto total = [this]
    {
        size_t t = 0;
        for (auto& b : undoStack) t += bytesOf (b);
        for (auto& b : redoStack) t += bytesOf (b);
        return t;
    };
    while ((undoStack.size() > 1 || ! redoStack.empty()) && total() > limit)
    {
        if (! redoStack.empty()) redoStack.pop_front();
        else undoStack.pop_front();
    }
}

void AudioDocument::pushUndo()
{
    const ScopedLock sl (lock);
    undoStack.push_back (buffer);
    redoStack.clear();
    trimUndo();
    modified = true;
}

bool AudioDocument::undo()
{
    if (undoStack.empty()) return false;
    const ScopedLock sl (lock);
    redoStack.push_back (std::move (buffer));
    buffer = std::move (undoStack.back());
    undoStack.pop_back();
    modified = true;
    return true;
}

bool AudioDocument::redo()
{
    if (redoStack.empty()) return false;
    const ScopedLock sl (lock);
    undoStack.push_back (std::move (buffer));
    buffer = std::move (redoStack.back());
    redoStack.pop_back();
    modified = true;
    return true;
}

AudioBuffer<float> AudioDocument::copyRange (int64 start, int64 end) const
{
    start = jlimit<int64> (0, length(), start);
    end   = jlimit<int64> (start, length(), end);
    const int n = (int) (end - start);
    AudioBuffer<float> out (jmax (1, numChannels()), n);
    for (int ch = 0; ch < numChannels(); ++ch)
        out.copyFrom (ch, 0, buffer, ch, (int) start, n);
    return out;
}

void AudioDocument::deleteRange (int64 start, int64 end)
{
    start = jlimit<int64> (0, length(), start);
    end   = jlimit<int64> (start, length(), end);
    if (end <= start) return;

    const ScopedLock sl (lock);
    const int len = buffer.getNumSamples();
    const int newLen = len - (int) (end - start);
    AudioBuffer<float> nb (buffer.getNumChannels(), jmax (0, newLen));
    for (int ch = 0; ch < buffer.getNumChannels(); ++ch)
    {
        nb.copyFrom (ch, 0, buffer, ch, 0, (int) start);
        nb.copyFrom (ch, (int) start, buffer, ch, (int) end, len - (int) end);
    }
    buffer = std::move (nb);
    modified = true;
}

void AudioDocument::insert (int64 at, const AudioBuffer<float>& clip)
{
    at = jlimit<int64> (0, length(), at);
    const int add = clip.getNumSamples();
    if (add <= 0 || clip.getNumChannels() == 0) return;

    const ScopedLock sl (lock);
    const int len = buffer.getNumSamples();
    AudioBuffer<float> nb (buffer.getNumChannels(), len + add);
    for (int ch = 0; ch < buffer.getNumChannels(); ++ch)
    {
        const int srcCh = jmin (ch, clip.getNumChannels() - 1);
        nb.copyFrom (ch, 0, buffer, ch, 0, (int) at);
        nb.copyFrom (ch, (int) at, clip, srcCh, 0, add);
        nb.copyFrom (ch, (int) at + add, buffer, ch, (int) at, len - (int) at);
    }
    buffer = std::move (nb);
    modified = true;
}

void AudioDocument::silence (int64 start, int64 end)
{
    start = jlimit<int64> (0, length(), start);
    end   = jlimit<int64> (start, length(), end);
    const ScopedLock sl (lock);
    for (int ch = 0; ch < buffer.getNumChannels(); ++ch)
        buffer.clear (ch, (int) start, (int) (end - start));
    modified = true;
}

void AudioDocument::gain (int64 start, int64 end, float g)
{
    start = jlimit<int64> (0, length(), start);
    end   = jlimit<int64> (start, length(), end);
    const ScopedLock sl (lock);
    for (int ch = 0; ch < buffer.getNumChannels(); ++ch)
        buffer.applyGain (ch, (int) start, (int) (end - start), g);
    modified = true;
}

void AudioDocument::ramp (int64 start, int64 end, float g0, float g1)
{
    start = jlimit<int64> (0, length(), start);
    end   = jlimit<int64> (start, length(), end);
    const ScopedLock sl (lock);
    for (int ch = 0; ch < buffer.getNumChannels(); ++ch)
        buffer.applyGainRamp (ch, (int) start, (int) (end - start), g0, g1);
    modified = true;
}

void AudioDocument::reverse (int64 start, int64 end)
{
    start = jlimit<int64> (0, length(), start);
    end   = jlimit<int64> (start, length(), end);
    const ScopedLock sl (lock);
    for (int ch = 0; ch < buffer.getNumChannels(); ++ch)
    {
        auto* d = buffer.getWritePointer (ch);
        std::reverse (d + start, d + end);
    }
    modified = true;
}

void AudioDocument::replaceRange (int64 start, const AudioBuffer<float>& src)
{
    start = jlimit<int64> (0, length(), start);
    const int n = (int) jmin<int64> (src.getNumSamples(), length() - start);
    if (n <= 0) return;
    const ScopedLock sl (lock);
    for (int ch = 0; ch < buffer.getNumChannels(); ++ch)
        buffer.copyFrom (ch, (int) start, src, jmin (ch, src.getNumChannels() - 1), 0, n);
    modified = true;
}

float AudioDocument::peak (int64 start, int64 end) const
{
    start = jlimit<int64> (0, length(), start);
    end   = jlimit<int64> (start, length(), end);
    float p = 0.f;
    for (int ch = 0; ch < buffer.getNumChannels(); ++ch)
        p = jmax (p, buffer.getMagnitude (ch, (int) start, (int) (end - start)));
    return p;
}
