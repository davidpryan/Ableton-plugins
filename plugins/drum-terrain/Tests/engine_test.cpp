#include "Engine/TerrainEngine.h"
#include "Engine/MapData.h"
#include <cmath>
#include <cstdio>
#include <cstring>
#include <vector>

using namespace dt;
static int failures = 0;
#define CHECK(c) do { if (!(c)) { ++failures; std::printf("FAIL line %d: %s\n", __LINE__, #c); } } while (0)

static std::vector<Hit> run(const Settings& s, double start, double end) {
    std::vector<Hit> h(4096);
    h.resize((size_t) collectHits(s, start, end, h.data(), (int) h.size()));
    return h;
}
static int countOutput(const std::vector<Hit>& h, int output) {
    int n = 0;
    for (const auto& x : h) n += x.output == output;
    return n;
}

int main() {
    // every row is one bar, and the anchors come back exactly
    for (const auto& map : data::kMapData)
        for (const auto& p : map)
            for (const char* r : { p.bottomLeft, p.bottomRight, p.topLeft, p.topRight, p.centre, p.turn })
                CHECK(std::strlen(r) == 16);
    for (int m = 0; m < kMaps; ++m)
        for (int p = 0; p < kParts; ++p)
            for (int i = 0; i < 16; ++i) {
                const auto& d = data::kMapData[m][p];
                auto v = [&](const char* r) { return r[i] == '.' ? 0.f : (float) (r[i] - '0'); };
                CHECK(std::abs(weightAt(m, p, 0, 0, i) - v(d.bottomLeft)) < 1e-4f);
                CHECK(std::abs(weightAt(m, p, 1, 0, i) - v(d.bottomRight)) < 1e-4f);
                CHECK(std::abs(weightAt(m, p, 0, 1, i) - v(d.topLeft)) < 1e-4f);
                CHECK(std::abs(weightAt(m, p, 1, 1, i) - v(d.topRight)) < 1e-4f);
                CHECK(std::abs(weightAt(m, p, .5f, .5f, i) - v(d.centre)) < 1e-4f);
                for (float t = 0; t < 1.f; t += 0.02f)        // blending is continuous
                    CHECK(std::abs(weightAt(m, p, t, .3f, i) - weightAt(m, p, t + .02f, .3f, i)) < 1.f);
            }

    Settings s;
    s.x = 0; s.y = 0;
    // density adds notes and never removes them
    for (int m = 0; m < kMaps; ++m) {
        s.map = m;
        for (int p = 0; p < kParts; ++p) {
            int last = 0;
            for (int d = 0; d <= 10; ++d) {
                s.parts[(size_t) p].density = d / 10.f;
                const int n = countOutput(run(s, 0, 16), p);
                CHECK(n >= last);
                if (d == 0) CHECK(n == 0);
                last = n;
            }
            CHECK(last > 0);
            s.parts[(size_t) p].density = 0.5f;
        }
    }
    s.map = 0;
    CHECK(countOutput(run(s, 0, 4), 0) == 4);      // Foundry bottom left: four on the floor

    // block boundaries do not lose or double a hit, and negative positions work
    for (auto& p : s.parts) { p.density = 0.8f; p.random = 0.6f; p.echo = 0.4f; }
    s.swing = 0.66f;
    const auto whole = run(s, -4, 28);
    std::vector<Hit> pieces;
    for (int i = 0; i < 3200; ++i) {
        const auto h = run(s, -4 + i * 0.01, -4 + (i + 1) * 0.01);
        pieces.insert(pieces.end(), h.begin(), h.end());
    }
    CHECK(whole.size() > 100 && whole.size() == pieces.size());
    for (size_t i = 0; i < whole.size() && i < pieces.size(); ++i)
        CHECK(std::abs(whole[i].time - pieces[i].time) < 1e-9 && whole[i].output == pieces[i].output);

    // echoes sit between hits
    int echoes = 0;
    for (long long t = 0; t < 64; ++t)
        for (int p = 0; p < kParts; ++p)
            if (echoVelocity(s, p, t) > 0) { ++echoes; CHECK(partVelocity(s, p, t) == 0); }
    CHECK(echoes > 0);

    // lock holds one part still while the others move
    for (auto& p : s.parts) { p.random = 0; p.echo = 0; }
    s.parts[0].locked = true; s.parts[0].lockX = 0; s.parts[0].lockY = 0;
    const int kicks = countOutput(run(s, 0, 16), 0), hats = countOutput(run(s, 0, 16), 2);
    s.x = 1; s.y = 1;
    CHECK(countOutput(run(s, 0, 16), 0) == kicks);
    CHECK(countOutput(run(s, 0, 16), 2) != hats);

    // length restarts the beat
    s.length = 6;
    for (long long t = 0; t < 30; ++t) CHECK(partVelocity(s, 2, t) == partVelocity(s, 2, t + 6));
    s.resetTick = 3;
    CHECK(partVelocity(s, 2, 3) == partVelocity(Settings(s), 2, 9));

    // swing delays only the off steps
    Settings w; w.parts[2].density = 1.f; w.x = 0; w.y = 1; w.swing = 0.75f;
    for (const auto& h : run(w, 0, 4))
        if (h.output == 2) { const double f = std::fmod(h.time, 0.5); CHECK(std::abs(f) < 1e-9 || std::abs(f - 0.375) < 1e-9); }

    // accent widens the velocity spread; mute silences
    Settings a; a.parts[2].density = 1.f;
    auto spread = [&] { int lo = 127, hi = 0; for (long long t = 0; t < 16; ++t) if (int v = partVelocity(a, 2, t)) { lo = v < lo ? v : lo; hi = v > hi ? v : hi; } return hi - lo; };
    a.parts[2].accent = 0; CHECK(spread() == 0);
    a.parts[2].accent = 1; CHECK(spread() > 30);
    a.parts[2].mute = true; CHECK(countOutput(run(a, 0, 8), 2) == 0);

    const auto midi = exportMidiFile(Settings {}, 2, 120, 1);
    CHECK(midi.size() > 60 && std::memcmp(midi.data(), "MThd", 4) == 0);

    std::printf(failures ? "%d failure(s)\n" : "all engine tests passed\n", failures);
    return failures ? 1 : 0;
}
