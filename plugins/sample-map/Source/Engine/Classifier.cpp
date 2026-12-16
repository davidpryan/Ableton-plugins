#include "Classifier.h"
#include <algorithm>
#include <cctype>
#include <vector>

namespace sm
{
namespace
{
std::vector<std::string> tokens(const std::string& path)
{
    // Only the file name and its parent folder: folder names like "Kicks/" are common hints.
    std::string s = path;
    std::replace(s.begin(), s.end(), '\\', '/');
    std::vector<std::string> comps;
    {
        std::string cur;
        for (char ch : s)
        {
            if (ch == '/') { if (! cur.empty()) comps.push_back(cur); cur.clear(); }
            else cur += ch;
        }
        if (! cur.empty()) comps.push_back(cur);
    }
    std::string file = comps.empty() ? std::string() : comps.back();
    std::string parent = comps.size() >= 2 ? comps[comps.size() - 2] : std::string();
    const size_t dot = file.rfind('.');
    if (dot != std::string::npos) file = file.substr(0, dot);
    std::vector<std::string> out;
    for (const std::string* src : { &file, &parent })
    {
        std::string cur;
        for (char ch : *src)
        {
            const unsigned char c = (unsigned char) ch;
            if (std::isalpha(c) || std::isdigit(c)) cur += (char) std::tolower(c);
            else { if (! cur.empty()) out.push_back(cur); cur.clear(); }
        }
        if (! cur.empty()) out.push_back(cur);
    }
    return out;
}

bool has(const std::vector<std::string>& t, std::initializer_list<const char*> keys, bool prefix = true)
{
    for (const auto& tok : t)
        for (const char* k : keys)
        {
            const std::string key(k);
            if (tok == key) return true;
            if (prefix && key.size() >= 3 && tok.rfind(key, 0) == 0) return true; // "kicks", "snare02"
        }
    return false;
}
} // namespace

Category categoryFromName(const std::string& path)
{
    const auto t = tokens(path);
    // Order matters: "open hat" before "hat", "808" before "kick".
    if (has(t, { "808", "sub" })) return Category::Bass808;
    if (has(t, { "ohh", "oh", "openhat", "open", "ophat" }) && has(t, { "hat", "hh", "hihat", "hats", "ohh", "oh", "openhat" })) return Category::OpenHat;
    if (has(t, { "ohh", "openhat", "ophat" })) return Category::OpenHat;
    if (has(t, { "kick", "kik", "bd", "bassdrum" })) return Category::Kick;
    if (has(t, { "snare", "snr", "sd", "rimshot" })) return Category::Snare;
    if (has(t, { "clap", "clp", "cp", "snap" })) return Category::Clap;
    if (has(t, { "chh", "hh", "hat", "hihat", "hats", "closedhat" })) return Category::ClosedHat;
    if (has(t, { "crash", "ride", "cymbal", "cym", "splash", "china" })) return Category::Cymbal;
    if (has(t, { "tom", "toms", "floortom" })) return Category::Tom;
    if (has(t, { "perc", "rim", "shaker", "shk", "conga", "bongo", "cowbell", "clave", "wood", "block", "tamb", "tambourine", "triangle", "click", "tick" })) return Category::Perc;
    return Category::Count;
}

Category categoryFromFeatures(const Features& f)
{
    if (! f.valid) return Category::Other;
    const float lowish = f.low + f.lowMid;

    // Long, bassy, tonal: 808. Short and bassy: kick.
    if (f.low > 0.45f && f.centroid < 300 && f.length > 1.3f && f.flatness < 0.1f && f.dominant < 80) return Category::Bass808;
    if (f.low > 0.35f && f.centroid < 600 && f.dominant < 95) return Category::Kick;
    if (f.low > 0.2f && f.dominant < 95 && f.centroid < 1200 && f.attack < 0.02f) return Category::Kick;

    // Bright, noisy, metallic: hats and cymbals.
    if (f.high > 0.55f && f.centroid > 4500)
    {
        if (f.length < 0.3f) return Category::ClosedHat;
        if (f.length < 1.8f) return Category::OpenHat;
        return Category::Cymbal;
    }

    // Tonal and mid/low: tom.
    if (f.flatness < 0.06f && f.dominant >= 75 && f.dominant < 290 && lowish > 0.45f && f.high < 0.15f) return Category::Tom;

    // Noisy, mid-range: snare or clap. Claps have several onsets.
    if (f.flatness > 0.1f || (f.mid + f.high) > 0.5f)
    {
        if (f.onsets >= 3 && f.lowMid < 0.35f) return Category::Clap;
        if (f.centroid > 600 && f.centroid < 6500 && f.length < 1.5f && f.high < 0.6f) return Category::Snare;
        if (f.high > 0.4f) return f.length < 0.3f ? Category::ClosedHat : Category::OpenHat;
    }

    if (f.length < 1.5f) return Category::Perc;
    return Category::Other;
}

Category classify(const std::string& path, const Features& f)
{
    const Category byName = categoryFromName(path);
    return byName != Category::Count ? byName : categoryFromFeatures(f);
}
} // namespace sm
