#pragma once
#include "Engine/WalkerEngine.h"

namespace lw {
int numPresets();
const char* presetName (int index);
/** Settings for one of the eight pattern slots of a factory preset. Slot 0 is the preset itself;
    the other slots are variations on it, from sparser to busier. */
Settings presetSettings (int index, int slot);
}
