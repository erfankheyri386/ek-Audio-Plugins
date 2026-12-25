#include <JuceHeader.h>

class EkAboutEditor final : public juce::AudioProcessorEditor
{
public:
    explicit EkAboutEditor(juce::AudioProcessor& processor)
        : AudioProcessorEditor(processor), controls(processor)
    {
        setSize(460, 610);
        addAndMakeVisible(controls);

        aboutTitle.setText("ABOUT", juce::dontSendNotification);
        aboutTitle.setFont(juce::Font(16.0f, juce::Font::bold));
        aboutTitle.setColour(juce::Label::textColourId, juce::Colour(0xff79c7ff));
        addAndMakeVisible(aboutTitle);

        developer.setText("Developer: Erfan Kheyri", juce::dontSendNotification);
        instagram.setText("Instagram: @erfankheyrimusic", juce::dontSendNotification);
        telegram.setText("Telegram Channel: ErfanKheyriMusic", juce::dontSendNotification);

        for (auto* label : { &developer, &instagram, &telegram })
        {
            label->setFont(juce::Font(13.0f));
            label->setColour(juce::Label::textColourId, juce::Colours::white);
            addAndMakeVisible(*label);
        }
    }

    void paint(juce::Graphics& g) override
    {
        g.fillAll(juce::Colour(0xff151b26));
        g.setColour(juce::Colour(0xff303b4d));
        g.drawLine(14.0f, 475.0f, (float)getWidth() - 14.0f, 475.0f, 1.0f);
    }

    void resized() override
    {
        controls.setBounds(10, 8, getWidth() - 20, 455);
        aboutTitle.setBounds(18, 480, getWidth() - 36, 24);
        developer.setBounds(18, 508, getWidth() - 36, 22);
        instagram.setBounds(18, 532, getWidth() - 36, 22);
        telegram.setBounds(18, 556, getWidth() - 36, 22);
    }

private:
    juce::GenericAudioProcessorEditor controls;
    juce::Label aboutTitle, developer, instagram, telegram;
};

class BackVerbAudioProcessor final : public juce::AudioProcessor
{
public:
    BackVerbAudioProcessor() : AudioProcessor(BusesProperties().withInput("Input", juce::AudioChannelSet::stereo(), true).withOutput("Output", juce::AudioChannelSet::stereo(), true)),
        params(*this, nullptr, "PARAMS", {
            std::make_unique<juce::AudioParameterFloat>("mix", "Mix", juce::NormalisableRange<float>(0.f, 1.f), .45f),
            std::make_unique<juce::AudioParameterFloat>("length", "Length", juce::NormalisableRange<float>(.10f, 2.0f, .01f), .65f),
            std::make_unique<juce::AudioParameterFloat>("tone", "Tone", juce::NormalisableRange<float>(500.f, 16000.f, 1.f, .35f), 9000.f),
            std::make_unique<juce::AudioParameterFloat>("stereo", "Stereo", juce::NormalisableRange<float>(0.f, 1.f), .75f),
            std::make_unique<juce::AudioParameterFloat>("tremolo", "Tremolo", juce::NormalisableRange<float>(0.f, 12.f), 0.f) }) {}
    const juce::String getName() const override { return "ek BackVerb"; }
    void prepareToPlay(double sr, int) override { sampleRate = sr; const auto n = (int)std::ceil(sr * 4.1); for (auto& b : buffers) b.assign((size_t)n, 0.f); writePos = 0; readPos = 0; captured = false; lowL = lowR = 0.f; }
    void releaseResources() override {}
    bool isBusesLayoutSupported(const BusesLayout& l) const override { return l.getMainInputChannelSet() == juce::AudioChannelSet::mono() || l.getMainInputChannelSet() == juce::AudioChannelSet::stereo(); }
    void processBlock(juce::AudioBuffer<float>& b, juce::MidiBuffer&) override {
        juce::ScopedNoDenormals no; const int ch = b.getNumChannels(), n = b.getNumSamples(); if (buffers[0].empty()) return;
        const float mix = params.getRawParameterValue("mix")->load(), len = params.getRawParameterValue("length")->load();
        const float tone = params.getRawParameterValue("tone")->load(), stereo = params.getRawParameterValue("stereo")->load(), trem = params.getRawParameterValue("tremolo")->load();
        const float alpha = std::exp(-2.f * juce::MathConstants<float>::pi * tone / (float)sampleRate); const int cap = juce::jlimit(1, (int)buffers[0].size()-1, (int)(sampleRate * len));
        for (int i=0;i<n;++i) {
            for (int c=0;c<ch;++c) buffers[(size_t)c][(size_t)writePos] = b.getSample(c,i);
            writePos = (writePos + 1) % (int)buffers[0].size();
            if (!captured && writePos >= cap) { readPos = (writePos - 1 + (int)buffers[0].size()) % (int)buffers[0].size(); captured = true; }
            float phase = trem > 0.f ? .5f + .5f * std::sin((float)(2.0 * juce::MathConstants<double>::pi * trem * (absoluteSample / sampleRate))) : 1.f;
            for (int c=0;c<ch;++c) {
                float dry = b.getSample(c,i), rev = 0.f;
                if (captured) { rev = buffers[(size_t)c][(size_t)readPos]; }
                float& low = (c == 0 ? lowL : lowR); low = (1.f - alpha) * rev + alpha * low; float wet = low;
                if (ch==2 && c==1) wet *= (1.f - .35f * stereo);
                b.setSample(c,i, dry * (1.f-mix) + wet * phase * mix);
            }
            if (captured) { readPos = (readPos - 1 + (int)buffers[0].size()) % (int)buffers[0].size(); if (readPos == (writePos - cap + (int)buffers[0].size()) % (int)buffers[0].size()) captured = false; }
            absoluteSample++;
        }
    }
    juce::AudioProcessorEditor* createEditor() override { return new EkAboutEditor(*this); }
    bool hasEditor() const override { return true; }
    double getTailLengthSeconds() const override { return 4.0; }
    int getNumPrograms() override { return 1; } int getCurrentProgram() override { return 0; } void setCurrentProgram(int) override {} const juce::String getProgramName(int) override { return {}; } void changeProgramName(int,const juce::String&) override {}
    void getStateInformation(juce::MemoryBlock& d) override { auto s=params.copyState(); std::unique_ptr<juce::XmlElement> x(s.createXml()); copyXmlToBinary(*x,d); }
    void setStateInformation(const void* d,int sz) override { std::unique_ptr<juce::XmlElement> x(getXmlFromBinary(d,sz)); if(x && x->hasTagName(params.state.getType())) params.replaceState(juce::ValueTree::fromXml(*x)); }
    bool acceptsMidi() const override { return false; } bool producesMidi() const override { return false; } bool isMidiEffect() const override { return false; }
private:
    juce::AudioProcessorValueTreeState params; double sampleRate=44100.0, absoluteSample=0.0; std::vector<float> buffers[2]; int writePos=0, readPos=0; bool captured=false; float lowL=0.f, lowR=0.f;
};
juce::AudioProcessor* JUCE_CALLTYPE createPluginFilter() { return new BackVerbAudioProcessor(); }
