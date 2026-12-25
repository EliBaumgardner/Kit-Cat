export module KitCat.Editor:SectionBar;

import "JuceKit/JuceInterface.h";
import JuceKit.Core;
import std;

/*
    SectionBar is the strip of icons that lets the user switch between analysis, live matching and
    playback controls. Choosing the open section again hides its controls. The strip stays visible
    so the user can reopen any section directly from the map.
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
