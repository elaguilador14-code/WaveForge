#include "Player.h"

using namespace juce;

void Player::prepareToPlay (int samplesPerBlock, double sampleRate)
{
    deviceBlock = samplesPerBlock;
    deviceSR = sampleRate;

    const ScopedLock sl (pluginLock);
    if (plugin != nullptr)
    {
        plugin->setPlayConfigDetails (2, 2, deviceSR, deviceBlock);
        plugin->prepareToPlay (deviceSR, deviceBlock);
    }
}

void Player::play (int64 startSample, int64 endSample, bool loop)
{
    startPos = startSample;
    endPos = endSample;
    looping = loop;
    pos = (double) startSample;
    playing = true;
}

void Player::setPlugin (std::unique_ptr<AudioPluginInstance> p)
{
    std::unique_ptr<AudioPluginInstance> old;
    {
        const ScopedLock sl (pluginLock);
        if (p != nullptr)
        {
            p->enableAllBuses();
            p->setPlayConfigDetails (2, 2, deviceSR, deviceBlock);
            p->prepareToPlay (deviceSR, deviceBlock);
        }
        old = std::move (plugin);
        plugin = std::move (p);
    }
    if (old != nullptr)
        old->releaseResources();
}

void Player::getNextAudioBlock (const AudioSourceChannelInfo& info)
{
    info.clearActiveBufferRegion();
    if (! playing.load())
        return;

    const ScopedTryLock docLock (doc.lock);
    if (! docLock.isLocked())
        return;

    const auto& src = doc.buffer;
    const int srcLen = src.getNumSamples();
    const int srcCh = src.getNumChannels();
    if (srcLen < 2 || srcCh == 0)
    {
        playing = false;
        return;
    }

    const double ratio = doc.sampleRate / deviceSR;
    const int outCh = info.buffer->getNumChannels();
    double p = pos.load();
    const double s0 = (double) startPos.load();
    const double e0 = (double) jmin<int64> (endPos.load(), srcLen - 1);

    for (int i = 0; i < info.numSamples; ++i)
    {
        if (p >= e0)
        {
            if (looping.load() && e0 > s0 + 1.0)
                p = s0;
            else
            {
                playing = false;
                break;
            }
        }

        const int i0 = (int) p;
        const float frac = (float) (p - (double) i0);
        const int i1 = jmin (i0 + 1, srcLen - 1);

        for (int ch = 0; ch < outCh; ++ch)
        {
            const int sc = jmin (ch, srcCh - 1);
            const float a = src.getSample (sc, i0);
            const float b = src.getSample (sc, i1);
            info.buffer->setSample (ch, info.startSample + i, a + (b - a) * frac);
        }
        p += ratio;
    }
    pos = p;

    // efecto en tiempo real
    if (outCh >= 2)
    {
        const ScopedTryLock pl (pluginLock);
        if (pl.isLocked() && plugin != nullptr)
        {
            AudioBuffer<float> view (info.buffer->getArrayOfWritePointers(), 2,
                                     info.startSample, info.numSamples);
            MidiBuffer midi;
            plugin->processBlock (view, midi);
        }
    }
}

bool Player::processOffline (AudioBuffer<float>& buf, double sourceRate)
{
    stop();
    const ScopedLock sl (pluginLock);
    if (plugin == nullptr || buf.getNumChannels() < 2)
        return false;

    const int bs = 1024;
    plugin->releaseResources();
    plugin->setPlayConfigDetails (2, 2, sourceRate, bs);
    plugin->prepareToPlay (sourceRate, bs);

    MidiBuffer midi;
    const int n = buf.getNumSamples();
    for (int p = 0; p < n; p += bs)
    {
        const int num = jmin (bs, n - p);
        AudioBuffer<float> blk (buf.getArrayOfWritePointers(), 2, p, num);
        plugin->processBlock (blk, midi);
        midi.clear();
    }

    plugin->releaseResources();
    plugin->setPlayConfigDetails (2, 2, deviceSR, deviceBlock);
    plugin->prepareToPlay (deviceSR, deviceBlock);
    return true;
}
