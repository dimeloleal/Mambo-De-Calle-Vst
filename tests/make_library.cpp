// Prueba del motor y biblioteca de 1000 patrones (5 secciones x 100).
#include "../Source/MidiExport.h"
#include <cassert>
#include <cstdio>
#include <filesystem>
#include <fstream>
#include <set>

int main() {
    const char* sections[] = {"Verso", "Coro", "Mambo", "Intro", "Final"};
    const char* keys[] = {"C","Cs","D","Eb","E","F","Fs","G","Ab","A","Bb","B"};
    const char* major[] = {"1 5", "1 4 5 4", "1 6 2 5", "1 4 1 5"};
    const char* minor[] = {"1 5", "1 4 5 4", "1 7 6 5", "1 4 1 5"};
    std::set<std::vector<uint8_t>> unique;
    for (int sec = 0; sec < 5; ++sec)
        for (int i = 0; i < 100; ++i) {
            mambo::Settings s;
            s.section = sec; s.key = i % 12; s.minor = (i / 12) % 2 == 0;
            s.progression = (s.minor ? minor : major)[(i / 3) % 4];
            s.bars = i % 2 ? 8 : 4; s.seed = (unsigned) (sec * 100 + i + 1);
            const auto notes = mambo::generate(s);
            assert(! notes.empty());
            for (const auto& n : notes) assert(n.len > 0 && n.start < s.bars * 16 && n.pitch > 30 && n.pitch < 100);
            const auto data = mambo::toMidi(notes, 140);
            unique.insert(data);
            const std::filesystem::path dir = std::filesystem::path("Patrones") / sections[sec];
            std::filesystem::create_directories(dir);
            char name[96];
            std::snprintf(name, sizeof name, "%s_%03d_%s%s_%dc_140bpm.mid", sections[sec], i + 1, keys[s.key], s.minor ? "m" : "", s.bars);
            std::ofstream(dir / name, std::ios::binary).write((const char*) data.data(), (std::streamsize) data.size());
        }
    std::printf("500 archivos, %zu distintos\n", unique.size());
    return unique.size() == 500 ? 0 : 1;
}
