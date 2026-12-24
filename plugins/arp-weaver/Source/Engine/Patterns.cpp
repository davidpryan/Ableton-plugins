// The Warp pulse patterns and the Weft shapes.
#include "WeaveEngine.h"

namespace weave {
namespace {
// '.' rest, 1 lowest, 2 highest, 3 second-lowest chord note; a = 1+2, b = 1+3, c = all three.
const char* const patterns[kWarpPatterns] = {
    "................",
    // one note: the floor
    "1...............", "1.......1.......", "1...1...1...1...", "1.....1.....1...", "1..1..1.........",
    "1.......1.1.....", "1.........1.....", "1..1....1..1....", "1.1.....1.1.....", "1...1..1..1.....",
    "..1...1...1...1.", "1.....1.1.....1.", "1..1..1...1.1...", "1.1.1.1.1.1.1.1.", "1111111111111111", "1..1..1..1..1.1.",
    // two notes: floor and ceiling
    "1.......2.......", "1...2...1...2...", "a...............", "a.......a.......", "1.....2.....1...",
    "1..2....1..2....", "1.2.1.2.1.2.1.2.", "1...2.1...2.....", "1......21.......", "..2...2...2...2.",
    "1.2...1.2...1.2.", "a.....1...2.....", "1..1..2...1..2..", "a..a..a.........", "1.21..2.1.21..2.",
    "a...1...2...1...",
    // two notes: floor and second
    "1...3...1...3...", "1..3..1.........", "b.......3.......", "1.3.....1.3.....", "1.....3.1.3.....",
    "3...1...3...1...", "1..13..31..13...", "b..b..b...b.....", "1.3.1..31.3.1...", "..3...1...3...1.",
    "1...3..3..1..3..", "13....13....13..", "b.1.3.1.b.1.3.1.", "1..3..1..3..1.3.", "b...b...b...b...",
    "1313131313131313",
    // three notes
    "c...............", "c.......c.......", "1.......c.......", "1...3...2...3...", "1.3.2...1.3.2...",
    "c..c..c.........", "1..3..2..1..3.2.", "a...3...a...3...", "1.....3..2......", "c...1...c...1...",
    "1...c.....c.....", "..c...c...c...c.", "1.32..1.32..1.3.", "c..1..c..1..c.1.", "c.c.c.c.c.c.c.c.",
};

const char* const shapeNames[kShapes] = {
    "Climb", "Descend", "Arc", "Valley", "Wide Arc", "Inward", "Outward", "Breathe", "Pairs Up", "Pairs Down",
    "Threes Up", "Threes Down", "Skip Up", "Skip Down", "Hook", "Hook Down", "Low Pedal", "High Pedal", "Floor Fan", "Odd Even",
    "Even Odd Down", "Stutter Up", "Stutter Down", "Triple Tap", "Half Weave", "High First", "Rocking", "Ceiling Bounce", "Octave Echo", "Double Deck",
    "Waterfall", "Sparkle", "Sub Dip", "Wanderer", "Shuffled Deck", "Dice", "Call Answer", "Growing", "Shrinking", "Zigzag Climb",
};

uint32_t scramble(uint32_t x) { x ^= x << 13; x ^= x >> 17; x ^= x << 5; return x; }
}

const char* warpPattern(int i) { return patterns[i < 0 ? 0 : (i >= kWarpPatterns ? kWarpPatterns - 1 : i)]; }
const char* shapeName(int s) { return shapeNames[s < 0 ? 0 : (s >= kShapes ? kShapes - 1 : s)]; }

int buildShape(int shape, int n, int* out, int capacity) {
    if (n <= 0 || capacity <= 0) return 0;
    int len = 0;
    auto put = [&](int i) { if (len < capacity) out[len++] = i; };
    auto wrap = [n](int i) { return ((i % n) + n) % n; };
    auto up = [&] { for (int i = 0; i < n; ++i) put(i); };
    auto down = [&] { for (int i = n - 1; i >= 0; --i) put(i); };
    auto inward = [&] { for (int i = 0; i < n; ++i) put((i & 1) ? n - 1 - i / 2 : i / 2); };
    auto outward = [&] { for (int i = n - 1; i >= 0; --i) put((i & 1) ? n - 1 - i / 2 : i / 2); };
    const int half = (n + 1) / 2;

    switch (shape) {
        case 0: up(); break;
        case 1: down(); break;
        case 2: up(); for (int i = n - 2; i > 0; --i) put(i); break;
        case 3: down(); for (int i = 1; i < n - 1; ++i) put(i); break;
        case 4: up(); down(); break;
        case 5: inward(); break;
        case 6: outward(); break;
        case 7: inward(); outward(); break;
        case 8: for (int i = 0; i < n; ++i) { put(i); put(wrap(i + 1)); } break;
        case 9: for (int i = n - 1; i >= 0; --i) { put(i); put(wrap(i - 1)); } break;
        case 10: for (int i = 0; i < n; ++i) for (int j = 0; j < 3; ++j) put(wrap(i + j)); break;
        case 11: for (int i = n - 1; i >= 0; --i) for (int j = 0; j < 3; ++j) put(wrap(i - j)); break;
        case 12: for (int i = 0; i < n; ++i) { put(i); put(wrap(i + 2)); } break;
        case 13: for (int i = n - 1; i >= 0; --i) { put(i); put(wrap(i - 2)); } break;
        case 14: for (int i = 0; i < n; ++i) { put(i); put(wrap(i + 1)); put(wrap(i + 2)); put(wrap(i + 1)); } break;
        case 15: for (int i = n - 1; i >= 0; --i) { put(i); put(wrap(i - 1)); put(wrap(i - 2)); put(wrap(i - 1)); } break;
        case 16: for (int i = 1; i < n || i == 1; ++i) { put(0); put(wrap(i)); } break;
        case 17: for (int i = 0; i < n - 1 || i == 0; ++i) { put(n - 1); put(i); } break;
        case 18: for (int i = n - 1; i > 0; --i) { put(0); put(i); } if (n == 1) put(0); break;
        case 19: for (int i = 0; i < n; i += 2) put(i); for (int i = 1; i < n; i += 2) put(i); break;
        case 20: for (int i = n - 1; i >= 0; --i) if ((i & 1) != 0) put(i); for (int i = n - 1; i >= 0; --i) if ((i & 1) == 0) put(i); break;
        case 21: for (int i = 0; i < n; ++i) { put(i); put(i); } break;
        case 22: for (int i = n - 1; i >= 0; --i) { put(i); put(i); } break;
        case 23: for (int i = 0; i < n; ++i) { put(i); put(i); put(i); } break;
        case 24: for (int i = 0; i < half; ++i) { put(i); put(wrap(i + half)); } break;
        case 25: for (int i = 0; i < half; ++i) { put(wrap(i + half)); put(i); } break;
        case 26: for (int i = 0; i < n; ++i) for (int j = 0; j < 4; ++j) put(wrap(i + (j & 1))); break;
        case 27: up(); put(wrap(n - 2)); put(n - 1); put(wrap(n - 2)); break;
        case 28: for (int i = 0; i < n; ++i) { put(i); put(i + n); } break;
        case 29: up(); for (int i = 0; i < n; ++i) put(i + n); break;
        case 30: for (int i = 2 * n - 1; i >= 0; --i) put(i); break;
        case 31: up(); put(2 * n - 1); down(); break;
        case 32: put(-n); for (int i = 1; i < n; ++i) put(i); put(-n); down(); break;
        case 33: {                       // a random walk that is the same every time
            uint32_t r = 0x51f3a7u; int at = 0;
            for (int i = 0; i < 32; ++i) { put(at); r = scramble(r); at += (r & 1) ? 1 : -1; if (at < 0) at = n > 1 ? 1 : 0; if (at >= n) at = n > 1 ? n - 2 : 0; }
            break;
        }
        case 34: {                       // three different shuffles of the pool
            uint32_t r = 0x2b9d1u;
            for (int pass = 0; pass < 3; ++pass) {
                std::array<int, 128> deck {};
                const int m = n < 128 ? n : 128;
                for (int i = 0; i < m; ++i) deck[(size_t) i] = i;
                for (int i = m - 1; i > 0; --i) { r = scramble(r); const int j = (int) (r % (uint32_t) (i + 1)); const int t = deck[(size_t) i]; deck[(size_t) i] = deck[(size_t) j]; deck[(size_t) j] = t; }
                for (int i = 0; i < m; ++i) put(deck[(size_t) i]);
            }
            break;
        }
        case 35: { uint32_t r = 0x77aa31u; for (int i = 0; i < 32; ++i) { r = scramble(r); put((int) ((r >> 4) % (uint32_t) n)); } break; }
        case 36: for (int k = 0; k < 2; ++k) for (int i = 0; i < half; ++i) put(i); for (int k = 0; k < 2; ++k) for (int i = n - 1; i >= n - half; --i) put(i); break;
        case 37: for (int top = 0; top < n; ++top) for (int i = 0; i <= top; ++i) put(i); break;
        case 38: for (int from = 0; from < n; ++from) for (int i = n - 1; i >= from; --i) put(i); break;
        case 39: for (int i = 0; i < 2 * n; ++i) put(i / 2 + (i & 1) * half); break;
        default: up(); break;
    }
    return len;
}

} // namespace weave
