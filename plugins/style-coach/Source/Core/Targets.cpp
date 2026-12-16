#include "Targets.h"
#include <sstream>
#include <numeric>

namespace sc
{
std::array<double, kNumBands> makeCurve (const CurveShape& s)
{
    std::array<double, kNumBands> db {};
    for (int b = 0; b < kNumBands; ++b)
    {
        const double f = bandCentreHz (b);
        const double oct = std::log2 (f / 1000.0);
        double v = s.tilt * oct;
        const double bo = std::log2 (f / s.bassHz) / s.bassWidthOct;
        v += s.bassDb * std::exp (-0.5 * bo * bo);
        const double lm = std::log2 (f / 250.0) / 0.8;
        v += s.lowMidDb * std::exp (-0.5 * lm * lm);
        const double pr = std::log2 (f / 3000.0) / 0.9;
        v += s.presenceDb * std::exp (-0.5 * pr * pr);
        v += s.airDb / (1.0 + std::pow (10000.0 / f, 4.0));
        if (f < s.subCutHz) v -= 12.0 * std::log2 (s.subCutHz / f);
        if (f > s.topCutHz) v -= s.topSlope * std::log2 (f / s.topCutHz);
        db[(size_t) b] = v;
    }
    normaliseDb (db);
    return db;
}

std::array<double, kNumBands> defaultTolerance (double mid)
{
    std::array<double, kNumBands> t {};
    for (int b = 0; b < kNumBands; ++b)
    {
        const double f = bandCentreHz (b);
        double v = mid;
        if (f < 60) v += 1.5 * std::log2 (60.0 / f);
        if (f > 8000) v += 1.2 * std::log2 (f / 8000.0);
        t[(size_t) b] = std::min (v, 7.0);
    }
    return t;
}

void computeBroad (Target& t)
{
    t.broad = broadFromBands (t.curve);
}

namespace
{
Target make (const char* name, const char* cat, const char* desc, CurveShape shape,
             double lufs, double plrLo, double plrHi, double wLo, double wHi, double lraHi = 12, double lowW = 12)
{
    Target t;
    t.name = name; t.category = cat; t.description = desc;
    t.curve = makeCurve (shape);
    t.tol = defaultTolerance();
    computeBroad (t);
    t.lufs = lufs; t.plrLo = plrLo; t.plrHi = plrHi; t.widthLo = wLo; t.widthHi = wHi; t.lraHi = lraHi; t.lowWidthMax = lowW;
    return t;
}

CurveShape shape (double tilt, double bassDb, double bassHz, double topCutHz, double presence = 0, double lowMid = 0,
                  double air = 0, double subCut = 30, double bassWidth = 1.1)
{
    CurveShape s;
    s.tilt = tilt; s.bassDb = bassDb; s.bassHz = bassHz; s.topCutHz = topCutHz; s.presenceDb = presence;
    s.lowMidDb = lowMid; s.airDb = air; s.subCutHz = subCut; s.bassWidthOct = bassWidth;
    return s;
}
}

const std::vector<Target>& builtInTargets()
{
    static const std::vector<Target> targets = []
    {
        std::vector<Target> v;
        // ---- genres
        v.push_back (make ("Pop", "Genre", "Modern radio pop: solid low end, clear vocal presence, loud master.",
                           shape (-1.8, 5, 70, 15000, 1.0), -9, 7, 10, 18, 40));
        v.push_back (make ("Hip-Hop / Trap", "Genre", "808-led low end, crisp hats, vocals up front.",
                           shape (-2.0, 9, 50, 15500, 0.5, -1.0, 0.5, 25, 1.0), -8, 6, 9, 15, 38));
        v.push_back (make ("EDM / Dance", "Genre", "Big sub and kick, bright synths, heavily limited.",
                           shape (-1.6, 7, 55, 16000, 0.5, -0.5, 1.0, 28), -7, 5, 8, 20, 45));
        v.push_back (make ("Rock", "Genre", "Guitars and drums in the mids, moderate low end.",
                           shape (-1.5, 3, 90, 14000, 2.0, 0.5), -9, 7, 10, 15, 38));
        v.push_back (make ("Indie / Bedroom Pop", "Genre", "Softer low end, a bit darker, more dynamic.",
                           shape (-2.2, 3, 90, 11000, 0.5, 0.5), -11, 8, 12, 18, 42));
        v.push_back (make ("Lo-fi / Chill", "Genre", "Warm and dark, rolled-off top, gentle limiting.",
                           shape (-3.0, 4, 80, 7000, -0.5, 1.0, 0, 35), -13, 9, 13, 15, 40));
        v.push_back (make ("Ambient / Cinematic", "Genre", "Wide, dynamic, soft low end.",
                           shape (-2.4, 2, 70, 12000, 0, 0.5, 0, 30, 1.3), -16, 11, 18, 30, 60, 18, 18));
        v.push_back (make ("Acoustic / Singer-Songwriter", "Genre", "Natural, warm, vocal-forward and dynamic.",
                           shape (-2.0, 1, 100, 13000, 1.0, 1.0), -13, 10, 14, 12, 35));
        v.push_back (make ("R&B / Neo-Soul", "Genre", "Round bass, smooth highs, warm mids.",
                           shape (-2.1, 6, 60, 13000, 0, 1.0), -10, 8, 11, 18, 40));
        // ---- artist styles (approximate, hand-tuned)
        v.push_back (make ("Dream Pop (Purity Ring style)", "Artist style",
                           "Heavy sub under glassy synths and an airy, close vocal. Starting point only.",
                           shape (-1.9, 8, 50, 16000, 0.5, -1.0, 1.5, 28, 1.0), -9, 6, 9, 22, 48));
        v.push_back (make ("Night Garage (Burial style)", "Artist style",
                           "Dark, hissy and muffled: deep sub, rolled-off top, crackle up front. Starting point only.",
                           shape (-3.0, 7, 45, 8000, -1.0, 0.5, 0, 25, 1.0), -11, 9, 13, 18, 42));
        v.push_back (make ("Art Pop (Grimes style)", "Artist style",
                           "Bright, dense and wide, big low end, airy vocals. Starting point only.",
                           shape (-1.6, 6, 60, 16000, 1.0, -0.5, 1.5, 28), -9, 6, 9, 22, 48));
        v.push_back (make ("Intimate Indie (Samia style)", "Artist style",
                           "Warm, close, live-band feel with a natural vocal and real dynamics. Starting point only.",
                           shape (-2.0, 2, 90, 12500, 1.0, 1.5), -12, 9, 13, 15, 38));
        v.push_back (make ("Vocal Haze (Oxis style)", "Artist style",
                           "Formant-shifted vocals in big reverb over soft bass. Starting point only.",
                           shape (-2.4, 4, 70, 12000, 0, 0.5, 0.5, 30, 1.2), -11, 8, 12, 25, 52));
        return v;
    }();
    return targets;
}

Target buildCustomTarget (const std::vector<Snapshot>& refs, const std::string& name)
{
    Target t;
    t.name = name; t.category = "Custom"; t.custom = true;
    t.description = "Built from " + std::to_string (refs.size()) + " reference track(s).";
    t.sourceCount = (int) refs.size();
    if (refs.empty()) { t.curve = makeCurve ({}); t.tol = defaultTolerance(); computeBroad (t); return t; }

    t.curve.fill (0.0);
    for (auto& r : refs)
        for (int b = 0; b < kNumBands; ++b) t.curve[(size_t) b] += r.bands[(size_t) b] / (double) refs.size();
    normaliseDb (t.curve);

    const auto base = defaultTolerance (2.0);
    for (int b = 0; b < kNumBands; ++b)
    {
        double spread = 0;
        for (auto& r : refs) spread = std::max (spread, std::abs (r.bands[(size_t) b] - t.curve[(size_t) b]));
        t.tol[(size_t) b] = std::min (8.0, std::max (base[(size_t) b], spread + 1.0));
    }
    computeBroad (t);

    double lufs = 0, plr = 0, w = 0, lw = 0, lra = 0, plrMin = 1e9, plrMax = -1e9, wMin = 1e9, wMax = -1e9;
    for (auto& r : refs)
    {
        lufs += r.integrated; plr += r.plr; w += r.widthAll; lw = std::max (lw, r.width[0]); lra = std::max (lra, r.lra);
        plrMin = std::min (plrMin, r.plr); plrMax = std::max (plrMax, r.plr);
        wMin = std::min (wMin, r.widthAll); wMax = std::max (wMax, r.widthAll);
    }
    const double n = (double) refs.size();
    t.lufs = lufs / n;
    t.plrLo = std::min (plr / n - 1.5, plrMin - 0.5); t.plrHi = std::max (plr / n + 1.5, plrMax + 0.5);
    t.widthLo = std::max (0.0, std::min (w / n - 8.0, wMin - 3.0)); t.widthHi = std::min (100.0, std::max (w / n + 8.0, wMax + 3.0));
    t.lowWidthMax = std::max (8.0, lw + 4.0);
    t.lraHi = std::max (6.0, lra + 3.0);
    return t;
}

Target targetFromReference (const Snapshot& ref, const std::string& name)
{
    Target t = buildCustomTarget ({ ref }, name);
    t.category = "Reference";
    t.description = "Measured from the loaded reference.";
    return t;
}

//==============================================================================
std::string Target::serialise() const
{
    std::ostringstream o;
    o.precision (6);
    o << "StyleCoachTarget=1\n" << "name=" << name << "\n" << "category=" << category << "\n"
      << "description=" << description << "\n" << "lufs=" << lufs << "\n" << "plrLo=" << plrLo << "\n"
      << "plrHi=" << plrHi << "\n" << "lraHi=" << lraHi << "\n" << "widthLo=" << widthLo << "\n"
      << "widthHi=" << widthHi << "\n" << "lowWidthMax=" << lowWidthMax << "\n" << "sources=" << sourceCount << "\n";
    o << "curve=";
    for (int b = 0; b < kNumBands; ++b) o << (b ? "," : "") << curve[(size_t) b];
    o << "\ntol=";
    for (int b = 0; b < kNumBands; ++b) o << (b ? "," : "") << tol[(size_t) b];
    o << "\n";
    return o.str();
}

bool Target::deserialise (const std::string& text, Target& out)
{
    std::istringstream in (text);
    std::string line;
    Target t; t.custom = true; t.tol = defaultTolerance();
    bool header = false, gotCurve = false;
    auto parseArr = [] (const std::string& v, std::array<double, kNumBands>& a)
    {
        std::istringstream s (v); std::string item; int i = 0;
        while (std::getline (s, item, ',') && i < kNumBands)
        {
            try { a[(size_t) i++] = std::stod (item); } catch (...) { return false; }
        }
        return i == kNumBands;
    };
    while (std::getline (in, line))
    {
        if (! line.empty() && line.back() == '\r') line.pop_back();
        const auto eq = line.find ('=');
        if (eq == std::string::npos) continue;
        const std::string k = line.substr (0, eq), v = line.substr (eq + 1);
        try
        {
            if (k == "StyleCoachTarget") header = true;
            else if (k == "name") t.name = v;
            else if (k == "category") t.category = v;
            else if (k == "description") t.description = v;
            else if (k == "lufs") t.lufs = std::stod (v);
            else if (k == "plrLo") t.plrLo = std::stod (v);
            else if (k == "plrHi") t.plrHi = std::stod (v);
            else if (k == "lraHi") t.lraHi = std::stod (v);
            else if (k == "widthLo") t.widthLo = std::stod (v);
            else if (k == "widthHi") t.widthHi = std::stod (v);
            else if (k == "lowWidthMax") t.lowWidthMax = std::stod (v);
            else if (k == "sources") t.sourceCount = std::stoi (v);
            else if (k == "curve") gotCurve = parseArr (v, t.curve);
            else if (k == "tol") { if (! parseArr (v, t.tol)) t.tol = defaultTolerance(); }
        }
        catch (...) { return false; }
    }
    if (! header || ! gotCurve || t.name.empty()) return false;
    computeBroad (t);
    out = t;
    return true;
}
}
