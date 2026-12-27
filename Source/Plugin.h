// Procesador: reloj (FL Studio o interno), salida MIDI y piano de prueba.
#pragma once
#include <JuceHeader.h>
#include "MidiExport.h"

struct PianoSound : juce::SynthesiserSound {
    bool appliesToNote(int) override { return true; }
    bool appliesToChannel(int) override { return true; }
};

// Piano basico: tres armonicos con caida natural.
struct PianoVoice : juce::SynthesiserVoice {
    double phase = 0, delta = 0; float level = 0, decay = .9999f;
    bool canPlaySound(juce::SynthesiserSound* s) override { return dynamic_cast<PianoSound*>(s) != nullptr; }
    void startNote(int note, float vel, juce::SynthesiserSound*, int) override {
        phase = 0; level = vel * .2f;
        delta = juce::MathConstants<double>::twoPi * juce::MidiMessage::getMidiNoteInHertz(note) / getSampleRate();
        decay = (float) std::exp(-1.0 / (.6 * getSampleRate()));
    }
    void stopNote(float, bool tail) override {
        if (tail) decay = (float) std::exp(-1.0 / (.04 * getSampleRate()));
        else { level = 0; clearCurrentNote(); }
    }
    void pitchWheelMoved(int) override {}
    void controllerMoved(int, int) override {}
    void renderNextBlock(juce::AudioBuffer<float>& out, int start, int n) override {
        if (! isVoiceActive()) return;
        for (int i = start; i < start + n; ++i) {
            const float v = level * (float) (std::sin(phase) + .45 * std::sin(2 * phase) + .2 * std::sin(3 * phase));
            for (int c = 0; c < out.getNumChannels(); ++c) out.addSample(c, i, v);
            phase += delta; level *= decay;
            if (level < .0005f) { clearCurrentNote(); break; }
        }
    }
};

class MamboProcessor : public juce::AudioProcessor {
public:
    mambo::Settings settings;
    std::atomic<double> tempo { 140.0 };      // tempo del reloj interno
    std::atomic<double> hostTempo { 0.0 };    // tempo recibido de FL Studio
    std::atomic<bool> internalPlay { false };

    MamboProcessor() : AudioProcessor(BusesProperties().withOutput("Salida", juce::AudioChannelSet::stereo(), true)) {
        for (int i = 0; i < 24; ++i) synth.addVoice(new PianoVoice());
        synth.addSound(new PianoSound());
        regenerate();
    }

    // Se llama desde la interfaz; el hilo de audio nunca espera.
    void regenerate() {
        auto fresh = mambo::generate(settings);
        const juce::SpinLock::ScopedLockType l(lock);
        pattern.swap(fresh);
        loopSteps = settings.bars * 16.0;
    }

    void prepareToPlay(double rate, int) override { synth.setCurrentPlaybackSampleRate(rate); remaining.fill(0); }
    void releaseResources() override {}

    void processBlock(juce::AudioBuffer<float>& audio, juce::MidiBuffer& midi) override {
        juce::ScopedNoDenormals noDenormals;
        const int n = audio.getNumSamples();
        audio.clear(); midi.clear();

        bool hostPlaying = false; double bpm = tempo.load(), position = internalPos;
        if (auto* head = getPlayHead())
            if (auto info = head->getPosition()) {
                if (auto b = info->getBpm()) hostTempo = *b;
                if (info->getIsPlaying()) {
                    hostPlaying = true;
                    bpm = info->getBpm().orFallback(bpm);
                    position = info->getPpqPosition().orFallback(0.0) * 4.0;
                }
            }
        const bool playing = hostPlaying || internalPlay.load();
        const double stepsPerSample = bpm * 4.0 / 60.0 / getSampleRate();

        // Al detener o saltar en la linea de tiempo se apagan las notas.
        if (! playing || std::abs(position - expected) > .5) allOff(midi);

        for (int p = 0; p < 128; ++p)
            if (remaining[p] > 0) {
                if (remaining[p] < n) { midi.addEvent(juce::MidiMessage::noteOff(1, p), remaining[p]); remaining[p] = 0; }
                else remaining[p] -= n;
            }

        const juce::SpinLock::ScopedTryLockType l(lock);
        if (playing && l.isLocked()) {
            const double end = position + n * stepsPerSample;
            for (const auto& note : pattern) {
                const double t = note.start + std::ceil((position - note.start) / loopSteps) * loopSteps;
                if (t >= end) continue;
                const int at = juce::jlimit(0, n - 1, (int) ((t - position) / stepsPerSample));
                if (remaining[note.pitch] > 0) midi.addEvent(juce::MidiMessage::noteOff(1, note.pitch), at);
                midi.addEvent(juce::MidiMessage::noteOn(1, note.pitch, (juce::uint8) note.vel), at);
                const int off = at + juce::jmax(1, (int) (note.len / stepsPerSample));
                if (off < n) { midi.addEvent(juce::MidiMessage::noteOff(1, note.pitch), off); remaining[note.pitch] = 0; }
                else remaining[note.pitch] = off - n;
            }
        }
        expected = playing ? position + n * stepsPerSample : 0.0;
        internalPos = (internalPlay.load() && ! hostPlaying) ? position + n * stepsPerSample : 0.0;
        synth.renderNextBlock(audio, midi, 0, n);     // el MIDI tambien sale del plugin
    }

    // Guardado dentro del proyecto de FL Studio.
    void getStateInformation(juce::MemoryBlock& data) override {
        const auto& s = settings;
        juce::XmlElement x("Mambo");
        x.setAttribute("key", s.key); x.setAttribute("minor", s.minor); x.setAttribute("prog", juce::String(s.progression));
        x.setAttribute("section", s.section); x.setAttribute("bars", s.bars); x.setAttribute("reg", s.reg);
        x.setAttribute("vars", s.variations); x.setAttribute("cx", s.complexity); x.setAttribute("sy", s.syncopation);
        x.setAttribute("ac", s.accent); x.setAttribute("hu", s.humanize); x.setAttribute("sw", s.swing);
        x.setAttribute("seed", (int) s.seed); x.setAttribute("tempo", tempo.load());
        copyXmlToBinary(x, data);
    }
    void setStateInformation(const void* data, int size) override {
        auto x = getXmlFromBinary(data, size);
        if (x == nullptr || ! x->hasTagName("Mambo")) return;
        auto& s = settings;
        s.key = x->getIntAttribute("key"); s.minor = x->getBoolAttribute("minor", true);
        s.progression = x->getStringAttribute("prog", "1 4 5 4").toStdString();
        s.section = x->getIntAttribute("section"); s.bars = x->getIntAttribute("bars", 8); s.reg = x->getIntAttribute("reg", 1);
        s.variations = x->getIntAttribute("vars", 4);
        auto f = [&](const char* k, float d) { return (float) x->getDoubleAttribute(k, d); };
        s.complexity = f("cx", .5f); s.syncopation = f("sy", .5f); s.accent = f("ac", .7f);
        s.humanize = f("hu", .15f); s.swing = f("sw", 0.f);
        s.seed = (unsigned) x->getIntAttribute("seed", 1); tempo = x->getDoubleAttribute("tempo", 140.0);
        regenerate();
    }

    const juce::String getName() const override { return "Mambo de Calle"; }
    bool acceptsMidi() const override { return true; }
    bool producesMidi() const override { return true; }
    double getTailLengthSeconds() const override { return 0.5; }
    int getNumPrograms() override { return 1; }
    int getCurrentProgram() override { return 0; }
    void setCurrentProgram(int) override {}
    const juce::String getProgramName(int) override { return {}; }
    void changeProgramName(int, const juce::String&) override {}
    bool hasEditor() const override { return true; }
    juce::AudioProcessorEditor* createEditor() override;

private:
    void allOff(juce::MidiBuffer& midi) {
        for (int p = 0; p < 128; ++p)
            if (remaining[p] > 0) { midi.addEvent(juce::MidiMessage::noteOff(1, p), 0); remaining[p] = 0; }
    }
    juce::Synthesiser synth;
    juce::SpinLock lock;
    std::vector<mambo::Note> pattern;
    std::array<int, 128> remaining {};
    double loopSteps = 128, internalPos = 0, expected = 0;
};
