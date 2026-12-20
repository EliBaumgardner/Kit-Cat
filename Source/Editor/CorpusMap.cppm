export module KitCat.Editor:CorpusMap;

import "Libraries/JuceInterface.h";
import KitCat.Analysis;
import std;

/*
    CorpusMap draws a corpus as a map the user plays with the mouse or the keyboard. Each slice of a
    CorpusAnalysis::Result is a dot at its map position, coloured by where it sits (sliceColour).
    The live input's puck and a fading ring on each slice just played show what live matching is
    doing. The map holds the corpus by shared_ptr, so the corpus stays alive while the map draws it.

    Pressing or dragging plays the nearest dot through onSlicePicked. Pressing a dot also calls
    onSliceSelected, but the map never selects by itself: KitCatAudioProcessorEditor shows
    MappingSession's choice through showSelection. The arrow keys move focusedSlice to the nearest
    slice in that direction, and Return or Space presses it, which also gives screen readers a press
    action.

    Every dot and the puck go through mapToScreen, so panning and zooming keep the dots and the pick
    radius at their on-screen size. The background is plain, with no grid, since the map's axes
    carry no units and a grid would only drift under the zoom. While an analysis runs the state is
    Frozen: the dots turn grey and the map plays nothing.
*/

export class CorpusMap : public juce::Component
{
public:
    enum class MapState;

    CorpusMap();

    void paint (juce::Graphics& graphics) override;

    void mouseMove        (const juce::MouseEvent& event) override;
    void mouseDrag        (const juce::MouseEvent& event) override;
    void mouseExit        (const juce::MouseEvent& event) override;
    void mouseDown        (const juce::MouseEvent& event) override;
    void mouseDoubleClick (const juce::MouseEvent& event) override;
    void mouseWheelMove   (const juce::MouseEvent& event, const juce::MouseWheelDetails& wheel) override;
    void mouseMagnify     (const juce::MouseEvent& event, float scaleFactor) override;

    bool keyPressed (const juce::KeyPress& key) override;

    std::unique_ptr<juce::AccessibilityHandler> createAccessibilityHandler () override;

    void showCorpus    (std::shared_ptr<const CorpusAnalysis::Result> newCorpus, MapState newState);
    void showSelection (int sliceIndex);
    void setLivePuck   (juce::Point<float> position, float rms, bool active);
    void flashSlice    (int sliceIndex);
    void updateFlashes ();

    [[nodiscard]] juce::Colour sliceColour   (int sliceIndex) const;
    [[nodiscard]] juce::String describeSlice (int sliceIndex) const;

    enum class MapState
    {
        Playable,
        Frozen
    };

    std::function<void(int sliceIndex)> onSlicePicked;
    std::function<void(int sliceIndex)> onSliceSelected;

    MapState state = MapState::Playable;

    int selectedSlice = -1;
    int focusedSlice  = -1;

    static constexpr float dotDiameter         = 6.0f;
    static constexpr float hoveredDotDiameter  = 11.0f;
    static constexpr float cursorDiameter      = 8.0f;
    static constexpr float cursorStrokeWidth   = 1.5f;
    static constexpr float margin              = 12.0f;
    static constexpr float pickRadius          = 20.0f;
    static constexpr float minimumZoom         = 0.5f;
    static constexpr float maximumZoom         = 40.0f;

    static constexpr int loadingSpinnerSize = 40;

private:
    void paintLivePuck (juce::Graphics& graphics, const juce::AffineTransform& toScreen);
    void paintSlices   (juce::Graphics& graphics, const juce::AffineTransform& toScreen);
    void paintRings    (juce::Graphics& graphics, int sliceIndex, juce::Point<float> centre, float diameter);
    void pressSlice    (int sliceIndex);
    void moveFocus     (juce::Point<float> direction);

    [[nodiscard]] juce::AffineTransform mapToScreen () const;

    [[nodiscard]] int nearestSlice (juce::Point<float> position) const;
    [[nodiscard]] int sliceAhead   (juce::Point<float> direction) const;
    [[nodiscard]] int sliceCount   () const noexcept;

    struct FocusedSliceValue : public juce::AccessibilityTextValueInterface
    {
        explicit FocusedSliceValue(CorpusMap& map);

        bool         isReadOnly              () const override;
        juce::String getCurrentValueAsString () const override;
        void         setValueAsString        (const juce::String& newValue) override;

        CorpusMap& map;
    };

    std::shared_ptr<const CorpusAnalysis::Result> corpus;

    std::optional<juce::Point<float>> cursorPosition;
    std::optional<juce::Point<float>> livePuckPosition;

    float livePuckRms = 0.0f;

    bool livePuckActive = false;

    std::vector<float> sliceFlashes;

    ArsNovaUI::PanZoom view { minimumZoom, maximumZoom };

    int hoveredSlice = -1;
    int playedSlice  = -1;

    static constexpr float selectionRingOffset = 8.0f;
    static constexpr float focusRingOffset     = 16.0f;
    static constexpr float asideWeight         = 2.0f;

    static constexpr float flashFinishedLevel   = 0.01f;
    static constexpr float flashRingGrowth      = 14.0f;
    static constexpr float flashRingAlpha       = 0.8f;
    static constexpr float flashRingStrokeWidth = 1.5f;
    static constexpr float flashDecay           = 0.82f;

    static constexpr float frozenDotAlpha = 0.4f;

    static constexpr float puckHaloBaseDiameter  = 14.0f;
    static constexpr float puckHaloRmsScale      = 60.0f;
    static constexpr float puckHaloMaximumGrowth = 30.0f;
    static constexpr float puckHaloBaseAlpha     = 0.25f;
    static constexpr float puckHaloAlphaRange    = 0.4f;
    static constexpr float puckHaloAlphaRmsScale = 4.0f;
    static constexpr float puckStrokeWidth       = 1.2f;

    static constexpr float minimumSaturation       = 0.25f;
    static constexpr float saturationRange         = 0.65f;
    static constexpr float saturationDistanceScale = 2.0f;
    static constexpr float sliceBrightness         = 0.95f;
};
