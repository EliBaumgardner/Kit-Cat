#pragma once

#include "Analysis/CorpusAnalysis.h"

#include <juce_gui_basics/juce_gui_basics.h>

#include <functional>
#include <memory>
#include <optional>
#include <vector>

/*
    The map of a corpus: a component that draws every slice of a CorpusAnalysis::Result as a dot at
    its map position, coloured by where it sits, with the live input's puck and a fading ring
    around each slice the live engine just played. It holds the corpus by shared_ptr, so the
    corpus it draws lives as long as it does.

    The dot nearest the mouse, within pickRadius, is drawn larger; pressing or dragging plays it
    through onSlicePicked, once for each dot passed over. Scrolling pans, Shift+scroll or a pinch
    zooms around the cursor, and a double-click shows the whole map again. setLivePuck and
    flashSlice take what the editor drained from AudioUIBridge, and updateFlashes, called each
    frame, fades the rings and repaints. While state is Frozen the dots turn grey, a spinner shows
    and the mouse plays nothing.

    KitCatAudioProcessorEditor sets corpus and state when CorpusLoader changes, and connects
    onSlicePicked to SlicePlayer::push.
*/

class CorpusMap : public juce::Component
{
public:
    CorpusMap();

    void paint (juce::Graphics& g) override;

    void mouseMove        (const juce::MouseEvent& event) override;
    void mouseDrag        (const juce::MouseEvent& event) override;
    void mouseExit        (const juce::MouseEvent& event) override;
    void mouseDown        (const juce::MouseEvent& event) override;
    void mouseDoubleClick (const juce::MouseEvent& event) override;
    void mouseWheelMove   (const juce::MouseEvent& event, const juce::MouseWheelDetails& wheel) override;
    void mouseMagnify     (const juce::MouseEvent& event, float scaleFactor) override;

    void setLivePuck   (juce::Point<float> position, float rms, bool active);
    void flashSlice    (int sliceIndex);
    void updateFlashes ();

    enum class MapState
    {
        Playable,
        Frozen
    };

    std::shared_ptr<const CorpusAnalysis::Result> corpus;

    std::function<void(int sliceIndex)> onSlicePicked;
    std::function<void(int sliceIndex)> onSliceSelected;

    juce::Colour getSliceColour   (int sliceIndex) const;
    void         setSelectedSlice (int sliceIndex);
    int          getSelectedSlice () const { return selectedSlice; }

    MapState state = MapState::Playable;

    static constexpr float dotDiameter         = 6.0f;
    static constexpr float hoveredDotDiameter  = 11.0f;
    static constexpr float cursorDiameter      = 8.0f;
    static constexpr float cursorStrokeWidth   = 1.5f;
    static constexpr float gridSpacing         = 24.0f;
    static constexpr float margin              = 12.0f;
    static constexpr float pickRadius          = 20.0f;
    static constexpr float minimumZoom         = 0.5f;
    static constexpr float maximumZoom         = 40.0f;
    static constexpr float wheelZoomStep       = 0.15f;
    static constexpr float wheelScrollDistance = 100.0f;

    static constexpr int loadingSpinnerSize = 40;

private:
    int nearestSlice (juce::Point<float> position) const;

    std::optional<juce::Point<float>> cursorPosition;
    std::optional<juce::Point<float>> livePuckPosition;

    float livePuckRms = 0.0f;
    float zoom        = 1.0f;

    bool livePuckActive = false;

    std::vector<float> sliceFlashes;

    juce::AffineTransform viewTransform;

    int hoveredSlice  = -1;
    int playedSlice   = -1;
    int selectedSlice = -1;
};
