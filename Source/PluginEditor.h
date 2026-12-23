#pragma once

#include "PluginProcessor.h"
#include "UI/CassetteBox.h"
#include "UI/TapePlayer.h"
#include "UI/DeckModel.h"

// The whole interface is laid out at a fixed design size and scaled to the window, so every proportion
// holds at any size and the drawing stays sharp.
class BAUEditor : public juce::AudioProcessorEditor,
                  public juce::DragAndDropContainer,
                  private juce::Timer
{
public:
    static constexpr int kDesignWidth = 1100;
    static constexpr int kDesignHeight = 660;

    explicit BAUEditor (BAUProcessor&);
    ~BAUEditor() override;

    void paint (juce::Graphics&) override {}
    void resized() override;

    void setBoxesOpen (bool effects, bool presets, bool animate = true);

private:
    // Everything inside the window: draws the panel and the title plate, owns the layout.
    struct Content : public juce::Component
    {
        void paint (juce::Graphics&) override;
    };

    void timerCallback() override;
    void refreshFromState (bool animate);
    void apply (const std::function<void (DeckModel&)>& edit);

    BAUProcessor& proc;
    TapeLookAndFeel lookAndFeel;
    DeckModel model;

    Content content;
    CassetteBox effectsBox;
    TapePlayer deck;
    CassetteBox presetsBox;

    juce::ComponentBoundsConstrainer constrainer;

    std::array<EffectType, DeckModel::kBays> shownChain { EffectType::None, EffectType::None, EffectType::None, EffectType::None };
    int shownSelected = -1;
    bool shownPlaying = true;
    juce::uint32 lastTick = 0;
    double counterMs = 0.0;
    int shownCounter = -1;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (BAUEditor)
};
