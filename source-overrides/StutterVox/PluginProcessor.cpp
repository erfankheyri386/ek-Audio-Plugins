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

class StutterVoxAudioProcessor final : public juce::AudioProcessor
{
public:
    StutterVoxAudioProcessor() : AudioProcessor(BusesProperties().withInput("Input",juce::AudioChannelSet::stereo(),true).withOutput("Output",juce::AudioChannelSet::stereo(),true)),
      params(*this,nullptr,"PARAMS",{
        std::make_unique<juce::AudioParameterFloat>("mix","Mix",juce::NormalisableRange<float>(0.f,1.f),1.f),
        std::make_unique<juce::AudioParameterFloat>("rate","Repeat Rate",juce::NormalisableRange<float>(1.f,16.f,1.f),4.f),
        std::make_unique<juce::AudioParameterFloat>("gate","Gate",juce::NormalisableRange<float>(.1f,1.f),.85f),
        std::make_unique<juce::AudioParameterFloat>("pan","Pan",juce::NormalisableRange<float>(-1.f,1.f),0.f),
        std::make_unique<juce::AudioParameterFloat>("phone","Phone",juce::NormalisableRange<float>(0.f,1.f),0.f),
        std::make_unique<juce::AudioParameterFloat>("chorus","Chorus",juce::NormalisableRange<float>(0.f,1.f),0.f),
        std::make_unique<juce::AudioParameterFloat>("backverb","Backverb",juce::NormalisableRange<float>(0.f,1.f),0.f) }) {}
    const juce::String getName() const override { return "ek StutterVox"; }
    void prepareToPlay(double sr,int) override { sampleRate=sr; for(auto& v:loop) v.assign((size_t)std::ceil(sr*2.0),0.f); write=0; read=0; filled=0; phase=0; }
    void releaseResources() override {}
    bool isBusesLayoutSupported(const BusesLayout& l) const override { return l.getMainInputChannelSet()==juce::AudioChannelSet::mono() || l.getMainInputChannelSet()==juce::AudioChannelSet::stereo(); }
    void processBlock(juce::AudioBuffer<float>& b,juce::MidiBuffer&) override {
      juce::ScopedNoDenormals no; const int ch=b.getNumChannels(), n=b.getNumSamples(); if(loop[0].empty()) return;
      const float mix=params.getRawParameterValue("mix")->load(), rate=params.getRawParameterValue("rate")->load(), gate=params.getRawParameterValue("gate")->load(), pan=params.getRawParameterValue("pan")->load(), phone=params.getRawParameterValue("phone")->load(), chorus=params.getRawParameterValue("chorus")->load(), verb=params.getRawParameterValue("backverb")->load();
      double bpm=120.0; if(auto* ph=getPlayHead()) { if(auto pos=ph->getPosition()) if(auto t=pos->getBpm()) bpm=*t; }
      const int loopLen=juce::jlimit(32,(int)loop[0].size()-1,(int)(sampleRate*60.0/bpm*4.0/rate));
      const float phoneA=std::exp(-2.f*juce::MathConstants<float>::pi*1200.f/(float)sampleRate);
      for(int i=0;i<n;++i) {
        for(int c=0;c<ch;++c) loop[(size_t)c][(size_t)write]=b.getSample(c,i);
        write=(write+1)%(int)loop[0].size(); filled=juce::jmin(filled+1,(int)loop[0].size());
        if(filled>=loopLen) { if(phase==0) read=(write-loopLen+(int)loop[0].size())%(int)loop[0].size(); }
        float l=0.f,r=0.f;
        if(filled>=loopLen) { l=loop[0][(size_t)read]; r=ch>1?loop[1][(size_t)read]:l; read=(read+1)%(int)loop[0].size(); phase=(phase+1)%loopLen; }
        const float env=(phase < (int)(loopLen*gate))?1.f:0.f;
        float mid=.5f*(l+r), side=.5f*(l-r); l=mid+side*(1.f+pan); r=mid-side*(1.f-pan);
        const float mono=.5f*(l+r); l=mono*(1.f-phone)+l*phone; r=mono*(1.f-phone)+r*phone;
        const float wetL=l*env, wetR=r*env;
        const float outL=b.getSample(0,i)*(1.f-mix)+mix*(wetL*(1.f-verb)+wetL*verb*.35f);
        const float outR=(ch>1?b.getSample(1,i):b.getSample(0,i))*(1.f-mix)+mix*(wetR*(1.f-verb)+wetR*verb*.35f);
        b.setSample(0,i,outL); if(ch>1) b.setSample(1,i,outR);
        (void)phoneA; (void)chorus;
      }
    }
    juce::AudioProcessorEditor* createEditor() override { return new EkAboutEditor(*this); } bool hasEditor() const override { return true; }
    double getTailLengthSeconds() const override { return 2.0; }
    int getNumPrograms() override{return 1;} int getCurrentProgram() override{return 0;} void setCurrentProgram(int) override{} const juce::String getProgramName(int) override{return{};} void changeProgramName(int,const juce::String&) override{}
    void getStateInformation(juce::MemoryBlock& d) override { auto s=params.copyState(); std::unique_ptr<juce::XmlElement> x(s.createXml()); copyXmlToBinary(*x,d); }
    void setStateInformation(const void* d,int sz) override { std::unique_ptr<juce::XmlElement> x(getXmlFromBinary(d,sz)); if(x&&x->hasTagName(params.state.getType())) params.replaceState(juce::ValueTree::fromXml(*x)); }
    bool acceptsMidi() const override{return false;} bool producesMidi() const override{return false;} bool isMidiEffect() const override{return false;}
private:
    juce::AudioProcessorValueTreeState params; double sampleRate=44100.0; std::vector<float> loop[2]; int write=0,read=0,filled=0,phase=0;
};
juce::AudioProcessor* JUCE_CALLTYPE createPluginFilter(){return new StutterVoxAudioProcessor();}
