// Chord Engine - text (de)serialisation of the manual chord map. Format: "key:off,off,off;key:..." (offsets relative to the key).
#pragma once
#include "ChordEngine.h"
#include <cstdlib>
#include <sstream>
#include <string>

namespace ce {

inline std::string mapToString(const ChordMap& m) {
    std::ostringstream o; bool first = true;
    for (int k = 0; k < 128; ++k) {
        const auto& c = m.c[(size_t) k];
        if (c.n <= 0) continue;
        if (!first) o << ';';
        first = false;
        o << k << ':';
        for (int i = 0; i < c.n; ++i) o << (i ? "," : "") << (int) c.off[(size_t) i];
    }
    return o.str();
}

inline bool mapFromString(const std::string& s, ChordMap& m) {
    for (auto& c : m.c) c = MapChord {};
    size_t i = 0;
    while (i < s.size()) {
        size_t e = s.find(';', i); if (e == std::string::npos) e = s.size();
        const std::string item = s.substr(i, e - i);
        i = e + 1;
        const size_t colon = item.find(':');
        if (colon == std::string::npos) continue;
        const int key = std::atoi(item.substr(0, colon).c_str());
        if (key < 0 || key > 127) continue;
        MapChord mc;
        size_t j = colon + 1;
        while (j <= item.size() && mc.n < kMaxChordNotes) {
            size_t f = item.find(',', j); if (f == std::string::npos) f = item.size();
            if (f > j) { const int v = std::atoi(item.substr(j, f - j).c_str()); mc.off[(size_t) mc.n++] = (int8_t) std::clamp(v, -127, 127); }
            j = f + 1;
        }
        m.c[(size_t) key] = mc;
    }
    return true;
}

} // namespace ce
