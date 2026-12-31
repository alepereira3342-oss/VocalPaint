#include <juce_audio_processors/juce_audio_processors.h>
#include "Backverb.h"

class VocalPaint : public juce::AudioProcessor, private juce::Thread {
public:
    VocalPaint()
      : AudioProcessor(BusesProperties().withInput("In", juce::AudioChannelSet::stereo(), true)
                                        .withOutput("Out", juce::AudioChannelSet::stereo(), true)),
        Thread("render"), state(*this, nullptr, "state", layout()) {}
    ~VocalPaint() override { stopThread(4000); }

    static juce::AudioProcessorValueTreeState::ParameterLayout layout() {
        using F = juce::AudioParameterFloat; using B = juce::AudioParameterBool;
        juce::AudioProcessorValueTreeState::ParameterLayout l;
        l.add(std::make_unique<B>(juce::ParameterID{"capture", 1}, "Capture", false),
              std::make_unique<F>(juce::ParameterID{"start", 1}, "Inicio (s)", 0.0f, 120.0f, 4.0f),
              std::make_unique<F>(juce::ParameterID{"dur", 1}, "Duracion (s)", 0.05f, 10.0f, 0.5f),
              std::make_unique<juce::AudioParameterChoice>(juce::ParameterID{"mode", 1}, "Modo",
                  juce::StringArray{"Antes de la palabra", "Dentro del bloque"}, 0),
              std::make_unique<F>(juce::ParameterID{"length", 1}, "Length (beats)", 0.25f, 8.0f, 4.0f),
              std::make_unique<F>(juce::ParameterID{"size", 1}, "Size", 0.0f, 1.0f, 0.6f),
              std::make_unique<F>(juce::ParameterID{"tone", 1}, "Tone", 0.0f, 1.0f, 0.5f),
              std::make_unique<F>(juce::ParameterID{"trem", 1}, "Tremolo (beats, 0=off)", 0.0f, 1.0f, 0.0f),
              std::make_unique<F>(juce::ParameterID{"level", 1}, "Level", 0.0f, 1.0f, 0.8f));
        return l;
    }

    void prepareToPlay(double rate, int) override {
        stopThread(4000);
        if (rate != sr) {
            sr = rate;
            capture.setSize(2, int(sr * 120));
            length = 0; rendered.reset(); current.reset(); retired.clear();
        }
        recording = false;
        startThread();
    }
    void releaseResources() override {}
    bool isBusesLayoutSupported(const BusesLayout& b) const override {
        return b.getMainInputChannelSet() == juce::AudioChannelSet::stereo()
            && b.getMainOutputChannelSet() == juce::AudioChannelSet::stereo();
    }

    void processBlock(juce::AudioBuffer<float>& buf, juce::MidiBuffer&) override {
        juce::ScopedNoDenormals noDenormals;
        bool playing = false; juce::int64 pos = 0;
        if (auto* ph = getPlayHead())
            if (auto info = ph->getPosition()) {
                playing = info->getIsPlaying();
                pos = info->getTimeInSamples().orFallback(0);
                bpm = info->getBpm().orFallback(120.0);
            }
        const bool want = state.getRawParameterValue("capture")->load() > 0.5f;
        const int n = buf.getNumSamples();
        if (want && playing) {
            if (!recording && armed && !rendering.load()) {
                recording = true; armed = false; origin = pos; length = 0;
            }
            if (recording) {
                const auto at = pos - origin;
                if (at >= 0 && at < capture.getNumSamples()) {
                    const int count = int(std::min<juce::int64>(n, capture.getNumSamples() - at));
                    for (int c = 0; c < 2; ++c) capture.copyFrom(c, int(at), buf, c, 0, count);
                    length = int(at) + count;
                }
            }
            return;                                  // durante la captura: paso directo
        }
        if (recording) { recording = false; ++captureId; }
        if (!want) armed = true;
        {
            const juce::SpinLock::ScopedTryLockType l(lock);
            if (l.isLocked()) current = rendered;    // nunca libera memoria aqui
        }
        if (!playing || current == nullptr) return;
        const int size = int(current->l.size()), fade = int(0.005 * sr);
        for (int i = 0; i < n; ++i) {
            const auto at = pos + i - origin;
            if (at < 0 || at >= size) continue;
            const float m = juce::jmin(1.0f, float(juce::jmin<juce::int64>(at, size - 1 - at)) / float(fade));
            auto* l = buf.getWritePointer(0); auto* r = buf.getWritePointer(1);
            l[i] += m * (current->l[size_t(at)] - l[i]);
            r[i] += m * (current->r[size_t(at)] - r[i]);
        }
    }

    juce::AudioProcessorEditor* createEditor() override { return new juce::GenericAudioProcessorEditor(*this); }
    bool hasEditor() const override { return true; }
    const juce::String getName() const override { return "VocalPaint"; }
    bool acceptsMidi() const override { return false; }
    bool producesMidi() const override { return false; }
    double getTailLengthSeconds() const override { return 0.0; }
    int getNumPrograms() override { return 1; }
    int getCurrentProgram() override { return 0; }
    void setCurrentProgram(int) override {}
    const juce::String getProgramName(int) override { return {}; }
    void changeProgramName(int, const juce::String&) override {}
    void getStateInformation(juce::MemoryBlock& d) override {
        if (auto xml = state.copyState().createXml()) copyXmlToBinary(*xml, d);
    }
    void setStateInformation(const void* d, int s) override {
        if (auto xml = getXmlFromBinary(d, s)) {
            state.replaceState(juce::ValueTree::fromXml(*xml));
            state.getParameter("capture")->setValueNotifyingHost(0.0f);
        }
    }

private:
    void run() override {
        juce::String last;
        while (!threadShouldExit()) {
            wait(100);
            const int id = captureId.load();
            if (id == 0) continue;
            auto v = [this](const char* k) { return state.getRawParameterValue(k)->load(); };
            juce::String key = juce::String(id) + "/" + juce::String(bpm.load());
            for (auto* k : {"start", "dur", "mode", "length", "size", "tone", "trem", "level"})
                key << "/" << v(k);
            if (key == last) continue;
            rendering = true;
            const int len = length.load();
            auto out = std::make_shared<vp::Stereo>();
            out->l.assign(capture.getReadPointer(0), capture.getReadPointer(0) + len);
            out->r.assign(capture.getReadPointer(1), capture.getReadPointer(1) + len);
            rendering = false;
            vp::Backverb p { v("mode") > 0.5f, v("length"), v("size"), v("tone"), v("level"), v("trem") };
            vp::apply(*out, size_t(v("start") * sr), size_t(v("dur") * sr), sr, bpm, p);
            retired.push_back(out);
            { const juce::SpinLock::ScopedLockType l(lock); rendered = out; }
            retired.erase(std::remove_if(retired.begin(), retired.end(),
                          [](auto& s) { return s.use_count() == 1; }), retired.end());
            last = key;
        }
    }

    juce::AudioProcessorValueTreeState state;
    juce::AudioBuffer<float> capture;
    std::shared_ptr<vp::Stereo> rendered, current;
    std::vector<std::shared_ptr<vp::Stereo>> retired;
    juce::SpinLock lock;
    std::atomic<int> length{0}, captureId{0};
    std::atomic<bool> rendering{false};
    std::atomic<double> bpm{120.0};
    juce::int64 origin = 0;
    double sr = 0;
    bool recording = false, armed = true;
};

juce::AudioProcessor* JUCE_CALLTYPE createPluginFilter() { return new VocalPaint(); }
