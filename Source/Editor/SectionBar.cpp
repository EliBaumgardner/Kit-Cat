module KitCat.Editor;

namespace
{
    KitUI::Icon strokedIcon(std::initializer_list<const char*> pathData)
    {
        juce::Path glyph;

        for (const char* data : pathData) {
            glyph.addPath(juce::Drawable::parseSVGPath(data));
        }

        KitUI::Icon icon;

        icon.layers = { { glyph, KitUI::GlyphPaint::Stroked } };

        return icon;
    }
}

SectionBar::SectionBar()
    : KitUI::Bar(Orientation::Vertical, iconInsetRatio)
{
    waveformGlyph   = strokedIcon({ "M4 10v4", "M8 6v12", "M12 3v18", "M16 7v10", "M20 10v4" });
    microphoneGlyph = strokedIcon({ "M9 6a3 3 0 0 1 6 0v5a3 3 0 0 1-6 0z", "M5.5 11a6.5 6.5 0 0 0 13 0", "M12 17.5V21", "M8.5 21h7" });
    speakerGlyph    = strokedIcon({ "M4 9.5h3.5L12 5.5v13l-4.5-4H4z", "M15.5 9.5a3.5 3.5 0 0 1 0 5", "M18 7a7 7 0 0 1 0 10" });

    analysisIcon    .icon = &waveformGlyph;
    liveMatchingIcon.icon = &microphoneGlyph;
    playbackIcon    .icon = &speakerGlyph;

    analysisIcon    .setTooltip("Analysis");
    liveMatchingIcon.setTooltip("Live input matching");
    playbackIcon    .setTooltip("Playback");

    analysisIcon    .setTitle("Analysis");
    liveMatchingIcon.setTitle("Live input matching");
    playbackIcon    .setTitle("Playback");

    markedIcons = { &analysisIcon, &liveMatchingIcon, &playbackIcon };
    markerEdge  = MarkerEdge::Right;

    addAndMakeVisible(analysisIcon);
    addAndMakeVisible(liveMatchingIcon);
    addAndMakeVisible(playbackIcon);
}

void SectionBar::resized()
{
    const juce::Rectangle<int> content = getContentBounds();

    const int iconHeight = juce::roundToInt(content.getWidth() * KitUI::Theme::buttonAspectRatio);

    const KitUI::Bar::Group icons { { &analysisIcon, iconHeight }, { &liveMatchingIcon, iconHeight }, { &playbackIcon, iconHeight } };

    KitUI::Bar::Layout layout;

    layout.start        = { icons };
    layout.startPadding = KitUI::Theme::windowGutter - content.getY();
    layout.itemGap      = juce::roundToInt(content.getWidth() * KitUI::Theme::iconGapRatio);

    placeLayout(layout);
}
