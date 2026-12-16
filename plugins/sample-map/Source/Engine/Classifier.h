#pragma once
// Guesses what kind of drum sound a sample is: from its file name first, then from its features.
#include "Features.h"
#include <string>

namespace sm
{
// Returns Category::Count when the name says nothing useful.
Category categoryFromName(const std::string& fileNameOrPath);
Category categoryFromFeatures(const Features& f);
Category classify(const std::string& fileNameOrPath, const Features& f);
} // namespace sm
