// Archivo MIDI estandar (tipo 0, 480 ticks por negra).
#pragma once
#include "Generator.h"
#include <cstdint>
#include <tuple>

namespace mambo {
inline std::vector<uint8_t> toMidi(const std::vector<Note>& notes, double bpm) {
    std::vector<std::tuple<long, int, int, int>> ev;      // tick, orden, nota, velocidad
    for (const auto& n : notes) {
        const long on = std::lround(n.start * 120), off = std::lround((n.start + n.len) * 120);
        ev.push_back({on, 1, n.pitch, n.vel});
        ev.push_back({std::max(off, on + 1), 0, n.pitch, 0});
    }
    std::sort(ev.begin(), ev.end());
    std::vector<uint8_t> t;
    const long us = std::lround(60000000.0 / bpm);
    t = {0, 0xFF, 0x51, 3, uint8_t(us >> 16), uint8_t(us >> 8), uint8_t(us), 0, 0xFF, 0x58, 4, 4, 2, 24, 8};
    long last = 0;
    for (const auto& [tick, order, pitch, vel] : ev) {
        const long d = tick - last; last = tick;
        if (d >= 16384) t.push_back(uint8_t(0x80 | (d >> 14)));
        if (d >= 128) t.push_back(uint8_t(0x80 | ((d >> 7) & 127)));
        t.push_back(uint8_t(d & 127));
        t.push_back(order ? 0x90 : 0x80); t.push_back(uint8_t(pitch)); t.push_back(uint8_t(vel));
    }
    t.insert(t.end(), {0, 0xFF, 0x2F, 0});
    std::vector<uint8_t> f = {'M','T','h','d',0,0,0,6,0,0,0,1,1,0xE0,'M','T','r','k'};
    for (int sh = 24; sh >= 0; sh -= 8) f.push_back(uint8_t(t.size() >> sh));
    f.insert(f.end(), t.begin(), t.end());
    return f;
}
}
