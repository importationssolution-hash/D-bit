// Débit : l'audio passe sans changement, l'interface web suit la lecture du DAW.
#include <juce_audio_utils/juce_audio_utils.h>
#include <juce_gui_extra/juce_gui_extra.h>
#include <BinaryData.h>

class DebitProcessor : public juce::AudioProcessor
{
public:
    DebitProcessor() : AudioProcessor (BusesProperties()
        .withInput ("Entrée", juce::AudioChannelSet::stereo(), true)
        .withOutput ("Sortie", juce::AudioChannelSet::stereo(), true)) {}

    struct Guide
    {
        std::vector<double> times;      // secondes dans le projet, triées
        bool syllables = false, metro = false;
        double bpm = 90.0, offset = 0.0;
    };

    void setGuide (const juce::var& v)
    {
        Guide g;
        if (auto* a = v["t"].getArray())
            for (auto& x : *a) g.times.push_back ((double) x);
        std::sort (g.times.begin(), g.times.end());
        g.syllables = (bool) v["on"];
        g.metro = (bool) v["metro"];
        g.bpm = juce::jlimit (20.0, 400.0, (double) v["bpm"]);
        g.offset = (double) v["off"];
        const juce::SpinLock::ScopedLockType sl (lock);
        std::swap (guide, g);
    }

    void prepareToPlay (double sr, int) override { rate = sr; left = 0; }
    void releaseResources() override {}

    bool isBusesLayoutSupported (const BusesLayout& l) const override
    {
        auto out = l.getMainOutputChannelSet();
        return out == l.getMainInputChannelSet()
            && (out == juce::AudioChannelSet::stereo() || out == juce::AudioChannelSet::mono());
    }

    void processBlock (juce::AudioBuffer<float>& buf, juce::MidiBuffer&) override
    {
        juce::ScopedNoDenormals nd;
        if (wrapperType == wrapperType_Standalone) { buf.clear(); return; }

        bool known = false, play = false;
        double t = 0.0;
        if (auto* ph = getPlayHead())
            if (auto p = ph->getPosition())
            {
                play = p->getIsPlaying();
                if (auto s = p->getTimeInSeconds())      { t = *s; known = true; }
                else if (auto n = p->getTimeInSamples()) { t = (double) *n / rate; known = true; }
            }
        time = t; playing = play; hasPosition = known;
        if (! (known && play)) { left = 0; return; }

        const int n = buf.getNumSamples();
        const juce::SpinLock::ScopedTryLockType sl (lock);
        if (! sl.isLocked()) return;

        size_t i = (size_t) (std::lower_bound (guide.times.begin(), guide.times.end(), t) - guide.times.begin());
        const double beat = 60.0 / guide.bpm;
        double k = std::ceil ((t - guide.offset) / beat);
        auto sampleOf = [&] (double when) { return (int) ((when - t) * rate); };

        for (int s = 0; s < n; ++s)
        {
            while (guide.syllables && i < guide.times.size() && sampleOf (guide.times[i]) <= s) { start (900.0, 0.22f); ++i; }
            while (guide.metro && sampleOf (guide.offset + k * beat) <= s)
            {
                start (std::fmod (k, 4.0) == 0.0 ? 2400.0 : 1700.0, 0.22f);
                k += 1.0;
            }
            if (left > 0)
            {
                const float v = gain * (float) std::sin (phase);
                phase += step; gain *= decay; --left;
                for (int c = 0; c < buf.getNumChannels(); ++c) buf.addSample (c, s, v);
            }
        }
    }

    juce::AudioProcessorEditor* createEditor() override;
    bool hasEditor() const override { return true; }
    const juce::String getName() const override { return "Debit"; }
    bool acceptsMidi() const override { return false; }
    bool producesMidi() const override { return false; }
    double getTailLengthSeconds() const override { return 0.0; }
    int getNumPrograms() override { return 1; }
    int getCurrentProgram() override { return 0; }
    void setCurrentProgram (int) override {}
    const juce::String getProgramName (int) override { return {}; }
    void changeProgramName (int, const juce::String&) override {}

    // La sauvegarde du projet contient le texte, les choix et l'analyse.
    void setSession (const juce::String& s) { const juce::ScopedLock l (sessionLock); session = s; }
    juce::String getSession() const         { const juce::ScopedLock l (sessionLock); return session; }

    void getStateInformation (juce::MemoryBlock& m) override
    {
        auto t = getSession();
        m.replaceAll (t.toRawUTF8(), t.getNumBytesAsUTF8());
    }

    void setStateInformation (const void* d, int n) override
    {
        setSession (juce::String::fromUTF8 (static_cast<const char*> (d), n));
        ++restored;
    }

    std::atomic<double> time { 0.0 };
    std::atomic<bool> playing { false }, hasPosition { false };
    std::atomic<int> restored { 0 };

private:
    void start (double hz, float g)
    {
        phase = 0.0; step = juce::MathConstants<double>::twoPi * hz / rate; gain = g;
        decay = (float) std::exp (-90.0 / rate); left = (int) (0.05 * rate);
    }

    juce::SpinLock lock;
    Guide guide;
    juce::CriticalSection sessionLock;
    juce::String session;
    double rate = 44100.0, phase = 0.0, step = 0.0;
    float gain = 0.0f, decay = 0.0f;
    int left = 0;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (DebitProcessor)
};

class DebitEditor : public juce::AudioProcessorEditor, private juce::Timer
{
public:
    explicit DebitEditor (DebitProcessor& p) : AudioProcessorEditor (p), proc (p), seen (p.restored), web (options (p))
    {
        addAndMakeVisible (web);
        setResizable (true, true);
        setResizeLimits (420, 480, 2400, 1800);
        setSize (1100, 820);
        web.goToURL (juce::WebBrowserComponent::getResourceProviderRoot());
        startTimerHz (30);
    }

    void resized() override { web.setBounds (getLocalBounds()); }

private:
    using Web = juce::WebBrowserComponent;

    static Web::Options options (DebitProcessor& p)
    {
        return Web::Options{}
            .withBackend (Web::Options::Backend::webview2)
            .withWinWebView2Options (Web::Options::WinWebView2{}.withUserDataFolder (
                juce::File::getSpecialLocation (juce::File::tempDirectory).getChildFile ("DebitWebView")))
            .withKeepPageLoadedWhenBrowserIsHidden()
            .withNativeIntegrationEnabled()
            .withInitialisationData ("hote", p.wrapperType != juce::AudioProcessor::wrapperType_Standalone)
            .withInitialisationData ("state", p.getSession())
            .withEventListener ("state", [&p] (const juce::var& v) { p.setSession (v.toString()); p.updateHostDisplay (juce::AudioProcessorListener::ChangeDetails{}.withNonParameterStateChanged (true)); })
            .withEventListener ("guide", [&p] (const juce::var& v) { p.setGuide (v); })
            .withResourceProvider ([] (const juce::String& path) -> std::optional<Web::Resource>
            {
                if (path != "/" && path != "/index.html") return std::nullopt;
                auto* d = reinterpret_cast<const std::byte*> (BinaryData::index_html);
                std::vector<std::byte> page { std::byte { 0xEF }, std::byte { 0xBB }, std::byte { 0xBF } }; // BOM : force la lecture en UTF-8
                page.insert (page.end(), d, d + BinaryData::index_htmlSize);
                return Web::Resource { std::move (page), "text/html" };
            });
    }

    void timerCallback() override
    {
        if (seen != proc.restored)
        {
            seen = proc.restored;
            web.emitEventIfBrowserIsVisible ("charge", proc.getSession());
        }
        juce::DynamicObject::Ptr o = new juce::DynamicObject();
        o->setProperty ("t", proc.time.load());
        o->setProperty ("on", proc.playing.load());
        o->setProperty ("ok", proc.hasPosition.load());
        web.emitEventIfBrowserIsVisible ("transport", juce::var (o.get()));
    }

    DebitProcessor& proc;
    int seen;
    Web web;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (DebitEditor)
};

juce::AudioProcessorEditor* DebitProcessor::createEditor() { return new DebitEditor (*this); }
juce::AudioProcessor* JUCE_CALLTYPE createPluginFilter() { return new DebitProcessor(); }
