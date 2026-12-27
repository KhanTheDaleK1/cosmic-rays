#include "PluginProcessor.h"
#include "PluginEditor.h"

CosmicRaysAudioProcessor::CosmicRaysAudioProcessor()
#ifndef JucePlugin_PreferredChannelConfigurations
     : AudioProcessor (BusesProperties()
                     #if ! JucePlugin_IsMidiEffect
                      #if ! JucePlugin_IsSynth
                       .withInput  ("Input",  juce::AudioChannelSet::stereo(), true)
                      #endif
                       .withOutput ("Output", juce::AudioChannelSet::stereo(), true)
                     #endif
                       ),
       apvts (*this, &undoManager, "Parameters", createParameterLayout()),
       visualiser(1)
#endif
{
}

CosmicRaysAudioProcessor::~CosmicRaysAudioProcessor() {}

juce::AudioProcessorValueTreeState::ParameterLayout CosmicRaysAudioProcessor::createParameterLayout()
{
    std::vector<std::unique_ptr<juce::RangedAudioParameter>> params;

    juce::StringArray algos;
    algos.add("Mosaic"); algos.add("Seq"); algos.add("Glide");
    algos.add("Haze"); algos.add("Tunnel"); algos.add("Strum");
    algos.add("Blocks"); algos.add("Interrupt"); algos.add("Arp");
    algos.add("Pattern"); algos.add("Warp");
    
    params.push_back (std::make_unique<juce::AudioParameterChoice> (juce::ParameterID { "ALGO", 1 }, "Algorithm", algos, 0));

    params.push_back (std::make_unique<juce::AudioParameterFloat> (juce::ParameterID { "ACTIVITY", 1 }, "Activity", 0.0f, 1.0f, 0.5f));
    params.push_back (std::make_unique<juce::AudioParameterFloat> (juce::ParameterID { "TIME", 1 }, "Time", 0.0f, 1.0f, 0.5f));
    params.push_back (std::make_unique<juce::AudioParameterFloat> (juce::ParameterID { "SHAPE", 1 }, "Shape", 0.0f, 1.0f, 0.5f));
    params.push_back (std::make_unique<juce::AudioParameterFloat> (juce::ParameterID { "REPEATS", 1 }, "Repeats", 0.0f, 1.0f, 0.5f));
    params.push_back (std::make_unique<juce::AudioParameterFloat> (juce::ParameterID { "FILTER", 1 }, "Filter", 0.0f, 1.0f, 0.95f));
    params.push_back (std::make_unique<juce::AudioParameterFloat> (juce::ParameterID { "SPACE", 1 }, "Space", 0.0f, 1.0f, 0.3f));
    params.push_back (std::make_unique<juce::AudioParameterFloat> (juce::ParameterID { "MIX", 1 }, "Mix", 0.0f, 1.0f, 0.5f));
    params.push_back (std::make_unique<juce::AudioParameterFloat> (juce::ParameterID { "LOOP_LEVEL", 1 }, "Loop Level", 0.0f, 1.0f, 0.8f));

    params.push_back (std::make_unique<juce::AudioParameterFloat> (juce::ParameterID { "MOD_RATE", 1 }, "Mod Rate", 0.1f, 10.0f, 0.5f));
    params.push_back (std::make_unique<juce::AudioParameterFloat> (juce::ParameterID { "MOD_DEPTH", 1 }, "Mod Depth", 0.0f, 1.0f, 0.2f));

    params.push_back (std::make_unique<juce::AudioParameterBool> (juce::ParameterID { "KILL_DRY", 1 }, "Kill Dry", false));
    params.push_back (std::make_unique<juce::AudioParameterBool> (juce::ParameterID { "TRAILS", 1 }, "Trails", true));

    params.push_back (std::make_unique<juce::AudioParameterFloat> (juce::ParameterID { "RESONANCE", 1 }, "Resonance", 0.0f, 1.0f, 0.1f));
    params.push_back (std::make_unique<juce::AudioParameterFloat> (juce::ParameterID { "PITCH_DRIFT", 1 }, "Pitch Drift", 0.0f, 1.0f, 0.2f));
    params.push_back (std::make_unique<juce::AudioParameterFloat> (juce::ParameterID { "SNAP_STRENGTH", 1 }, "Rhythmic Snap", 0.0f, 1.0f, 0.5f));

    params.push_back (std::make_unique<juce::AudioParameterBool> (juce::ParameterID { "TEMPO_MODE", 1 }, "Tempo Sync", false));
    params.push_back (std::make_unique<juce::AudioParameterFloat> (juce::ParameterID { "BPM", 1 }, "Manual BPM", 30.0f, 300.0f, 120.0f));
    params.push_back (std::make_unique<juce::AudioParameterBool> (juce::ParameterID { "FREEZE", 1 }, "Freeze/Sustain", false));
    
    params.push_back (std::make_unique<juce::AudioParameterChoice> (juce::ParameterID { "SUBDIV", 1 }, "Subdivision", 
        juce::StringArray {"1/1", "1/2", "1/4", "1/8", "1/16"}, 2));
    
    params.push_back (std::make_unique<juce::AudioParameterFloat> (juce::ParameterID { "GAIN", 1 }, "Output Gain", 0.0f, 1.0f, 1.0f));
    
    params.push_back (std::make_unique<juce::AudioParameterFloat> (juce::ParameterID { "SPRAY", 1 }, "Spray", 0.0f, 1.0f, 0.2f));
    params.push_back (std::make_unique<juce::AudioParameterFloat> (juce::ParameterID { "SPREAD", 1 }, "Spread", 0.0f, 1.0f, 0.5f));
    
    params.push_back (std::make_unique<juce::AudioParameterFloat> (juce::ParameterID { "PITCH_JITTER", 1 }, "Pitch Jitter", 0.0f, 1.0f, 0.0f));
    params.push_back (std::make_unique<juce::AudioParameterChoice> (juce::ParameterID { "WINDOW_TYPE", 1 }, "Window Type", 
        juce::StringArray {"Sine", "Tri", "Saw", "Square", "Rand", "Hann", "Hamming", "Gaussian", "Rect"}, 0));
    params.push_back (std::make_unique<juce::AudioParameterFloat> (juce::ParameterID { "REV_PROB", 1 }, "Rev Prob", 0.0f, 1.0f, 0.0f));
    
    params.push_back (std::make_unique<juce::AudioParameterChoice> (juce::ParameterID { "LOOPER_MODE", 1 }, "Looper Routing", 
        juce::StringArray { "LOOPER ONLY", "PARALLEL", "FX -> LOOPER", "LOOPER -> FX" }, 1));
    params.push_back (std::make_unique<juce::AudioParameterBool> (juce::ParameterID { "LOOPER_REC", 1 }, "Looper Record", false));
    params.push_back (std::make_unique<juce::AudioParameterBool> (juce::ParameterID { "LOOPER_ODUB", 1 }, "Looper Overdub", false));
    params.push_back (std::make_unique<juce::AudioParameterBool> (juce::ParameterID { "LOOPER_QUANT", 1 }, "Quantize", false));
    params.push_back (std::make_unique<juce::AudioParameterBool> (juce::ParameterID { "LOOPER_REV", 1 }, "Reverse", false));
    params.push_back (std::make_unique<juce::AudioParameterFloat> (juce::ParameterID { "LOOPER_SPEED", 1 }, "Looper Speed", 0.25f, 4.0f, 1.0f));

    params.push_back (std::make_unique<juce::AudioParameterFloat> (juce::ParameterID { "MASTER_WET_VOL", 1 }, "Effect Volume", 0.0f, 2.0f, 1.0f));
    params.push_back (std::make_unique<juce::AudioParameterChoice> (juce::ParameterID { "REVERB_MODE", 1 }, "Reverb Mode", juce::StringArray { "ROOM", "MEDIUM", "HALL", "AMBIENT" }, 2));
    params.push_back (std::make_unique<juce::AudioParameterFloat> (juce::ParameterID { "LOOP_FADE", 1 }, "Loop Fade", 0.0f, 1.0f, 1.0f));

    params.push_back (std::make_unique<juce::AudioParameterFloat> (juce::ParameterID { "GRAVITY", 1 }, "Gravity", 0.0f, 1.0f, 0.5f));
    params.push_back (std::make_unique<juce::AudioParameterFloat> (juce::ParameterID { "SCATTER", 1 }, "Scatter", 0.0f, 1.0f, 0.5f));
    params.push_back (std::make_unique<juce::AudioParameterFloat> (juce::ParameterID { "MASS", 1 }, "Mass", 0.0f, 1.0f, 0.5f));
    
    return { params.begin(), params.end() };
}

const juce::String CosmicRaysAudioProcessor::getName() const { return JucePlugin_Name; }

bool CosmicRaysAudioProcessor::acceptsMidi() const { return true; }
bool CosmicRaysAudioProcessor::producesMidi() const { return false; }
bool CosmicRaysAudioProcessor::isMidiEffect() const { return false; }
double CosmicRaysAudioProcessor::getTailLengthSeconds() const { return 0.0; }

int CosmicRaysAudioProcessor::getNumPrograms() { return 1; }
int CosmicRaysAudioProcessor::getCurrentProgram() { return 0; }
void CosmicRaysAudioProcessor::setCurrentProgram (int) {}
const juce::String CosmicRaysAudioProcessor::getProgramName (int) { return {}; }
void CosmicRaysAudioProcessor::changeProgramName (int, const juce::String&) {}

void CosmicRaysAudioProcessor::randomizeParameters() {
    juce::Random rng;
    if (auto* p = apvts.getParameter("SPRAY"))
        p->setValueNotifyingHost(rng.nextFloat() * 0.4f + 0.1f);
    if (auto* p = apvts.getParameter("SPREAD"))
        p->setValueNotifyingHost(rng.nextFloat() * 0.5f + 0.25f);
    if (auto* p = apvts.getParameter("ACTIVITY"))
        p->setValueNotifyingHost(rng.nextFloat() * 0.3f + 0.35f);
    if (auto* p = apvts.getParameter("GRAVITY"))
        p->setValueNotifyingHost(rng.nextFloat());
    if (auto* p = apvts.getParameter("SCATTER"))
        p->setValueNotifyingHost(rng.nextFloat());
    if (auto* p = apvts.getParameter("MASS"))
        p->setValueNotifyingHost(rng.nextFloat());
}

void CosmicRaysAudioProcessor::prepareToPlay (double sampleRate, int samplesPerBlock) {
    loadMeasurer.reset(sampleRate, samplesPerBlock);
    int numChannels = std::max(getTotalNumInputChannels(), getTotalNumOutputChannels());
    if (numChannels <= 0) numChannels = 2;
    granularEngine.prepare(sampleRate, samplesPerBlock, numChannels, apvts);
    visualiser.clear();
}

void CosmicRaysAudioProcessor::releaseResources() {}

#ifndef JucePlugin_PreferredChannelConfigurations
bool CosmicRaysAudioProcessor::isBusesLayoutSupported (const BusesLayout& layouts) const
{
  #if JucePlugin_IsMidiEffect
    juce::ignoreUnused (layouts);
    return true;
  #else
    if (layouts.getMainOutputChannelSet() != juce::AudioChannelSet::mono()
     && layouts.getMainOutputChannelSet() != juce::AudioChannelSet::stereo())
        return false;

   #if ! JucePlugin_IsSynth
    const auto inSet = layouts.getMainInputChannelSet();
    const auto outSet = layouts.getMainOutputChannelSet();
    if (inSet != juce::AudioChannelSet::mono() && inSet != juce::AudioChannelSet::stereo())
        return false;
    if (inSet == juce::AudioChannelSet::stereo() && outSet == juce::AudioChannelSet::mono())
        return false;
   #endif

    return true;
  #endif
}
#endif

void CosmicRaysAudioProcessor::processBlock (juce::AudioBuffer<float>& buffer, juce::MidiBuffer& midiMessages)
{
    juce::AudioProcessLoadMeasurer::ScopedTimer timer (loadMeasurer);
    juce::ScopedNoDenormals noDenormals;

    for (const auto metadata : midiMessages)
    {
        auto msg = metadata.getMessage();
        if (msg.isController())
        {
            int cc = msg.getControllerNumber();
            int val = msg.getControllerValue();
            float normVal = static_cast<float>(val) / 127.0f;
            midiLearnManager.handleCC(cc, normVal, apvts);
        }
    }

    auto totalNumInputChannels  = getTotalNumInputChannels();
    auto totalNumOutputChannels = getTotalNumOutputChannels();

    if (totalNumInputChannels == 1 && totalNumOutputChannels >= 2)
        buffer.copyFrom (1, 0, buffer, 0, 0, buffer.getNumSamples());
    for (auto i = std::max(totalNumInputChannels, 2); i < totalNumOutputChannels; ++i)
        buffer.clear (i, 0, buffer.getNumSamples());

    if (testRiffEnabled_.load(std::memory_order_relaxed)) {
        static constexpr float kNotesHz[4] = { 277.18f, 415.30f, 554.37f, 659.25f };
        const double sr = std::max(8000.0, getSampleRate());
        const double stepSamples = sr * 0.48;
        const int nSmp = buffer.getNumSamples();
        const int nCh = buffer.getNumChannels();
        for (int s = 0; s < nSmp; ++s) {
            testRiffNoteClock_ += 1.0;
            if (testRiffNoteClock_ >= stepSamples) {
                testRiffNoteClock_ = 0.0;
                testRiffStep_ = (testRiffStep_ + 1) & 3;
            }
            const double tSec = testRiffNoteClock_ / sr;
            const double env = (1.0 - std::exp(-tSec * 120.0)) * std::exp(-tSec * 4.5);
            const float f = kNotesHz[testRiffStep_];
            testRiffPhase_ += 2.0 * juce::MathConstants<double>::pi * f / sr;
            if (testRiffPhase_ > 2.0 * juce::MathConstants<double>::pi) testRiffPhase_ -= 2.0 * juce::MathConstants<double>::pi;
            const float sample = static_cast<float>((0.72 * std::sin(testRiffPhase_) + 0.22 * std::sin(testRiffPhase_ * 2.0)) * env * 0.28);
            for (int ch = 0; ch < nCh; ++ch)
                buffer.addSample(ch, s, sample);
        }
    }

    granularEngine.processBlock(buffer, apvts);
}

bool CosmicRaysAudioProcessor::hasEditor() const { return true; }
juce::AudioProcessorEditor* CosmicRaysAudioProcessor::createEditor() { return new CosmicRaysAudioProcessorEditor (*this); }

void CosmicRaysAudioProcessor::getStateInformation (juce::MemoryBlock& destData)
{
    auto state = apvts.copyState();
    std::unique_ptr<juce::XmlElement> xml (state.createXml());
    if (xml != nullptr)
    {
        midiLearnManager.saveState(*xml);
        copyXmlToBinary (*xml, destData);
    }
}

void CosmicRaysAudioProcessor::setStateInformation (const void* data, int sizeInBytes)
{
    std::unique_ptr<juce::XmlElement> xmlState (getXmlFromBinary (data, sizeInBytes));
    if (xmlState != nullptr)
    {
        if (xmlState->hasTagName (apvts.state.getType()))
        {
            apvts.replaceState (juce::ValueTree::fromXml (*xmlState));
            midiLearnManager.loadState(xmlState.get());
        }
    }
}

juce::AudioProcessor* JUCE_CALLTYPE createPluginFilter()
{
    return new CosmicRaysAudioProcessor();
}
