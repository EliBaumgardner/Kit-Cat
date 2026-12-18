#include "Editor/CorpusMap.h"

#include <ArsNovaUI/Theme/CustomLookAndFeel.h>

#include <algorithm>
#include <cmath>
#include <limits>

CorpusMap::CorpusMap()
{
    setMouseCursor(juce::MouseCursor::NoCursor);
    setWantsKeyboardFocus(true);
    setTitle("Corpus map");
    setDescription("Each dot is a slice; similar slices sit close together. Arrow keys move between slices, Return plays and selects one.");
}

void CorpusMap::paint(juce::Graphics& graphics)
{
    ArsNovaUI::CustomLookAndFeel& lookAndFeel = ArsNovaUI::CustomLookAndFeel::get(*this);

    const juce::AffineTransform toScreen = mapToScreen();

    ArsNovaUI::CanvasGrid grid;

    grid.bounds         = getLocalBounds().toFloat();
    grid.modelTransform = view.transform().inverted();
    grid.viewTransform  = view.transform();
    grid.spacing        = gridSpacing;
    grid.visible        = true;

    lookAndFeel.drawCanvas(graphics, grid);

    if (corpus != nullptr) {
        paintSlices(graphics, toScreen);
    }

    if (state == MapState::Frozen) {
        const juce::Rectangle<int> spinner = getLocalBounds().withSizeKeepingCentre(loadingSpinnerSize, loadingSpinnerSize);

        lookAndFeel.drawSpinningWaitAnimation(graphics, lookAndFeel.accentColour, spinner.getX(), spinner.getY(), spinner.getWidth(), spinner.getHeight());
    }

    if (livePuckActive && livePuckPosition.has_value()) {
        paintLivePuck(graphics, toScreen);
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

    pressSlice(playedSlice);
}

void CorpusMap::mouseDoubleClick(const juce::MouseEvent& event)
{
    view.zoom        = 1.0f;
    view.translation = {};
    hoveredSlice     = nearestSlice(event.position);

    repaint();
}

void CorpusMap::mouseWheelMove(const juce::MouseEvent& event, const juce::MouseWheelDetails& wheel)
{
    view.scroll(wheel, event.mods.isShiftDown(), event.position);

    hoveredSlice = nearestSlice(event.position);

    repaint();
}

void CorpusMap::mouseMagnify(const juce::MouseEvent& event, float scaleFactor)
{
    view.zoomBy(scaleFactor, event.position);

    hoveredSlice = nearestSlice(event.position);

    repaint();
}

bool CorpusMap::keyPressed(const juce::KeyPress& key)
{
    const int code = key.getKeyCode();

    juce::Point<float> direction;

    if (code == juce::KeyPress::leftKey) {
        direction = { -1.0f, 0.0f };
    }

    if (code == juce::KeyPress::rightKey) {
        direction = { 1.0f, 0.0f };
    }

    if (code == juce::KeyPress::downKey) {
        direction = { 0.0f, -1.0f };
    }

    if (code == juce::KeyPress::upKey) {
        direction = { 0.0f, 1.0f };
    }

    if (! direction.isOrigin()) {
        moveFocus(direction);

        return true;
    }

    if (code == juce::KeyPress::returnKey || code == juce::KeyPress::spaceKey) {
        pressSlice(focusedSlice);

        return true;
    }

    return false;
}

std::unique_ptr<juce::AccessibilityHandler> CorpusMap::createAccessibilityHandler()
{
    juce::AccessibilityActions actions;

    juce::AccessibilityHandler::Interfaces interfaces { std::make_unique<FocusedSliceValue>(*this) };

    actions.addAction(juce::AccessibilityActionType::press, [this] { pressSlice(focusedSlice); });

    return std::make_unique<juce::AccessibilityHandler>(*this, juce::AccessibilityRole::group, std::move(actions), std::move(interfaces));
}

void CorpusMap::showCorpus(std::shared_ptr<const CorpusAnalysis::Result> newCorpus, MapState newState)
{
    if (newCorpus != corpus) {
        focusedSlice = -1;

        sliceFlashes.clear();
    }

    corpus = std::move(newCorpus);
    state  = newState;

    repaint();
}

void CorpusMap::showSelection(int sliceIndex)
{
    selectedSlice = -1;

    if (sliceIndex >= 0 && sliceIndex < sliceCount()) {
        selectedSlice = sliceIndex;
    }

    repaint();
}

void CorpusMap::setLivePuck(juce::Point<float> position, float rms, bool active)
{
    if (livePuckActive && ! active) {
        repaint();
    }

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

    const float angle    = std::atan2(offsetFromMiddle.y, offsetFromMiddle.x) + juce::MathConstants<float>::pi;
    const float distance = std::min(1.0f, offsetFromMiddle.getDistanceFromOrigin() * saturationDistanceScale);

    const float hue        = angle / juce::MathConstants<float>::twoPi;
    const float saturation = minimumSaturation + saturationRange * distance;

    return juce::Colour::fromHSV(hue, saturation, sliceBrightness, 1.0f);
}

juce::String CorpusMap::describeSlice(int sliceIndex) const
{
    if (sliceIndex < 0 || sliceIndex >= sliceCount()) {
        return "No slice";
    }

    const CorpusAnalysis::Slice& slice = corpus->slices[static_cast<size_t>(sliceIndex)];

    const juce::String sampleNumber = juce::String(static_cast<juce::int64>(sliceIndex) + 1);
    const juce::String fileName     = corpus->files[slice.fileIndex].getFileName();
    const juce::String startTime    = juce::String(static_cast<double>(slice.sound.startSample) / corpus->sampleRate, 2);

    return "Sample #" + sampleNumber + " from " + fileName + " at " + startTime + " s";
}

void CorpusMap::paintLivePuck(juce::Graphics& graphics, const juce::AffineTransform& toScreen)
{
    ArsNovaUI::CustomLookAndFeel& lookAndFeel = ArsNovaUI::CustomLookAndFeel::get(*this);

    const juce::Point<float> puckCentre = livePuckPosition->transformedBy(toScreen);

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

void CorpusMap::paintSlices(juce::Graphics& graphics, const juce::AffineTransform& toScreen)
{
    for (size_t sliceIndex = 0; sliceIndex < corpus->slices.size(); ++sliceIndex) {
        const CorpusAnalysis::Slice& slice = corpus->slices[sliceIndex];

        const int sliceNumber = static_cast<int>(sliceIndex);

        const juce::Point<float> centre = slice.position.transformedBy(toScreen);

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

        paintRings(graphics, sliceNumber, centre, diameter);
    }
}

void CorpusMap::paintRings(juce::Graphics& graphics, int sliceIndex, juce::Point<float> centre, float diameter)
{
    ArsNovaUI::CustomLookAndFeel& lookAndFeel = ArsNovaUI::CustomLookAndFeel::get(*this);

    const size_t flashIndex = static_cast<size_t>(sliceIndex);

    const float selectionDiameter = diameter + selectionRingOffset;
    const float focusDiameter     = diameter + focusRingOffset;

    const juce::Rectangle<float> selectionBounds = juce::Rectangle<float>(selectionDiameter, selectionDiameter).withCentre(centre);
    const juce::Rectangle<float> focusBounds     = juce::Rectangle<float>(focusDiameter, focusDiameter).withCentre(centre);

    if (state == MapState::Playable && sliceIndex == selectedSlice) {
        graphics.setColour(lookAndFeel.selectionRingColour);
        graphics.drawEllipse(selectionBounds, ArsNovaUI::Theme::selectionRingWidth);
    }

    if (state == MapState::Playable && sliceIndex == focusedSlice && hasKeyboardFocus(false)) {
        graphics.setColour(lookAndFeel.accentColour);
        graphics.drawEllipse(focusBounds, ArsNovaUI::Theme::selectionRingWidth);
    }

    if (flashIndex < sliceFlashes.size() && sliceFlashes[flashIndex] > flashFinishedLevel) {
        const float flash        = sliceFlashes[flashIndex];
        const float haloDiameter = diameter + flash * flashRingGrowth;
        const float haloAlpha    = flash * flashRingAlpha;

        const juce::Colour haloColour = lookAndFeel.textColour.withAlpha(haloAlpha);

        const juce::Rectangle<float> haloBounds = juce::Rectangle<float>(haloDiameter, haloDiameter).withCentre(centre);

        graphics.setColour(haloColour);
        graphics.drawEllipse(haloBounds, flashRingStrokeWidth);
    }
}

void CorpusMap::pressSlice(int sliceIndex)
{
    if (sliceIndex < 0 || sliceIndex >= sliceCount() || state == MapState::Frozen) {
        return;
    }

    focusedSlice = sliceIndex;

    if (onSlicePicked != nullptr) {
        onSlicePicked(sliceIndex);
    }

    if (onSliceSelected != nullptr) {
        onSliceSelected(sliceIndex);
    }

    repaint();
}

void CorpusMap::moveFocus(juce::Point<float> direction)
{
    const int count = sliceCount();

    if (count == 0 || state == MapState::Frozen) {
        return;
    }

    if (focusedSlice < 0 || focusedSlice >= count) {
        focusedSlice = std::max(0, selectedSlice);
    } else if (const int ahead = sliceAhead(direction); ahead >= 0) {
        focusedSlice = ahead;
    }

    if (auto* handler = getAccessibilityHandler()) {
        handler->notifyAccessibilityEvent(juce::AccessibilityEvent::valueChanged);
    }

    repaint();
}

juce::AffineTransform CorpusMap::mapToScreen() const
{
    const juce::Rectangle<float> area = getLocalBounds().toFloat().reduced(margin);

    const juce::AffineTransform toArea = juce::AffineTransform::scale(area.getWidth(), -area.getHeight()).translated(area.getX(), area.getBottom());

    return toArea.followedBy(view.transform());
}

int CorpusMap::nearestSlice(juce::Point<float> position) const
{
    const juce::AffineTransform toScreen = mapToScreen();

    int nearest = -1;

    float nearestDistance = pickRadius;

    if (corpus == nullptr || state == MapState::Frozen) {
        return nearest;
    }

    for (size_t sliceIndex = 0; sliceIndex < corpus->slices.size(); ++sliceIndex) {
        const juce::Point<float> centre = corpus->slices[sliceIndex].position.transformedBy(toScreen);

        const float distance = position.getDistanceFrom(centre);

        if (distance < nearestDistance) {
            nearest         = static_cast<int>(sliceIndex);
            nearestDistance = distance;
        }
    }

    return nearest;
}

int CorpusMap::sliceAhead(juce::Point<float> direction) const
{
    const juce::Point<float> from = corpus->slices[static_cast<size_t>(focusedSlice)].position;

    int   best      = -1;
    float bestScore = std::numeric_limits<float>::max();

    for (int index = 0; index < sliceCount(); ++index) {
        const juce::Point<float> offset = corpus->slices[static_cast<size_t>(index)].position - from;

        const float ahead = offset.x * direction.x + offset.y * direction.y;
        const float aside = std::abs(offset.x * direction.y - offset.y * direction.x);
        const float score = ahead + asideWeight * aside;

        if (index != focusedSlice && ahead > 0.0f && score < bestScore) {
            best      = index;
            bestScore = score;
        }
    }

    return best;
}

int CorpusMap::sliceCount() const noexcept
{
    if (corpus == nullptr) {
        return 0;
    }

    return static_cast<int>(corpus->slices.size());
}

CorpusMap::FocusedSliceValue::FocusedSliceValue(CorpusMap& map)
    : map(map)
{
}

bool CorpusMap::FocusedSliceValue::isReadOnly() const
{
    return true;
}

juce::String CorpusMap::FocusedSliceValue::getCurrentValueAsString() const
{
    return map.describeSlice(map.focusedSlice);
}

void CorpusMap::FocusedSliceValue::setValueAsString(const juce::String& newValue)
{
    juce::ignoreUnused(newValue);
}
