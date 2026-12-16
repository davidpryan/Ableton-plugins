#include "Lfo.h"
#include <cmath>

namespace tessera
{

float LfoShape::bend (float t, float curve) noexcept
{
    if (std::abs (curve) < 1.0e-4f) return t;
    // exponential-style bend that keeps endpoints fixed
    const float k = curve * 8.0f;
    return (std::exp (k * t) - 1.0f) / (std::exp (k) - 1.0f);
}

float LfoShape::evaluate (float x) const
{
    if (points.empty()) return 0.5f;
    x = juce::jlimit (0.0f, 1.0f, x);
    for (size_t i = 0; i + 1 < points.size(); ++i)
    {
        const auto& a = points[i];
        const auto& b = points[i + 1];
        if (x >= a.x && x <= b.x)
        {
            const float w = b.x - a.x;
            if (w <= 1.0e-6f) return b.y;
            const float t = bend ((x - a.x) / w, a.curve);
            return a.y + (b.y - a.y) * t;
        }
    }
    return points.back().y;
}

void LfoShape::renderTable (float* table) const
{
    for (int i = 0; i <= kTableSize; ++i)
        table[i] = juce::jlimit (0.0f, 1.0f, evaluate ((float) i / kTableSize));
}

juce::ValueTree LfoShape::toValueTree() const
{
    juce::ValueTree v ("LfoShape");
    v.setProperty ("kind", (int) kind, nullptr);
    v.setProperty ("name", name, nullptr);
    juce::String pts;
    for (auto& p : points)
        pts << juce::String (p.x, 5) << "," << juce::String (p.y, 5) << "," << juce::String (p.curve, 4) << ";";
    v.setProperty ("points", pts, nullptr);
    return v;
}

LfoShape LfoShape::fromValueTree (const juce::ValueTree& v)
{
    LfoShape s;
    s.kind = (Kind) juce::jlimit (0, 2, (int) v.getProperty ("kind", 0));
    s.name = v.getProperty ("name", "Custom").toString();
    s.points.clear();
    for (auto& tok : juce::StringArray::fromTokens (v.getProperty ("points").toString(), ";", ""))
    {
        auto parts = juce::StringArray::fromTokens (tok, ",", "");
        if (parts.size() >= 2)
            s.points.push_back ({ juce::jlimit (0.0f, 1.0f, parts[0].getFloatValue()), juce::jlimit (0.0f, 1.0f, parts[1].getFloatValue()),
                                  parts.size() > 2 ? juce::jlimit (-1.0f, 1.0f, parts[2].getFloatValue()) : 0.0f });
    }
    std::sort (s.points.begin(), s.points.end(), [] (const Point& a, const Point& b) { return a.x < b.x; });
    if (s.points.size() < 2) return sine();
    s.points.front().x = 0.0f;
    s.points.back().x = 1.0f;
    return s;
}

LfoShape LfoShape::sine()
{
    LfoShape s; s.name = "Sine";
    // four bent segments approximate a sine closely
    s.points = { { 0.0f, 0.5f, -0.18f }, { 0.25f, 1.0f, 0.18f }, { 0.5f, 0.5f, -0.18f }, { 0.75f, 0.0f, 0.18f }, { 1.0f, 0.5f, 0.0f } };
    // bend sign: rising from 0.5 to 1 should start fast (concave down)
    s.points[0].curve = -0.22f; s.points[1].curve = 0.22f; s.points[2].curve = -0.22f; s.points[3].curve = 0.22f;
    return s;
}
LfoShape LfoShape::triangle() { LfoShape s; s.name = "Triangle"; s.points = { { 0, 0, 0 }, { 0.5f, 1, 0 }, { 1, 0, 0 } }; return s; }
LfoShape LfoShape::sawUp()    { LfoShape s; s.name = "Ramp Up"; s.points = { { 0, 0, 0 }, { 1, 1, 0 } }; return s; }
LfoShape LfoShape::sawDown()  { LfoShape s; s.name = "Ramp Down"; s.points = { { 0, 1, 0 }, { 1, 0, 0 } }; return s; }
LfoShape LfoShape::square()   { LfoShape s; s.name = "Square"; s.points = { { 0, 1, 0 }, { 0.5f, 1, 0 }, { 0.5f, 0, 0 }, { 1, 0, 0 } }; return s; }
LfoShape LfoShape::pulse (float w) { LfoShape s; s.name = "Pulse"; s.points = { { 0, 1, 0 }, { w, 1, 0 }, { w, 0, 0 }, { 1, 0, 0 } }; return s; }
LfoShape LfoShape::rampUpExp(){ LfoShape s; s.name = "Swell"; s.points = { { 0, 0, 0.6f }, { 1, 1, 0 } }; return s; }
LfoShape LfoShape::decayExp() { LfoShape s; s.name = "Pluck"; s.points = { { 0, 1, -0.7f }, { 1, 0, 0 } }; return s; }

LfoShape LfoShape::steps (int numSteps, unsigned int seed)
{
    LfoShape s; s.name = "Steps";
    juce::Random r ((juce::int64) seed);
    for (int i = 0; i < numSteps; ++i)
    {
        const float y = (float) r.nextInt (8) / 7.0f;
        const float x0 = (float) i / numSteps, x1 = (float) (i + 1) / numSteps;
        s.points.push_back ({ x0, y, 0 });
        s.points.push_back ({ x1, y, 0 });
    }
    s.points.front().x = 0; s.points.back().x = 1;
    return s;
}

LfoShape LfoShape::trianceGate()
{
    LfoShape s; s.name = "Gate";
    const int pattern[16] = { 1, 0, 1, 1, 0, 1, 1, 0, 1, 0, 1, 1, 0, 1, 1, 1 };
    for (int i = 0; i < 16; ++i)
    {
        const float x0 = (float) i / 16.0f, x1 = (float) (i + 1) / 16.0f, y = (float) pattern[i];
        s.points.push_back ({ x0, y, 0 });
        s.points.push_back ({ x0 + (x1 - x0) * 0.7f, y, 0 });
        s.points.push_back ({ x0 + (x1 - x0) * 0.7f, 0, 0 });
        s.points.push_back ({ x1, 0, 0 });
    }
    s.points.back().x = 1;
    return s;
}

LfoShape LfoShape::sampleAndHold() { LfoShape s = sawUp(); s.name = "S&H Random"; s.kind = Kind::SampleAndHold; return s; }
LfoShape LfoShape::smoothRandom()  { LfoShape s = sawUp(); s.name = "Smooth Random"; s.kind = Kind::SmoothRandom; return s; }

juce::StringArray LfoShape::presetNames()
{
    return { "Sine", "Triangle", "Ramp Up", "Ramp Down", "Square", "Pulse", "Swell", "Pluck", "Steps", "Gate", "S&H Random", "Smooth Random" };
}

LfoShape LfoShape::preset (int i)
{
    switch (i)
    {
        case 0: return sine();       case 1: return triangle();   case 2: return sawUp();
        case 3: return sawDown();    case 4: return square();     case 5: return pulse();
        case 6: return rampUpExp();  case 7: return decayExp();   case 8: return steps (8, 3);
        case 9: return trianceGate();case 10: return sampleAndHold(); case 11: return smoothRandom();
        default: return sine();
    }
}

//==============================================================================
LfoShapeBank::LfoShapeBank()
{
    for (int i = 0; i < kNumLfos; ++i)
    {
        shapes[(size_t) i] = i == 1 ? LfoShape::triangle() : LfoShape::sine();
        shapes[(size_t) i].renderTable (pending.table[(size_t) i].data());
        pending.kind[(size_t) i] = shapes[(size_t) i].kind;
    }
    pending.version = 0;
}

void LfoShapeBank::setShape (int lfo, const LfoShape& shape)
{
    if (lfo < 0 || lfo >= kNumLfos) return;
    std::array<float, LfoShape::kTableSize + 1> t;
    shape.renderTable (t.data());
    {
        const juce::SpinLock::ScopedLockType sl (lock);
        shapes[(size_t) lfo] = shape;
        pending.table[(size_t) lfo] = t;
        pending.kind[(size_t) lfo] = shape.kind;
        ++pending.version;
    }
    version.fetch_add (1);
}

LfoShape LfoShapeBank::getShape (int lfo) const
{
    const juce::SpinLock::ScopedLockType sl (lock);
    return shapes[(size_t) juce::jlimit (0, kNumLfos - 1, lfo)];
}

juce::ValueTree LfoShapeBank::toValueTree() const
{
    juce::ValueTree v ("LfoShapes");
    for (int i = 0; i < kNumLfos; ++i)
    {
        auto c = getShape (i).toValueTree();
        c.setProperty ("index", i, nullptr);
        v.appendChild (c, nullptr);
    }
    return v;
}

void LfoShapeBank::fromValueTree (const juce::ValueTree& v)
{
    for (int i = 0; i < kNumLfos; ++i)
        setShape (i, i == 1 ? LfoShape::triangle() : LfoShape::sine());
    for (const auto& c : v)
    {
        const int i = c.getProperty ("index", -1);
        if (i >= 0 && i < kNumLfos)
            setShape (i, LfoShape::fromValueTree (c));
    }
}

void LfoShapeBank::updateAudioTables (AudioTables& t) const
{
    const juce::SpinLock::ScopedTryLockType sl (lock);
    if (! sl.isLocked() || t.version == pending.version) return;
    t = pending;
}

} // namespace tessera
