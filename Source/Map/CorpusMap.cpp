#include "Map/CorpusMap.h"

#include <ArsNovaUI/Theme/CustomLookAndFeel.h>

#include <algorithm>
#include <cmath>

CorpusMap::CorpusMap()
{
    setMouseCursor(juce::MouseCursor::NoCursor);
}

void CorpusMap::paint(juce::Graphics& graphics)
{
    ArsNovaUI::CustomLookAndFeel& lookAndFeel = ArsNovaUI::CustomLookAndFeel::get(*this);

    const juce::Rectangle<float> area = getLocalBounds().toFloat().reduced(margin);

    const juce::AffineTransform mapToScreen = juce::AffineTransform::scale(area.getWidth(), -area.getHeight()).translated(area.getX(), area.getBottom()).followedBy(viewTransform);

    ArsNovaUI::CanvasGrid grid;

    grid.bounds         = getLocalBounds().toFloat();
    grid.modelTransform = viewTransform.inverted();
    grid.viewTransform  = viewTransform;
    grid.spacing        = gridSpacing;
    grid.visible        = true;

    lookAndFeel.drawCanvas(graphics, grid);

    if (corpus != nullptr) {
        paintSlices(graphics, mapToScreen);
    }

    if (state == MapState::Frozen) {
        const juce::Rectangle<int> spinner = getLocalBounds().withSizeKeepingCentre(loadingSpinnerSize, loadingSpinnerSize);

        lookAndFeel.drawSpinningWaitAnimation(graphics, lookAndFeel.accentColour, spinner.getX(), spinner.getY(), spinner.getWidth(), spinner.getHeight());
    }

    if (livePuckActive && livePuckPosition.has_value()) {
        const juce::Point<float> puckCentre = livePuckPosition->transformedBy(mapToScreen);

        const float haloGrowth   = std::clamp(livePuckRms * puckHaloRmsScale, 0.0f, puckHaloMaximumGrowth);
        const float haloLevel    = std::clamp(livePuckRms * puckHaloAlphaRmsScale, 0.0f, 1.0f);
        const float haloDiameter = puckHaloBaseDiameter + haloGrowth;
        const float haloAlpha    = puckHaloBaseAlpha + puckHaloAlphaRange * haloLevel;

        const juce::Colour haloColour = lookAndFeel.accentColour.withAlpha(haloAlpha);

        const juce::Rectangle<float> haloBounds = juce::Rectangle<float>(haloDiameter, haloDiameter).withCentre(puckCentre);
        const juce::Rectangle<float> puckBounds = juce::Rectangle<float>(cursorDiameter, cursorDiameter).withCentre(puckCentre);

        graphics.setColour(haloColour);
        graphics.fillEllipse(haloBounds);
        graphics.setColour(lookAndFeel.accentColour);
        graphics.fillEllipse(puckBounds);
        graphics.setColour(lookAndFeel.onAccentColour);
        graphics.drawEllipse(puckBounds, puckStrokeWidth);
    }

    if (cursorPosition.has_value()) {
        const juce::Rectangle<float> cursorBounds = juce::Rectangle<float>(cursorDiameter, cursorDiameter).withCentre(*cursorPosition);

        graphics.setColour(lookAndFeel.textColour);
        graphics.drawEllipse(cursorBounds, cursorStrokeWidth);
    }
}

void CorpusMap::mouseMove(const juce::MouseEvent& event)
{
    cursorPosition = event.position;
    hoveredSlice   = nearestSlice(event.position);

    repaint();
}

void CorpusMap::mouseDrag(const juce::MouseEvent& event)
{
    cursorPosition = event.position;
    hoveredSlice   = nearestSlice(event.position);

    if (hoveredSlice >= 0 && hoveredSlice != playedSlice && onSlicePicked != nullptr) {
        onSlicePicked(hoveredSlice);
    }

    playedSlice = hoveredSlice;

    repaint();
}

void CorpusMap::mouseExit(const juce::MouseEvent& event)
{
    cursorPosition.reset();
    hoveredSlice = -1;

    repaint();
}

void CorpusMap::mouseDown(const juce::MouseEvent& event)
{
    playedSlice = nearestSlice(event.position);

    if (playedSlice >= 0) {
        selectedSlice = playedSlice;

        if (onSlicePicked != nullptr) {
            onSlicePicked(playedSlice);
        }

        if (onSliceSelected != nullptr) {
            onSliceSelected(playedSlice);
        }

        repaint();
    }
}

void CorpusMap::mouseDoubleClick(const juce::MouseEvent& event)
{
    viewTransform = juce::AffineTransform();
    zoom          = 1.0f;
    hoveredSlice  = nearestSlice(event.position);

    repaint();
}

void CorpusMap::mouseWheelMove(const juce::MouseEvent& event, const juce::MouseWheelDetails& wheel)
{
    float scrollX = wheel.deltaX;
    float scrollY = wheel.deltaY;

    if (wheel.isReversed) {
        scrollX = -wheel.deltaX;
        scrollY = -wheel.deltaY;
    }

    if (event.mods.isShiftDown()) {
        const float newZoom = std::clamp(zoom * (1.0f + scrollY * wheelZoomStep), minimumZoom, maximumZoom);

        viewTransform = viewTransform.followedBy(juce::AffineTransform::scale(newZoom / zoom, newZoom / zoom, event.position.x, event.position.y));
        zoom          = newZoom;
    }
    else {
        viewTransform = viewTransform.translated(-scrollX * wheelScrollDistance, -scrollY * wheelScrollDistance);
    }

    hoveredSlice = nearestSlice(event.position);

    repaint();
}

void CorpusMap::mouseMagnify(const juce::MouseEvent& event, float scaleFactor)
{
    const float newZoom = std::clamp(zoom * scaleFactor, minimumZoom, maximumZoom);

    viewTransform = viewTransform.followedBy(juce::AffineTransform::scale(newZoom / zoom, newZoom / zoom, event.position.x, event.position.y));
    zoom          = newZoom;
    hoveredSlice  = nearestSlice(event.position);

    repaint();
}

void CorpusMap::setLivePuck(juce::Point<float> position, float rms, bool active)
{
    livePuckPosition = position;
    livePuckRms      = rms;
    livePuckActive   = active;
}

void CorpusMap::flashSlice(int sliceIndex)
{
    if (corpus == nullptr || sliceIndex < 0 || sliceIndex >= static_cast<int>(corpus->slices.size())) {
        return;
    }

    if (sliceFlashes.size() != corpus->slices.size()) {
        sliceFlashes.assign(corpus->slices.size(), 0.0f);
    }

    sliceFlashes[static_cast<size_t>(sliceIndex)] = 1.0f;
}

void CorpusMap::updateFlashes()
{
    bool needsRepaint = livePuckActive || state == MapState::Frozen;

    for (float& flash : sliceFlashes) {
        if (flash > flashFinishedLevel) {
            flash        *= flashDecay;
            needsRepaint  = true;

            if (flash <= flashFinishedLevel) {
                flash = 0.0f;
            }
        }
    }

    if (needsRepaint) {
        repaint();
    }
}

juce::Colour CorpusMap::sliceColour(int sliceIndex) const
{
    if (corpus == nullptr || sliceIndex < 0 || static_cast<size_t>(sliceIndex) >= corpus->slices.size()) {
        return juce::Colour();
    }

    const CorpusAnalysis::Slice& slice = corpus->slices[static_cast<size_t>(sliceIndex)];

    const juce::Point<float> offsetFromMiddle = slice.position - CorpusAnalysis::mapCentre;

    const float hue        = (std::atan2(offsetFromMiddle.y, offsetFromMiddle.x) + juce::MathConstants<float>::pi) / juce::MathConstants<float>::twoPi;
    const float saturation = minimumSaturation + saturationRange * std::min(1.0f, offsetFromMiddle.getDistanceFromOrigin() * saturationDistanceScale);

    return juce::Colour::fromHSV(hue, saturation, sliceBrightness, 1.0f);
}

void CorpusMap::paintSlices(juce::Graphics& graphics, const juce::AffineTransform& mapToScreen)
{
    ArsNovaUI::CustomLookAndFeel& lookAndFeel = ArsNovaUI::CustomLookAndFeel::get(*this);

    for (size_t sliceIndex = 0; sliceIndex < corpus->slices.size(); ++sliceIndex) {
        const CorpusAnalysis::Slice& slice = corpus->slices[sliceIndex];

        const int sliceNumber = static_cast<int>(sliceIndex);

        const juce::Point<float> centre = slice.position.transformedBy(mapToScreen);

        float diameter = dotDiameter;

        juce::Colour colour = sliceColour(sliceNumber);

        if (state == MapState::Frozen) {
            colour = colour.withSaturation(0.0f).withMultipliedAlpha(frozenDotAlpha);
        }

        if (state == MapState::Playable && sliceNumber == hoveredSlice) {
            diameter = hoveredDotDiameter;
        }

        const juce::Rectangle<float> dotBounds = juce::Rectangle<float>(diameter, diameter).withCentre(centre);

        graphics.setColour(colour);
        graphics.fillEllipse(dotBounds);

        if (state == MapState::Playable && sliceNumber == selectedSlice) {
            const float ringDiameter = diameter + selectionRingOffset;

            const juce::Rectangle<float> ringBounds = juce::Rectangle<float>(ringDiameter, ringDiameter).withCentre(centre);

            graphics.setColour(lookAndFeel.selectionRingColour);
            graphics.drawEllipse(ringBounds, ArsNovaUI::Theme::selectionRingWidth);
        }

        if (sliceIndex < sliceFlashes.size() && sliceFlashes[sliceIndex] > flashFinishedLevel) {
            const float flash        = sliceFlashes[sliceIndex];
            const float haloDiameter = diameter + flash * flashRingGrowth;
            const float haloAlpha    = flash * flashRingAlpha;

            const juce::Colour haloColour = lookAndFeel.textColour.withAlpha(haloAlpha);

            const juce::Rectangle<float> haloBounds = juce::Rectangle<float>(haloDiameter, haloDiameter).withCentre(centre);

            graphics.setColour(haloColour);
            graphics.drawEllipse(haloBounds, flashRingStrokeWidth);
        }
    }
}

int CorpusMap::nearestSlice(juce::Point<float> position) const
{
    const juce::Rectangle<float> area = getLocalBounds().toFloat().reduced(margin);

    const juce::AffineTransform mapToScreen = juce::AffineTransform::scale(area.getWidth(), -area.getHeight()).translated(area.getX(), area.getBottom()).followedBy(viewTransform);

    int nearest = -1;

    float nearestDistance = pickRadius;

    if (corpus == nullptr || state == MapState::Frozen) {
        return nearest;
    }

    for (size_t sliceIndex = 0; sliceIndex < corpus->slices.size(); ++sliceIndex) {
        const float distance = position.getDistanceFrom(corpus->slices[sliceIndex].position.transformedBy(mapToScreen));

        if (distance < nearestDistance) {
            nearest         = static_cast<int>(sliceIndex);
            nearestDistance = distance;
        }
    }

    return nearest;
}
