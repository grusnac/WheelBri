// SPDX-License-Identifier: GPL-3.0-or-later
#include "Targets.hpp"

namespace wheelbri::emulators {

std::vector<const TargetEntry*> targetEntries() { return {&g920Entry(), &g923Entry()}; }

}  // namespace wheelbri::emulators
