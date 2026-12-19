export module KitCat.Editor:CorpusBar;

import KitCat.Interface;
import std;

/*
    CorpusBar is the bar along the top of the window. Its buttons load a sample or a folder, analyse
    it again, save and load an analysis and open the settings menu, and statusLabel shows
    CorpusLoader's status.

    CorpusBar holds no logic. Each button calls a callback that KitCatAudioProcessorEditor assigns:
    onLoad, onAnalyse, onSaveAnalysis, onLoadAnalysis or onSettings. The editor also sets
    panelWidth, which lines the right-hand buttons up above ParameterPanel.
*/

export class CorpusBar : public ArsNovaUI::Bar
{
public:
    CorpusBar();

    void resized () override;

    std::function<void()> onLoad;
    std::function<void()> onAnalyse;
    std::function<void()> onSaveAnalysis;
    std::function<void()> onLoadAnalysis;
    std::function<void()> onSettings;

    juce::Label statusLabel;

    int panelWidth = 0;

private:
    ArsNovaUI::ButtonPane filePane;
    ArsNovaUI::ButtonPane analysisPane;
    ArsNovaUI::ButtonPane settingsPane;
};
