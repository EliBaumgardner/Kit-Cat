module KitCat.Editor;

import "Libraries/JuceInterface.h";
import std;

namespace
{
    ArsNovaUI::Icon strokedIcon(std::initializer_list<const char*> pathData)
    {
        juce::Path glyph;

        for (const char* data : pathData) {
            glyph.addPath(juce::Drawable::parseSVGPath(data));
        }

        ArsNovaUI::Icon icon;

        icon.layers = { { glyph, ArsNovaUI::GlyphPaint::Stroked } };

        return icon;
    }
}

SectionBar::SectionBar()
    : ArsNovaUI::Bar(Orientation::Vertical, iconInsetRatio)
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

    addAndMakeVisible(analysisIcon);
    addAndMakeVisible(liveMatchingIcon);
    addAndMakeVisible(playbackIcon);
}

void SectionBar::paintOverBar(juce::Graphics& graphics)
{
    ArsNovaUI::CustomLookAndFeel& lookAndFeel = ArsNovaUI::CustomLookAndFeel::get(*this);

    graphics.setColour(lookAndFeel.accentColour);

    for (const ArsNovaUI::IconButton* icon : { &analysisIcon, &liveMatchingIcon, &playbackIcon }) {
        if (icon->state.isSelected) {
            const juce::Rectangle<float> iconBounds = icon->getBounds().toFloat();

            const float markerInset  = iconBounds.getHeight() * markerInsetRatio;
            const float markerRadius = ArsNovaUI::Theme::selectedMarkerWidth * 0.5f;
            const float markerX      = static_cast<float>(getWidth()) - ArsNovaUI::Theme::selectedMarkerWidth;

            const juce::Rectangle<float> marker = juce::Rectangle<float>(markerX, iconBounds.getY(), ArsNovaUI::Theme::selectedMarkerWidth, iconBounds.getHeight())
                                                      .reduced(0.0f, markerInset);

            graphics.fillRoundedRectangle(marker, markerRadius);
        }
    }
}

void SectionBar::resized()
{
    const juce::Rectangle<int> bounds = getContentBounds();

    const int iconWidth  = bounds.getWidth();
    const int iconHeight = juce::roundToInt(iconWidth * ArsNovaUI::Theme::buttonAspectRatio);
    const int iconGap    = juce::roundToInt(iconWidth * ArsNovaUI::Theme::iconGapRatio);

    int iconY = ArsNovaUI::Theme::windowGutter;

    for (ArsNovaUI::IconButton* icon : { &analysisIcon, &liveMatchingIcon, &playbackIcon }) {
        icon->setBounds(bounds.getX(), iconY, iconWidth, iconHeight);

        iconY += iconHeight + iconGap;
    }
}
