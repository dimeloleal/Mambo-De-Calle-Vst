// Interfaz: portada al centro, controles a los lados (negro y dorado).
#pragma once
#include "Plugin.h"
#include <BinaryData.h>

class MamboEditor : public juce::AudioProcessorEditor, private juce::Timer {
    struct DragButton : juce::TextButton {
        std::function<void()> onDragOut;
        void mouseDrag(const juce::MouseEvent& e) override { if (e.getDistanceFromDragStart() > 6 && onDragOut) onDragOut(); }
        void mouseUp(const juce::MouseEvent& e) override { dragging = false; juce::TextButton::mouseUp(e); }
        bool dragging = false;
    };
public:
    explicit MamboEditor(MamboProcessor& p) : AudioProcessorEditor(p), proc(p) {
        art = juce::ImageCache::getFromMemory(BinaryData::portada_jpg, BinaryData::portada_jpgSize);
        const auto gold = juce::Colour(0xffe5c577);
        auto& lf = getLookAndFeel();
        lf.setColour(juce::Slider::thumbColourId, gold);
        lf.setColour(juce::Slider::trackColourId, juce::Colour(0xff9b7427));
        lf.setColour(juce::TextButton::buttonColourId, juce::Colour(0xff1b1710));
        lf.setColour(juce::ComboBox::backgroundColourId, juce::Colour(0xff15120d));
        lf.setColour(juce::ComboBox::outlineColourId, juce::Colour(0xff8d7236));

        fill(key, {"C","C#","D","Eb","E","F","F#","G","Ab","A","Bb","B"});
        fill(scale, {"Mayor", "Menor"});
        fill(preset, {"1 5", "1 4 5 4", "1 6 2 5", "1 4 1 5", "1 7 6 5"});
        fill(section, {"Verso", "Coro", "Mambo", "Introduccion", "Final"});
        fill(bars, {"4 compases", "8 compases", "16 compases", "32 compases"});
        fill(reg, {"Grave", "Medio", "Agudo"});
        addAndMakeVisible(prog);
        prog.onReturnKey = prog.onFocusLost = [this] { apply(); };
        preset.onChange = [this] { prog.setText(preset.getText(), false); apply(); };

        const char* names[] = {"Tempo", "Complejidad", "Sincopa", "Acentos", "Humanizar", "Swing", "Variaciones"};
        for (int i = 0; i < 7; ++i) {
            auto& s = sliders[i];
            s.setSliderStyle(juce::Slider::LinearHorizontal);
            s.setTextBoxStyle(juce::Slider::TextBoxRight, false, 56, 22);
            if (i == 0) s.setRange(100, 200, 1); else if (i == 6) s.setRange(1, 16, 1); else s.setRange(0, 100, 1);
            s.onValueChange = [this] { apply(); };
            labels[i].setText(names[i], juce::dontSendNotification);
            addAndMakeVisible(s); addAndMakeVisible(labels[i]);
        }
        button(generate, "Generar", [this] { apply(); });
        button(variation, "Nueva variacion", [this] { ++proc.settings.seed; apply(); });
        button(play, "Reproducir", [this] { proc.internalPlay = true; });
        button(stop, "Detener", [this] { proc.internalPlay = false; });
        button(save, "Exportar MIDI", [this] { exportFiles(); });
        button(reset, "Restablecer", [this] { proc.settings = {}; proc.tempo = 140; refresh(); proc.regenerate(); });
        drag.setButtonText("Arrastrar MIDI a FL Studio");
        drag.onDragOut = [this] { dragOut(); };
        addAndMakeVisible(drag);

        refresh();
        setSize(1100, 620);
        startTimerHz(5);
    }

    void paint(juce::Graphics& g) override {
        g.fillAll(juce::Colour(0xff0e0d0d));
        g.drawImage(art, juce::Rectangle<float>(290, 50, 520, 520));
        g.setColour(juce::Colour(0xffe5c577));
        const char* titles[] = {"Tonalidad", "Escala", "Progresiones", "Grados (1-7)", "Seccion", "Duracion", "Registro"};
        for (int i = 0; i < 7; ++i) g.drawText(titles[i], 20, 20 + i * 44, 100, 30, juce::Justification::centredLeft);
    }

    void resized() override {
        juce::Component* left[] = {&key, &scale, &preset, &prog, &section, &bars, &reg};
        for (int i = 0; i < 7; ++i) left[i]->setBounds(120, 20 + i * 44, 180, 30);
        for (int i = 0; i < 7; ++i) {
            labels[i].setBounds(810, 20 + i * 44, 95, 30);
            sliders[i].setBounds(905, 20 + i * 44, 180, 30);
        }
        generate.setBounds(20, 360, 280, 70);
        variation.setBounds(20, 442, 280, 44);
        play.setBounds(810, 360, 133, 50);
        stop.setBounds(952, 360, 133, 50);
        save.setBounds(810, 422, 275, 44);
        reset.setBounds(810, 478, 275, 36);
        drag.setBounds(330, 560, 440, 44);
    }

private:
    void fill(juce::ComboBox& c, const juce::StringArray& items) {
        c.addItemList(items, 1); c.onChange = [this] { apply(); }; addAndMakeVisible(c);
    }
    void button(juce::TextButton& b, const char* text, std::function<void()> fn) {
        b.setButtonText(text); b.onClick = std::move(fn); addAndMakeVisible(b);
    }
    // Ajustes -> controles
    void refresh() {
        const auto& s = proc.settings;
        const auto quiet = juce::dontSendNotification;
        key.setSelectedId(s.key + 1, quiet); scale.setSelectedId(s.minor ? 2 : 1, quiet);
        prog.setText(s.progression, false); section.setSelectedId(s.section + 1, quiet);
        bars.setSelectedId(s.bars == 4 ? 1 : s.bars == 8 ? 2 : s.bars == 16 ? 3 : 4, quiet);
        reg.setSelectedId(s.reg + 1, quiet);
        const double v[] = {proc.tempo.load(), s.complexity * 100, s.syncopation * 100, s.accent * 100,
                            s.humanize * 100, s.swing * 100, (double) s.variations};
        for (int i = 0; i < 7; ++i) sliders[i].setValue(v[i], quiet);
    }
    // Controles -> ajustes, y regenera
    void apply() {
        auto& s = proc.settings;
        s.key = key.getSelectedId() - 1; s.minor = scale.getSelectedId() == 2;
        s.progression = prog.getText().toStdString(); s.section = section.getSelectedId() - 1;
        s.bars = 4 << (bars.getSelectedId() - 1); s.reg = reg.getSelectedId() - 1;
        proc.tempo = sliders[0].getValue();
        s.complexity = (float) sliders[1].getValue() / 100; s.syncopation = (float) sliders[2].getValue() / 100;
        s.accent = (float) sliders[3].getValue() / 100; s.humanize = (float) sliders[4].getValue() / 100;
        s.swing = (float) sliders[5].getValue() / 100; s.variations = (int) sliders[6].getValue();
        proc.regenerate();
    }
    double bpm() const { const double h = proc.hostTempo.load(); return h > 0 ? h : proc.tempo.load(); }
    bool writeMidi(const juce::File& f, const mambo::Settings& s) const {
        const auto data = mambo::toMidi(mambo::generate(s), bpm());
        return f.replaceWithData(data.data(), data.size());
    }
    void dragOut() {
        if (drag.dragging) return;
        auto f = juce::File::getSpecialLocation(juce::File::tempDirectory)
                     .getChildFile("MamboDeCalle_" + juce::String((int) proc.settings.seed) + ".mid");
        if (writeMidi(f, proc.settings)) {
            drag.dragging = true;
            juce::DragAndDropContainer::performExternalDragDropOfFiles({f.getFullPathName()}, false, &drag);
        }
    }
    // Guarda tantas variaciones como indique el control.
    void exportFiles() {
        chooser = std::make_unique<juce::FileChooser>("Elige una carpeta");
        chooser->launchAsync(juce::FileBrowserComponent::openMode | juce::FileBrowserComponent::canSelectDirectories,
            [this](const juce::FileChooser& c) {
                const auto dir = c.getResult();
                if (! dir.isDirectory()) return;
                for (int i = 0; i < proc.settings.variations; ++i) {
                    auto s = proc.settings; s.seed += (unsigned) i;
                    writeMidi(dir.getNonexistentChildFile("MamboDeCalle_" + juce::String((int) s.seed), ".mid"), s);
                }
            });
    }
    void timerCallback() override {      // muestra el tempo de FL Studio
        const double h = proc.hostTempo.load();
        sliders[0].setEnabled(h <= 0);
        if (h > 0) sliders[0].setValue(h, juce::dontSendNotification);
    }

    MamboProcessor& proc;
    juce::Image art;
    juce::ComboBox key, scale, preset, section, bars, reg;
    juce::TextEditor prog;
    juce::Slider sliders[7];
    juce::Label labels[7];
    juce::TextButton generate, variation, play, stop, save, reset;
    DragButton drag;
    std::unique_ptr<juce::FileChooser> chooser;
};
