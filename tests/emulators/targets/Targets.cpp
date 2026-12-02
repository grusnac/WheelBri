// SPDX-License-Identifier: GPL-3.0-or-later
#include "Targets.hpp"

namespace wheelbri::emulators {

std::vector<const TargetEntry*> targetEntries() { return {&g920Entry(), &g923Entry(), &g25Entry(), &g27Entry()}; }

std::vector<TargetCase> targetCases() {
    std::vector<TargetCase> cases;
    for (const TargetEntry* const entry : targetEntries()) {
        for (const ButtonOrder order : entry->orders) cases.push_back({entry, order});
    }
    return cases;
}

}  // namespace wheelbri::emulators
