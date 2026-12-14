#pragma once
#include <juce_gui_extra/juce_gui_extra.h>
#include "PluginProcessor.h"
#include "UiBridge.h"

// Interfaccia grafica di CRUCIBLE: pagina HTML (cartella ui/) dentro un WebView, come gli altri plugin INFEED.
class WebEditor : public juce::AudioProcessorEditor, private juce::Timer
{
public:
    explicit WebEditor (CrucibleProcessor&);
    ~WebEditor() override;
    void resized() override { web.setBounds (getLocalBounds()); }
    void paint (juce::Graphics& g) override { g.fillAll (juce::Colour (0xff0c0d10)); }

    static constexpr int baseW = 1580, baseH = 880;

private:
    void timerCallback() override;
    std::optional<juce::WebBrowserComponent::Resource> getResource (const juce::String& url);

    UiBridge bridge;
    bool ready = false;
    juce::WebBrowserComponent web;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (WebEditor)
};
