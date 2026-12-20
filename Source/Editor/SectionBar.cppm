export module KitCat.Editor:SectionBar;

import "Libraries/JuceInterface.h";
import std;

/*
    SectionBar is the slim column of icons down the left side of ParameterPanel, as SequenceTree's
    MenuBar runs beside its menus. Each icon stands for one of the panel's sections: a waveform for
    Analysis, a microphone for Live input matching and a speaker for Playback. The open section's
    icon is selected and carries an accent marker on the edge that faces the section.

    SectionBar holds no logic. ParameterPanel assigns each icon's onClick and sets which one is
    selected. The glyphs are drawn here on ArsNovaUI's 24-unit icon grid, because ArsNovaUI's
    IconLibrary has none for these sections.
*/

export class SectionBar : public ArsNovaUI::Bar
{
public:
    SectionBar ();

    void resized () override;

    ArsNovaUI::IconButton analysisIcon;
    ArsNovaUI::IconButton liveMatchingIcon;
    ArsNovaUI::IconButton playbackIcon;

    static constexpr float iconInsetRatio   = 0.167f;
    static constexpr float markerInsetRatio = 0.22f;

private:
    void paintOverBar (juce::Graphics& graphics) override;

    ArsNovaUI::Icon waveformGlyph;
    ArsNovaUI::Icon microphoneGlyph;
    ArsNovaUI::Icon speakerGlyph;
};
