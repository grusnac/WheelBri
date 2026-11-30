// SPDX-License-Identifier: GPL-3.0-or-later
#include "wheelbri/CentringSpring.hpp"

#include <algorithm>
#include <cmath>

namespace wheelbri {

FfbEffect centringSpringForce(const float percent, const float steering) {
    const float p = std::isfinite(percent) ? std::clamp(percent, 0.0F, kCentringSpringMaxPercent) : 0.0F;
    const float at = std::isfinite(steering) ? std::clamp(steering, -1.0F, 1.0F) : 0.0F;
    const float shaped = (1.0F - std::exp(-kCentringSpringCurve * std::abs(at))) /
                         (1.0F - std::exp(-kCentringSpringCurve));   // 0 at the centre, 1 at the lock
    FfbEffect force;
    force.type = FfbEffectType::Constant;
    force.constantLevel = p / kCentringSpringMaxPercent * std::copysign(shaped, at);
    force.gain = 1.0F;
    return force;
}

}  // namespace wheelbri
