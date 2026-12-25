export module KitCat.Editor:SectionBar;

import "JuceKit/JuceInterface.h";
import JuceKit.Core;
import std;

/*
    SectionBar lets the user choose the analysis, live matching or playback controls in
    ParameterPanel. Clicking the active icon again hides the controls but leaves the icons in
    place. The user can see more of the map and reopen any section with one click.
*/

export class SectionBar : public KitUI::Bar
{
public:
    SectionBar ();

    void resized () override;

    KitUI::IconButton analysisIcon;
    KitUI::IconButton liveMatchingIcon;
    KitUI::IconButton playbackIcon;

    static constexpr float iconInsetRatio = 0.167f;

private:
    KitUI::Icon waveformGlyph;
    KitUI::Icon microphoneGlyph;
    KitUI::Icon speakerGlyph;
};
