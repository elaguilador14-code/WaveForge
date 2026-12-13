#include "WaveformView.h"

using namespace juce;

WaveformView::WaveformView (AudioDocument& d, Player& p) : doc (d), player (p)
{
    addAndMakeVisible (scrollBar);
    scrollBar.addListener (this);
    scrollBar.setAutoHide (false);
    startTimerHz (30);
}

Rectangle<int> WaveformView::waveArea() const
{
    auto r = getLocalBounds();
    r.removeFromTop (22);
    r.removeFromBottom (16);
    return r;
}

void WaveformView::resized()
{
    scrollBar.setBounds (getLocalBounds().removeFromBottom (16));
    clampView();
    updateScrollBar();
}

void WaveformView::clampView()
{
    const double total = (double) jmax<int64> (1, doc.length());
    const double w = (double) jmax (1, waveArea().getWidth());
    spp = jlimit (0.25, jmax (0.25, total / w), spp);
    viewStart = jlimit (0.0, jmax (0.0, total - spp * w), viewStart);
}

void WaveformView::updateScrollBar()
{
    const double total = (double) jmax<int64> (1, doc.length());
    scrollBar.setRangeLimits (0.0, total);
    scrollBar.setCurrentRange (viewStart, jmin (total, visibleSamples()), dontSendNotification);
}

void WaveformView::scrollBarMoved (ScrollBar*, double newStart)
{
    viewStart = newStart;
    clampView();
    repaint();
}

void WaveformView::documentChanged()
{
    const int64 len = doc.length();
    if (selEnd > len) selEnd = len;
    if (selStart >= selEnd) selStart = selEnd = -1;
    cursor = jlimit<int64> (0, len, cursor);
    clampView();
    updateScrollBar();
    repaint();
}

void WaveformView::zoomAll()
{
    viewStart = 0.0;
    spp = 1e12;
    clampView();
    updateScrollBar();
    repaint();
}

void WaveformView::zoomToSelection()
{
    if (! hasSelection()) return;
    viewStart = (double) selStart;
    spp = (double) (selEnd - selStart) / (double) jmax (1, waveArea().getWidth());
    clampView();
    updateScrollBar();
    repaint();
}

void WaveformView::zoomAround (double anchorSample, double factor)
{
    const double frac = (anchorSample - viewStart) / jmax (1.0, visibleSamples());
    spp *= factor;
    clampView();
    viewStart = anchorSample - frac * visibleSamples();
    clampView();
    updateScrollBar();
    repaint();
}

void WaveformView::getRange (int64& s, int64& e) const
{
    if (hasSelection()) { s = selStart; e = selEnd; }
    else { s = 0; e = doc.length(); }
}

void WaveformView::setSelection (int64 s, int64 e)
{
    selStart = s;
    selEnd = e;
    repaint();
}

void WaveformView::selectAll()
{
    if (doc.length() > 0)
        setSelection (0, doc.length());
}

void WaveformView::timerCallback()
{
    if (player.isPlaying())
    {
        const double p = player.getPos();
        const double vis = visibleSamples();
        if (p > viewStart + vis || p < viewStart)
        {
            viewStart = p;
            clampView();
            updateScrollBar();
        }
    }
    repaint();
}

void WaveformView::mouseDown (const MouseEvent& e)
{
    grabKeyboardFocus();
    anchor = jlimit<int64> (0, doc.length(), (int64) xToSample ((float) e.x));
    cursor = anchor;
    selStart = selEnd = -1;
    repaint();
}

void WaveformView::mouseDrag (const MouseEvent& e)
{
    const int64 p = jlimit<int64> (0, doc.length(), (int64) xToSample ((float) e.x));
    if (std::abs ((double) (p - anchor)) > spp * 2.0)
    {
        selStart = jmin (anchor, p);
        selEnd = jmax (anchor, p);
    }
    repaint();
}

void WaveformView::mouseDoubleClick (const MouseEvent&)
{
    selectAll();
}

void WaveformView::mouseWheelMove (const MouseEvent& e, const MouseWheelDetails& w)
{
    const float d = (w.deltaY != 0.0f) ? w.deltaY : w.deltaX;
    if (e.mods.isCtrlDown() || e.mods.isCommandDown())
    {
        zoomAround (xToSample ((float) e.x), d > 0 ? 0.8 : 1.25);
    }
    else
    {
        viewStart -= (double) d * visibleSamples() * 0.2;
        clampView();
        updateScrollBar();
        repaint();
    }
}

void WaveformView::paint (Graphics& g)
{
    g.fillAll (Colour (0xff101018));

    auto ruler = getLocalBounds().removeFromTop (22);
    auto wave = waveArea();
    g.setColour (Colour (0xff1a1a24));
    g.fillRect (ruler);

    if (doc.length() == 0)
    {
        g.setColour (Colours::grey);
        g.setFont (Font (FontOptions (16.0f)));
        g.drawText ("Abre un archivo (Ctrl+O) o arrastralo aqui", wave, Justification::centred);
        return;
    }

    const double sr = doc.sampleRate;
    const int W = wave.getWidth();

    // regla de tiempo
    {
        static const double steps[] = { 0.001, 0.002, 0.005, 0.01, 0.02, 0.05, 0.1, 0.2, 0.5,
                                        1, 2, 5, 10, 15, 30, 60, 120, 300, 600, 1800 };
        const double secPerPx = spp / sr;
        double step = steps[19];
        for (double s : steps) if (s / secPerPx >= 90.0) { step = s; break; }

        const double startSec = viewStart / sr;
        const double endSec = (viewStart + visibleSamples()) / sr;
        g.setFont (Font (FontOptions (11.0f)));
        for (double t = std::floor (startSec / step) * step; t <= endSec; t += step)
        {
            const float x = (float) ((t * sr - viewStart) / spp);
            g.setColour (Colours::grey);
            g.drawVerticalLine ((int) x, 14.0f, 22.0f);
            const int m = (int) (t / 60.0);
            const double s = t - m * 60.0;
            g.setColour (Colours::lightgrey);
            g.drawText (step < 1.0 ? String::formatted ("%d:%06.3f", m, s)
                                   : String::formatted ("%d:%02d", m, (int) s),
                        (int) x + 3, 2, 70, 14, Justification::left);
        }
    }

    // forma de onda
    const int numCh = doc.numChannels();
    const int len = (int) doc.length();
    const float laneH = (float) wave.getHeight() / (float) jmax (1, numCh);

    for (int ch = 0; ch < numCh; ++ch)
    {
        const float top = (float) wave.getY() + laneH * (float) ch;
        const float mid = top + laneH * 0.5f;
        g.setColour (Colour (0xff1c1c28));
        g.drawHorizontalLine ((int) mid, (float) wave.getX(), (float) wave.getRight());

        g.setColour (Colour (0xff4fc3f7));
        const float* data = doc.buffer.getReadPointer (ch);
        for (int x = 0; x < W; ++x)
        {
            const double s0 = viewStart + (double) x * spp;
            int i0 = (int) s0;
            int i1 = jmax (i0 + 1, (int) (s0 + spp));
            if (i0 >= len) break;
            i1 = jmin (i1, len);
            const int stride = jmax (1, (i1 - i0) / 48);
            float mn = 1e9f, mx = -1e9f;
            for (int i = i0; i < i1; i += stride)
            {
                mn = jmin (mn, data[i]);
                mx = jmax (mx, data[i]);
            }
            mn = jlimit (-1.0f, 1.0f, mn);
            mx = jlimit (-1.0f, 1.0f, mx);
            const float y1 = mid - mx * laneH * 0.48f;
            const float y2 = mid - mn * laneH * 0.48f;
            g.drawVerticalLine (wave.getX() + x, y1, jmax (y1 + 1.0f, y2));
        }
    }

    // seleccion
    if (hasSelection())
    {
        const float x1 = jmax (0.0f, sampleToX ((double) selStart));
        const float x2 = jmin ((float) W, sampleToX ((double) selEnd));
        if (x2 > x1)
        {
            g.setColour (Colour (0x55ff9a3c));
            g.fillRect (Rectangle<float> (x1, (float) wave.getY(), x2 - x1, (float) wave.getHeight()));
        }
    }

    // cursor
    {
        const float x = sampleToX ((double) cursor);
        if (x >= 0 && x < (float) W)
        {
            g.setColour (Colours::white);
            g.drawVerticalLine ((int) x, (float) wave.getY(), (float) wave.getBottom());
        }
    }

    // cabezal de reproduccion
    if (player.isPlaying())
    {
        const float x = sampleToX (player.getPos());
        if (x >= 0 && x < (float) W)
        {
            g.setColour (Colour (0xffff5a1f));
            g.drawVerticalLine ((int) x, (float) wave.getY(), (float) wave.getBottom());
        }
    }
}
