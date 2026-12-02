// SPDX-License-Identifier: GPL-3.0-or-later
#include "Targets.hpp"

namespace wheelbri::emulators {

std::vector<const TargetEntry*> targetEntries() {
    return {&g920Entry(), &g923Entry(), &g25Entry(), &g27Entry(), &rgtEntry(), &tmxEntry()};
}

std::vector<TargetCase> targetCases() {
    std::vector<TargetCase> cases;
    for (const TargetEntry* const entry : targetEntries()) {
        for (const ButtonOrder order : entry->orders) {
            cases.push_back({entry, order, Identity::WheelBri});
            if (entry->maker) cases.push_back({entry, order, Identity::Maker});
        }
    }
    return cases;
}

bool TargetCase::onHid(const TargetButton& button) const {
    if (!button.reported) return false;
    if (!maker()) return true;
    for (const int n : entry->maker->notOnHid) {
        if (n == button.gameNumber) return false;
    }
    return true;
}

}  // namespace wheelbri::emulators
