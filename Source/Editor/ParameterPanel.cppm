export module KitCat.Editor:ParameterPanel;

import "JuceKit/JuceInterface.h";
import JuceKit.Core;
import KitCat.Processor;
import std;

import :SectionBar;

/*
    ParameterPanel edits how Kit-Cat divides recordings, finds sounds similar to the input and
    plays them. Changing the length of the pieces or their positions on the map requires a new
    analysis. Changing how strongly pitch influences the match can use the current recordings
    immediately. The controls follow the saved settings during undo and when opening a patch.
*/

export class ParameterPanel : public KitUI::Bar, private juce::ValueTree::Listener
{
public:
    ParameterPanel (juce::ValueTree settings, juce::UndoManager& undoManager);

    void resized () override;

    enum class Section { Analysis, LiveMatching, Playback };

    void openSection (std::optional<Section> section);

    [[nodiscard]] std::optional<Section> shownSection () const { return shown; }
    [[nodiscard]] Section                lastSection  () const { return lastShown; }

    KitUI::PanelResizer resizer;

    SectionBar sectionBar;

    std::function<void()> onSectionChanged;

    static constexpr int sectionBarWidth       = KitUI::Theme::barHeight;
    static constexpr int sectionGap            = KitUI::Theme::windowGutter;
    static constexpr int narrowestSectionWidth = 164;
    static constexpr int closedWidth           = KitUI::PanelResizer::thickness + sectionBarWidth;
    static constexpr int narrowestWidth        = closedWidth + sectionGap + narrowestSectionWidth + KitUI::Theme::windowGutter;
    static constexpr int defaultWidth          = 284;
    static constexpr int maximumWidth          = 324;
    static constexpr int captionWidth          = 92;
    static constexpr int toggleWidth           = 40;
    static constexpr int sectionInset          = 8;
    static constexpr int wheelScrollDistance   = 224;

private:
    struct SectionView;

    void paintOverBar             (juce::Graphics& graphics) override;
    void mouseWheelMove           (const juce::MouseEvent& event, const juce::MouseWheelDetails& wheel) override;
    void valueTreePropertyChanged (juce::ValueTree& tree, const juce::Identifier& property) override;

    void addAnalysisRows     ();
    void addLiveMatchingRows ();
    void configureSection    (SectionView& view, const juce::String& heading, KitUI::IconButton& icon);

    void addSelectorRow (SectionView& view, const juce::String& caption, KitUI::ItemSelector& selector, const juce::Identifier& id);
    void addNumberRow   (SectionView& view, const juce::String& caption, const juce::Identifier& id, const juce::String& tooltip = {});

    void showChoice     (const juce::Identifier& id);
    void writeParameter (const juce::Identifier& id, float value);

    [[nodiscard]] int   placeSection   (juce::Rectangle<int> bounds);
    [[nodiscard]] float parameterValue (const juce::Identifier& id) const;

    struct SectionView
    {
        const Section section;

        KitUI::CaptionLabel heading {};

        KitUI::PropertyPanel rows {};
    };

    juce::ValueTree settings;

    juce::UndoManager& undoManager;

    juce::Component content;

    SectionView analysisView     { Section::Analysis };
    SectionView liveMatchingView { Section::LiveMatching };
    SectionView playbackView     { Section::Playback };

    KitUI::ItemSelector slicingModeSelector { undoManager };
    KitUI::ItemSelector metricSelector { undoManager };

    KitUI::ToggleSwitch liveMatchingSwitch;

    std::vector<std::unique_ptr<KitUI::ValueEditor>> numberEditors;

    std::optional<Section> shown     = Section::Analysis;
    Section                lastShown = Section::Analysis;

    juce::Rectangle<int> shownBounds;

    int scrollOffset  = 0;
    int contentHeight = 0;

    JuceKit::TreeWatcher settingsWatcher { *this, settings };
};
