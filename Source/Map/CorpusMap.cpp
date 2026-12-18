#include "Map/CorpusMap.h"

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

bool CorpusMap::keyPressed(const juce::KeyPress& key)
{
    const int code = key.getKeyCode();

    if (code == juce::KeyPress::leftKey || code == juce::KeyPress::rightKey || code == juce::KeyPress::upKey || code == juce::KeyPress::downKey) {
        const float x = code == juce::KeyPress::leftKey ? -1.0f : (code == juce::KeyPress::rightKey ? 1.0f : 0.0f);
        const float y = code == juce::KeyPress::downKey ? -1.0f : (code == juce::KeyPress::upKey ? 1.0f : 0.0f);

        moveFocus({ x, y });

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
    struct FocusedSliceValue : public juce::AccessibilityTextValueInterface
    {
        explicit FocusedSliceValue(CorpusMap& map) : map(map) {}

        bool         isReadOnly         () const override { return true; }
        juce::String getCurrentValueAsString () const override { return map.describeSlice(map.focusedSlice); }
        void         setValueAsString   (const juce::String&) override {}

        CorpusMap& map;
    };

    juce::AccessibilityActions actions;

    actions.addAction(juce::AccessibilityActionType::press, [this] { pressSlice(focusedSlice); });

    return std::make_unique<juce::AccessibilityHandler>(*this, juce::AccessibilityRole::group, std::move(actions),
                                                        juce::AccessibilityHandler::Interfaces { std::make_unique<FocusedSliceValue>(*this) });
}

void CorpusMap::setCorpus(std::shared_ptr<const CorpusAnalysis::Result> newCorpus)
{
    if (newCorpus != corpus) {
        focusedSlice = -1;

        sliceFlashes.clear();
    }

    corpus = std::move(newCorpus);

    repaint();
}

void CorpusMap::setState(MapState newState)
{
    state = newState;

    repaint();
}

void CorpusMap::setSelectedSlice(int sliceIndex)
{
    selectedSlice = sliceIndex >= 0 && sliceIndex < sliceCount() ? sliceIndex : -1;

    repaint();
}

juce::String CorpusMap::describeSlice(int sliceIndex) const
{
    if (sliceIndex < 0 || sliceIndex >= sliceCount()) {
        return "No slice";
    }

    const CorpusAnalysis::Slice& slice = corpus->slices[static_cast<size_t>(sliceIndex)];

    return "Sample #" + juce::String(static_cast<juce::int64>(sliceIndex) + 1) + " from " + corpus->files[slice.fileIndex].getFileName() + " at "
         + juce::String(static_cast<double>(slice.sound.startSample) / corpus->sampleRate, 2) + " s";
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

    int   best      = -1;
    float bestScore = std::numeric_limits<float>::max();

    if (count == 0 || state == MapState::Frozen) {
        return;
    }

    if (focusedSlice < 0 || focusedSlice >= count) {
        focusedSlice = selectedSlice >= 0 ? selectedSlice : 0;
    } else {
        const juce::Point<float> from = corpus->slices[static_cast<size_t>(focusedSlice)].position;

        // The nearest slice ahead in that direction, with a slice off to the side counting as farther.
        for (int index = 0; index < count; ++index) {
            const juce::Point<float> offset = corpus->slices[static_cast<size_t>(index)].position - from;

            const float ahead = offset.x * direction.x + offset.y * direction.y;
            const float aside = std::abs(offset.x * direction.y - offset.y * direction.x);

            if (index != focusedSlice && ahead > 0.0f && ahead + 2.0f * aside < bestScore) {
                best      = index;
                bestScore = ahead + 2.0f * aside;
            }
        }

        focusedSlice = best >= 0 ? best : focusedSlice;
    }

    if (auto* handler = getAccessibilityHandler()) {
        handler->notifyAccessibilityEvent(juce::AccessibilityEvent::valueChanged);
    }

    repaint();
}

int CorpusMap::sliceCount() const noexcept
{
    return corpus != nullptr ? static_cast<int>(corpus->slices.size()) : 0;
}

juce::AffineTransform CorpusMap::mapToScreen() const
{
    const juce::Rectangle<float> area = getLocalBounds().toFloat().reduced(margin);

    return juce::AffineTransform::scale(area.getWidth(), -area.getHeight()).translated(area.getX(), area.getBottom()).followedBy(view.transform());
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

    const float hue        = (std::atan2(offsetFromMiddle.y, offsetFromMiddle.x) + juce::MathConstants<float>::pi) / juce::MathConstants<float>::twoPi;
    const float saturation = minimumSaturation + saturationRange * std::min(1.0f, offsetFromMiddle.getDistanceFromOrigin() * saturationDistanceScale);

    return juce::Colour::fromHSV(hue, saturation, sliceBrightness, 1.0f);
}

void CorpusMap::paintSlices(juce::Graphics& graphics, const juce::AffineTransform& toScreen)
{
    ArsNovaUI::CustomLookAndFeel& lookAndFeel = ArsNovaUI::CustomLookAndFeel::get(*this);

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

        if (state == MapState::Playable && sliceNumber == selectedSlice) {
            const float ringDiameter = diameter + selectionRingOffset;

            const juce::Rectangle<float> ringBounds = juce::Rectangle<float>(ringDiameter, ringDiameter).withCentre(centre);

            graphics.setColour(lookAndFeel.selectionRingColour);
            graphics.drawEllipse(ringBounds, ArsNovaUI::Theme::selectionRingWidth);
        }

        if (state == MapState::Playable && sliceNumber == focusedSlice && hasKeyboardFocus(false)) {
            const float ringDiameter = diameter + 2.0f * selectionRingOffset;

            const juce::Rectangle<float> ringBounds = juce::Rectangle<float>(ringDiameter, ringDiameter).withCentre(centre);

            graphics.setColour(lookAndFeel.accentColour);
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
    const juce::AffineTransform toScreen = mapToScreen();

    int nearest = -1;

    float nearestDistance = pickRadius;

    if (corpus == nullptr || state == MapState::Frozen) {
        return nearest;
    }

    for (size_t sliceIndex = 0; sliceIndex < corpus->slices.size(); ++sliceIndex) {
        const float distance = position.getDistanceFrom(corpus->slices[sliceIndex].position.transformedBy(toScreen));

        if (distance < nearestDistance) {
            nearest         = static_cast<int>(sliceIndex);
            nearestDistance = distance;
        }
    }

    return nearest;
}
