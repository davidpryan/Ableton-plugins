#pragma once
// Drawn LFO shapes: a list of breakpoints (x, y in 0..1) with a curve amount per segment.
// JUCE-free so the engine tests can use it.
#include <algorithm>
#include <array>
#include <atomic>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <string>
#include <vector>

namespace motion
{
struct Point
{
    float x = 0.f, y = 0.f;
    float c = 0.f; // curve of the segment that starts at this point: -1 (slow start) .. +1 (fast start)
};

using Shape = std::vector<Point>;

// Bend a 0..1 ramp. c > 0 rises fast then eases (convex), c < 0 starts slow (concave).
inline float bend (float t, float c)
{
    if (std::fabs (c) < 1.0e-4f) return t;
    if (c > 0.f) return 1.f - std::pow (1.f - t, 1.f + 8.f * c);
    return std::pow (t, 1.f - 8.f * c);
}

// Keeps points sorted, clamped, and pinned to x = 0 and x = 1 at the ends.
inline void sanitize (Shape& s)
{
    for (auto& p : s)
    {
        p.x = std::clamp (std::isfinite (p.x) ? p.x : 0.f, 0.f, 1.f);
        p.y = std::clamp (std::isfinite (p.y) ? p.y : 0.f, 0.f, 1.f);
        p.c = std::clamp (std::isfinite (p.c) ? p.c : 0.f, -1.f, 1.f);
    }
    std::stable_sort (s.begin(), s.end(), [] (const Point& a, const Point& b) { return a.x < b.x; });
    if (s.empty()) s = { { 0.f, 1.f, 0.f }, { 1.f, 1.f, 0.f } };
    if (s.size() == 1) s.push_back ({ 1.f, s[0].y, 0.f });
    s.front().x = 0.f;
    s.back().x = 1.f;
    if (s.size() > 64) s.resize (64), s.back().x = 1.f;
}

inline float evaluate (const Shape& s, float x)
{
    if (s.empty()) return 1.f;
    if (x <= s.front().x) return s.front().y;
    for (size_t i = 1; i < s.size(); ++i)
    {
        const auto& a = s[i - 1];
        const auto& b = s[i];
        if (x <= b.x)
        {
            const float w = b.x - a.x;
            if (w <= 1.0e-6f) return b.y;
            return a.y + (b.y - a.y) * bend ((x - a.x) / w, a.c);
        }
    }
    return s.back().y;
}

inline std::string serialize (const Shape& s)
{
    std::string out;
    char buf[64];
    for (size_t i = 0; i < s.size(); ++i)
    {
        std::snprintf (buf, sizeof (buf), "%s%.4f,%.4f,%.3f", i ? ";" : "", s[i].x, s[i].y, s[i].c);
        out += buf;
    }
    return out;
}

inline Shape parse (const std::string& text)
{
    Shape s;
    size_t start = 0;
    while (start < text.size())
    {
        size_t end = text.find (';', start);
        if (end == std::string::npos) end = text.size();
        const std::string item = text.substr (start, end - start);
        Point p;
        float v[3] = { 0.f, 0.f, 0.f };
        int n = 0;
        const char* c = item.c_str();
        while (n < 3 && *c)
        {
            char* e = nullptr;
            v[n] = std::strtof (c, &e);
            if (e == c) break;
            ++n;
            c = e;
            while (*c == ',' || *c == ' ') ++c;
        }
        if (n >= 2)
        {
            p.x = v[0]; p.y = v[1]; p.c = n >= 3 ? v[2] : 0.f;
            s.push_back (p);
        }
        start = end + 1;
    }
    sanitize (s);
    return s;
}

// Lock-free lookup table the audio thread reads while the UI redraws a shape.
constexpr int kTableSize = 512;
struct ShapeTable
{
    std::array<std::atomic<float>, kTableSize + 1> v;
    ShapeTable() { for (auto& a : v) a.store (1.f, std::memory_order_relaxed); }

    void render (const Shape& s)
    {
        for (int i = 0; i <= kTableSize; ++i)
            v[(size_t) i].store (evaluate (s, (float) i / (float) kTableSize), std::memory_order_relaxed);
    }

    float read (float phase) const
    {
        phase = std::clamp (phase, 0.f, 1.f);
        const float f = phase * (float) kTableSize;
        const int i = std::min ((int) f, kTableSize - 1);
        const float fr = f - (float) i;
        const float a = v[(size_t) i].load (std::memory_order_relaxed);
        const float b = v[(size_t) i + 1].load (std::memory_order_relaxed);
        return a + (b - a) * fr;
    }
};

// ---- built-in shapes for the shape menu and presets ----
struct NamedShape { const char* name; const char* points; };

inline const std::vector<NamedShape>& shapeLibrary()
{
    static const std::vector<NamedShape> lib = {
        { "Flat (no effect)", "0,1,0;1,1,0" },
        { "Sine", "0,0.5,0.5;0.25,1,-0.5;0.5,0.5,0.5;0.75,0,-0.5;1,0.5,0" },
        { "Triangle", "0,0,0;0.5,1,0;1,0,0" },
        { "Saw Up", "0,0,0;1,1,0" },
        { "Saw Down", "0,1,0;1,0,0" },
        { "Square", "0,1,0;0.499,1,0;0.5,0,0;0.999,0,0;1,1,0" },
        { "Duck", "0,0,0.6;0.45,1,0;1,1,0" },
        { "Hard Duck", "0,0,0;0.12,0,0.7;0.5,1,0;1,1,0" },
        { "Swell", "0,0,-0.6;0.9,1,0;0.97,1,0;1,0,0" },
        { "Gate 8ths", "0,1,0;0.249,1,0;0.25,0,0;0.499,0,0;0.5,1,0;0.749,1,0;0.75,0,0;1,0,0" },
        { "Gate 3+3+2", "0,1,0;0.25,1,0;0.25,0,0;0.375,0,0;0.375,1,0;0.625,1,0;0.625,0,0;0.75,0,0;0.75,1,0;0.95,1,0;0.95,0,0;1,0,0" },
        { "Stairs", "0,0,0;0.249,0,0;0.25,0.33,0;0.499,0.33,0;0.5,0.66,0;0.749,0.66,0;0.75,1,0;1,1,0" },
        { "Bounce", "0,1,0.7;0.25,0,-0.7;0.5,0.7,0.7;0.75,0.1,-0.7;1,1,0" },
        { "Wobble", "0,0.5,0.6;0.125,1,-0.6;0.25,0.5,0.6;0.375,0,-0.6;0.5,0.5,0.6;0.625,1,-0.6;0.75,0.5,0.6;0.875,0,-0.6;1,0.5,0" },
        { "Pulse", "0,1,0.8;0.15,0,0;1,0,0" },
        { "Rise", "0,0,-0.7;1,1,0" },
    };
    return lib;
}
} // namespace motion
