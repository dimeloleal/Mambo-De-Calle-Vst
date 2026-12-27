// Motor de tumbaos: C++ puro, sin JUCE, para poder probarlo por separado.
#pragma once
#include <algorithm>
#include <cmath>
#include <cstdlib>
#include <random>
#include <sstream>
#include <string>
#include <vector>

namespace mambo {
enum Section { Verso, Coro, Mambo, Intro, Final };
struct Note { double start, len; int pitch, vel; };   // tiempos en semicorcheas (16 por compas)
struct Settings {
    int key = 0; bool minor = true; std::string progression = "1 4 5 4";
    int section = Verso, bars = 8, reg = 1, variations = 4;
    float complexity = .5f, syncopation = .5f, accent = .7f, humanize = .15f, swing = 0.f;
    unsigned seed = 1;
};

// Celdas de medio compas. 1,2,3 = notas del acorde; 4 = bajo una octava arriba;
// O = octavas; C = acorde; . = silencio.
inline const char* const* cells(int s) {
    static const char* verso[8] = {"1...3.2.", "..2.3...", "1..2..3.", "..C...C.", "1.....3.", "..3.2.1.", "C..C....", "..2...4."};
    static const char* coro[8]  = {"1.23.1.3", "O.2.3O.2", ".32.1.23", "C.1.C.23", "1.3.42.3", ".C.1.C.3", "O..23.4.", "1.2.3.23"};
    static const char* mambo[8] = {"O.23O.34", "1234.321", ".3O.23O.", "C.23.C23", "43.21.34", "O23.O42.", ".C23C.34", "12.42.34"};
    return s == Verso ? verso : s == Mambo ? mambo : coro;
}

// Acorde diatonico; en menor el V es mayor, y el V lleva septima.
inline std::vector<int> chordFor(const Settings& s, int degree) {
    static const int maj[7] = {0,2,4,5,7,9,11}, mnr[7] = {0,2,3,5,7,8,10};
    const int* sc = s.minor ? mnr : maj;
    const int d = degree - 1, count = degree == 5 ? 4 : 3;
    std::vector<int> pcs;
    for (int i = 0; i < count; ++i) {
        const int x = d + 2 * i;
        int semi = sc[x % 7] + 12 * (x / 7);
        if (s.minor && degree == 5 && i == 1) ++semi;
        pcs.push_back((s.key + semi) % 12);
    }
    return pcs;
}

// Inversion: cada nota se coloca cerca del centro anterior (conduccion de voces).
inline std::vector<int> voice(const std::vector<int>& pcs, int center) {
    std::vector<int> v;
    for (int pc : pcs) {
        int p = pc;
        while (p < center - 6) p += 12;
        v.push_back(p);
    }
    std::sort(v.begin(), v.end());
    return v;
}

inline std::vector<int> parse(const std::string& text) {
    std::istringstream in(text);
    std::vector<int> out; std::string t;
    while (in >> t) { const int d = std::atoi(t.c_str()); if (d >= 1 && d <= 7) out.push_back(d); }
    if (out.empty()) out = {1, 5};
    return out;
}

inline std::vector<Note> generate(const Settings& s) {
    std::mt19937 rng(s.seed * 7919u + (unsigned) s.section);
    auto pick = [&](int n) { return (int) (rng() % (unsigned) n); };
    auto uni  = [&] { return (float) (rng() % 10000u) / 10000.f; };

    // Frase de dos compases (4 celdas) que se repite con pequenos cambios: no es azar nota a nota.
    int phrase[4];
    for (int& p : phrase) p = pick(8);
    const auto prog = parse(s.progression);
    const int center = 48 + 12 * s.reg + 6;
    std::vector<Note> out;

    auto add = [&](double start, double len, int pitch, int vel) {
        const int slot = (int) start;
        if (slot % 2 == 1) start += s.swing * .35;
        start = std::max(0.0, start + (uni() - .5f) * s.humanize * .5f);
        vel += (int) ((uni() - .5f) * s.humanize * 30.f);
        out.push_back({start, len, std::clamp(pitch, 0, 127), std::clamp(vel, 1, 127)});
    };

    for (int bar = 0; bar < s.bars; ++bar) {
        const auto chord = voice(chordFor(s, prog[(size_t) bar % prog.size()]), center);
        const auto next  = voice(chordFor(s, prog[(size_t) (bar + 1) % prog.size()]), center);

        if (s.section == Final && bar == s.bars - 1) {       // golpe de cierre
            for (int p : chord) add(bar * 16, 8, p, 118);
            add(bar * 16, 8, chord[0] - 12, 118);
            break;
        }
        std::string pat;
        for (int half = 0; half < 2; ++half) {
            int c = phrase[(bar % 2) * 2 + half];
            if (bar % 4 == 3 && half == 1) c = pick(8);      // respuesta al final de cada 4
            pat += cells(s.section)[c];
        }
        if (s.section == Mambo && bar % 4 == 3) pat.replace(12, 4, "1234");   // relleno

        for (int i = 0; i < 16; ++i) {
            char ch = pat[(size_t) i];
            if (ch == '.') {                                  // complejidad: notas de paso
                const float density = s.section == Verso ? .12f : s.section == Mambo ? .55f : .3f;
                if (i % 2 == 0 || uni() >= s.complexity * density) continue;
                ch = (char) ('1' + pick(3));
            }
            if (s.section == Intro && bar < s.bars / 2 && i % 4 != 0) continue;   // entrada gradual

            const bool strong = i % 4 == 0, off = i % 4 == 2;
            int vel = 76 + (int) (s.accent * (off ? 34.f : strong ? 22.f : 0.f));
            if (s.section == Verso) vel -= 10;
            if (s.section == Mambo) vel += 8;

            std::vector<int> pitches;
            if (ch == 'C') pitches = chord;
            else if (ch == 'O') pitches = {chord[0], chord[0] + 12};
            else if (ch == '4') pitches = {chord[0] + 12};
            else pitches = {chord[(size_t) (ch - '1')]};

            // Sincopa: la ultima semicorchea anticipa el acorde siguiente.
            double start = bar * 16 + i;
            if (i >= 14 && bar + 1 < s.bars && uni() < s.syncopation) {
                pitches = {next[0], next[0] + 12};
                vel += 8;
            } else if (strong && i > 0 && uni() < s.syncopation * .6f) start -= 1;   // adelanta el pulso

            for (int p : pitches) add(start, ch == 'C' ? 1.6 : .85, p, vel);
        }
    }
    // Evita que una misma nota se solape consigo misma.
    std::stable_sort(out.begin(), out.end(), [](const Note& a, const Note& b) { return a.start < b.start; });
    std::vector<Note> clean;
    for (const auto& n : out) {
        bool duplicate = false;
        for (auto it = clean.rbegin(); it != clean.rend(); ++it)
            if (it->pitch == n.pitch) {
                if (n.start - it->start < .25) duplicate = true;
                else it->len = std::min(it->len, n.start - it->start - .05);
                break;
            }
        if (! duplicate) clean.push_back(n);
    }
    return clean;
}
}
