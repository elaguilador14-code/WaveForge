#pragma once
#include <juce_audio_utils/juce_audio_utils.h>
#include "AudioDocument.h"
#include "Player.h"

class WaveformView : public juce::Component,
                     private juce::Timer,
                     private juce::ScrollBar::Listener
{
public:
    WaveformView (AudioDocument&, Player&);
    ~WaveformView() override { stopTimer(); }

    void paint (juce::Graphics&) override;
    void resized() override;
    void mouseDown (const juce::MouseEvent&) override;
    void mouseDrag (const juce::MouseEvent&) override;
    void mouseDoubleClick (const juce::MouseEvent&) override;
    void mouseWheelMove (const juce::MouseEvent&, const juce::MouseWheelDetails&) override;

    void documentChanged();
    bool hasSelection() const { return selStart >= 0 && selEnd > selStart; }
    void getRange (juce::int64& s, juce::int64& e) const;   // seleccion o todo
    void setSelection (juce::int64 s, juce::int64 e);
    void selectAll();
    void clearSelection() { selStart = selEnd = -1; repaint(); }
    juce::int64 getCursor() const { return cursor; }
    void setCursor (juce::int64 c) { cursor = c; repaint(); }

    void zoomIn()  { zoomAround (viewStart + visibleSamples() * 0.5, 0.5); }
    void zoomOut() { zoomAround (viewStart + visibleSamples() * 0.5, 2.0); }
    void zoomAll();
    void zoomToSelection();

private:
    void timerCallback() override;
    void scrollBarMoved (juce::ScrollBar*, double newRangeStart) override;

    juce::Rectangle<int> waveArea() const;
    double visibleSamples() const { return spp * (double) juce::jmax (1, waveArea().getWidth()); }
    double xToSample (float x) const { return viewStart + (double) x * spp; }
    float sampleToX (double s) const { return (float) ((s - viewStart) / spp); }
    void zoomAround (double anchorSample, double factor);
    void clampView();
    void updateScrollBar();

    AudioDocument& doc;
    Player& player;
    juce::ScrollBar scrollBar { false };

    double viewStart = 0.0;
    double spp = 256.0;   // muestras por pixel
    juce::int64 selStart = -1, selEnd = -1, anchor = 0, cursor = 0;
};
