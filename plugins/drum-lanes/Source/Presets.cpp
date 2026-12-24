#include "Presets.h"
#include <juce_data_structures/juce_data_structures.h>

namespace dlp {
namespace {
// Step letters: X accent, x normal, o soft, g ghost, 2/3/4 repeats, ? half-chance, . rest.
// Lane order: Kick, Snare, Clap, Closed Hat, Open Hat, Tom, Rim, Perc.
struct Kit {
    const char* name;
    float shuffle;
    const char* a[dl::kLanes];
    const char* b[dl::kLanes];   // variation, stored in pattern B
};

const Kit kKits[] = {
    { "Init", 0.f, { "", "", "", "", "", "", "", "" }, { "", "", "", "", "", "", "", "" } },
    { "Warehouse Four", 0.f,
      { "X...X...X...X...", "", "....x.......x...", "ooxoooxoooxoooxo", "..x...x...x...x.", "", "", "" },
      { "X...X...X...X.g.", "", "....x.......x..g", "ooxoooxoooxoo2x2", "..x...x...x...x.", "", "...?......?.....", "" } },
    { "Lazy Head Nod", 0.55f,
      { "X......x..x.....", "....X.......X...", "", "x.o.x.o.x.o.x.o.", "..............o.", "", "", ".......?........" },
      { "X......x.xx.....", "....X..g....X..g", "", "x.o.x.o.x.ogx.o.", "..............o.", "", "", ".......?......?." } },
    { "Half Time Weight", 0.f,
      { "X.....x...x.....", "........X.......", "........x.......", "x.x.x.x.x.x.3.x.", "", "", "", "" },
      { "X.....x...x..x..", "........X.......", "........x......x", "x.x.x3x.x.x.3.4.", "", "............xox.", "", "" } },
    { "Two Step Skip", 0.3f,
      { "X.........x.....", "....X.......X...", "", "x.x.x.x.x.x.x.x.", "......o.......o.", "", ".......g.g......", "" },
      { "X.x.......x.....", "....X..g....X..g", "", "x.x.x.xgx.x.x.xg", "......o.......o.", "", ".......g.g......", "" } },
    { "Bounce Season", 0.f,
      { "X..x..x...x..x..", "", "....X.......X...", "xxoxxxoxxxoxx2ox", "", "", "..x..x..x..x..x.", "" },
      { "X..x..x...x..x.x", "", "....X.......X.xx", "xxoxx3oxxxoxx4ox", "", "", "..x..x..x..x..x.", "" } },
    { "Dembow Street", 0.f,
      { "X...X...X...X...", "...x..x....x..x.", "", "x.o.x.o.x.o.x.o.", "", "", "", "" },
      { "X...X...X...X...", "...x..x....x..xx", "...?..?....?..?.", "x.o.x.o.x.o.xoxo", "..............x.", "", "", "" } },
    { "Electro Grid", 0.f,
      { "X......x..x..x..", "....X.......X...", "", "xxxxxxxxxxxxxxxx", "", "", "..x.....x.....x.", "" },
      { "X......x..x..x..", "....X.......X.g.", "", "xxxxxxxxxxxx2x3x", "......x.........", "", "..x.....x.....x.", "?...?.....?....." } },
    { "Night Drive Toms", 0.f,
      { "X...X...X...X...", "....X.......X...", "", "x.x.x.x.x.x.x.x.", "", "..........x.x.xx", "", "" },
      { "X...X...X...X...", "....X.......X...", "", "x.x.x.x.x.x.x.x.", "", "......x.x.x.xxxx", "", "" } },
    { "Broken Glass", 0.2f,
      { "X..x.....x....x.", "....X..g.g..X...", "", "x?x?xx?xx?x?xx?x", "......?.......?.", "", ".?...?....?.....", "...?.......?...." },
      { "X..x.....x.x..x.", "....X..g.g..X.2g", "", "x?x?xx?xx?x?x2?3", "......?.......?.", "", ".?...?....?.....", "...?.......?...." } },
    { "Back Porch Shuffle", 0.9f,
      { "X.......x.x.....", "....X.......X...", "", "x.o.x.o.x.o.x.o.", "", "", "", "" },
      { "X......xx.x.....", "....X..g....X..g", "", "xgogxgogxgogxgog", "", "", "", "" } },
    { "Clap Machine", 0.f,
      { "X...X...X...X...", "", "....X.......X..x", "..x...x...x...x.", "", "", "x.....x.....x...", "...x.....x......" },
      { "X...X...X...X.X.", "", "....X.......2.4.", "..x...x...x...x.", "", "", "x.....x.....x...", "...x.....x.....x" } },
};
constexpr int kNumKits = (int) (sizeof(kKits) / sizeof(kKits[0]));

void writeLane(dl::Lane& lane, const char* text) {
    for (int i = 0; i < dl::kSteps && text[i] != 0; ++i) {
        auto& s = lane.steps[(size_t) i];
        const char c = text[i];
        s = {};
        if (c == '.') continue;
        s.on = 1;
        if (c == 'X') s.velocity = 122;
        else if (c == 'x') s.velocity = 100;
        else if (c == 'o') s.velocity = 72;
        else if (c == 'g') s.velocity = 42;
        else if (c == '?') { s.velocity = 84; s.chance = 50; }
        else if (c >= '2' && c <= '4') { s.velocity = 92; s.repeat = (uint8_t) (c - '0'); }
    }
}
} // namespace

int numFactory() { return kNumKits; }
juce::String factoryName(int i) { return kKits[juce::jlimit(0, kNumKits - 1, i)].name; }

void loadFactory(int index, dl::Bank& bank, float& shuffle) {
    const auto& k = kKits[juce::jlimit(0, kNumKits - 1, index)];
    bank = {};
    for (int l = 0; l < dl::kLanes; ++l) {
        writeLane(bank.patterns[0].lanes[(size_t) l], k.a[l]);
        writeLane(bank.patterns[1].lanes[(size_t) l], k.b[l]);
    }
    shuffle = k.shuffle;
}

juce::File userFolder() {
    return juce::File::getSpecialLocation(juce::File::userDocumentsDirectory).getChildFile("DrumLanes/Presets");
}

juce::Array<juce::File> userFiles() {
    auto files = userFolder().findChildFiles(juce::File::findFiles, false, "*.drumlanes");
    files.sort();
    return files;
}

bool saveUser(const juce::String& name, const dl::Bank& bank, float shuffle) {
    const auto clean = juce::File::createLegalFileName(name.trim());
    if (clean.isEmpty() || userFolder().createDirectory().failed()) return false;
    juce::XmlElement x("DrumLanesPreset");
    x.setAttribute("shuffle", (double) shuffle);
    x.setAttribute("bank", juce::String(dl::bankToString(bank)));
    return x.writeTo(userFolder().getChildFile(clean + ".drumlanes"));
}

bool loadUser(const juce::File& file, dl::Bank& bank, float& shuffle) {
    const auto x = juce::XmlDocument::parse(file);
    if (x == nullptr || !x->hasTagName("DrumLanesPreset")) return false;
    if (!dl::bankFromString(x->getStringAttribute("bank").toStdString(), bank)) return false;
    shuffle = juce::jlimit(0.f, 1.f, (float) x->getDoubleAttribute("shuffle"));
    return true;
}

} // namespace dlp
