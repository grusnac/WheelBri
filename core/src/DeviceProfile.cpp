// SPDX-License-Identifier: GPL-3.0-or-later
#include "wheelbri/DeviceProfile.hpp"

#include <algorithm>
#include <cmath>
#include <cstdio>
#include <utility>

namespace wheelbri {

namespace {

// A value that is not a number (NaN, infinity) as `neutral`: std::clamp lets NaN through, and lround(NaN) is
// INT32_MIN on Windows, which the game would read as full left lock.
float finiteOr(const float value, const float neutral) { return std::isfinite(value) ? value : neutral; }

std::int32_t lerp(const AxisRange& range, const float fraction) {
    const double span = static_cast<double>(range.max) - static_cast<double>(range.min);
    return static_cast<std::int32_t>(std::lround(range.min + span * static_cast<double>(fraction)));
}

// lerp's inverse: where `value` sits in `range`, 0..1 (clamped; an empty range: 0).
float fractionOf(const AxisRange& range, const std::int32_t value) {
    const double span = static_cast<double>(range.max) - static_cast<double>(range.min);
    if (span == 0.0) return 0.0F;
    return static_cast<float>(std::clamp((static_cast<double>(value) - range.min) / span, 0.0, 1.0));
}

// The G25's and G27's native button order (DeviceProfileSpec::nativeButtonOrder, kG25Buttons, kG27Buttons): for each
// button as named (Logitech's driver's order), its place in the wheel's own HID order.
const std::vector<std::uint8_t> kG25NativeOrder = {
    11, 8, 9, 10,                    // Red 1-4 (red 2, 3, 4, 1 natively)
    4, 5, 6, 7,                      // R Paddle, L Paddle, R Wheel, L Wheel: the same
    12, 13, 14, 15, 16, 17, 18,      // Gear 1-6, Gear R
    3, 1, 0, 2,                      // Blk top, left, bottom, right (bottom, left, right, top natively)
};
const std::vector<std::uint8_t> kG27NativeOrder = {
    11, 8, 9, 10,
    4, 5, 6, 7,
    12, 13, 14, 15, 16, 17, 22,      // reverse after the wheel's lower buttons
    3, 1, 0, 2,
    18, 20, 19, 21,                  // R Wheel 2, L Wheel 2, R Wheel 3, L Wheel 3
};

// A Logitech shifter's gears: 1-6 from `first`, reverse after them; no Gear 7.
std::array<int, kGearCount> logitechGears(const std::size_t first) {
    const int f = static_cast<int>(first);
    return {f, f + 1, f + 2, f + 3, f + 4, f + 5, -1, f + 6};
}

}  // namespace

std::string toString(const Guid& guid) {
    char buffer[39];
    std::snprintf(buffer, sizeof(buffer), "{%08X-%04X-%04X-%02X%02X-%02X%02X%02X%02X%02X%02X}",
                  static_cast<unsigned>(guid.data1), guid.data2, guid.data3,
                  guid.data4[0], guid.data4[1], guid.data4[2], guid.data4[3],
                  guid.data4[4], guid.data4[5], guid.data4[6], guid.data4[7]);
    return buffer;
}

Guid DeviceIdentity::directInputProductGuid() const {
    Guid guid;
    guid.data1 = (static_cast<std::uint32_t>(productId) << 16) | vendorId;
    guid.data4 = {0x00, 0x00, 'P', 'I', 'D', 'V', 'I', 'D'};
    return guid;
}

std::string_view toString(const ButtonOrder order) { return order == ButtonOrder::Native ? "native" : "driver"; }

std::optional<ButtonOrder> parseButtonOrder(const std::string_view text) {
    if (text == "driver") return ButtonOrder::Driver;
    if (text == "native") return ButtonOrder::Native;
    return std::nullopt;
}

int gameButtonNumber(const IDeviceProfile& profile, const ButtonOrder order, const std::size_t index) {
    if (index >= 32) return -1;
    if (const std::optional<Accessory> accessory = accessoryOf(profile, index)) {
        return static_cast<int>(index - accessory->firstButton) + 1;
    }
    if (order != ButtonOrder::Native || !profile.hasNativeButtonOrder()) return static_cast<int>(index) + 1;
    const std::uint32_t native = profile.nativeButtons(1U << index);
    for (int bit = 0; bit < 32; ++bit) {
        if ((native >> bit) & 1U) return bit;
    }
    return -1;
}

std::optional<Accessory> accessoryOf(const IDeviceProfile& profile, const std::size_t index) {
    for (const Accessory& accessory : profile.accessories()) {
        if (index >= accessory.firstButton && index < accessory.firstButton + accessory.buttonCount) return accessory;
    }
    return std::nullopt;
}

bool hasHandbrake(const IDeviceProfile& profile) {
    const std::vector<Accessory> accessories = profile.accessories();
    return std::any_of(accessories.begin(), accessories.end(), [](const Accessory& a) { return a.handbrake; });
}

std::vector<Accessory> mappedAccessories(const IDeviceProfile& profile, const MapperConfig& mapper) {
    std::vector<Accessory> mapped;
    for (const Accessory& accessory : profile.accessories()) {
        bool given = accessory.handbrake && mapper.handbrake.sourceAxis >= 0;
        const std::size_t end = std::min(accessory.firstButton + accessory.buttonCount, mapper.buttonMap.size());
        for (std::size_t t = accessory.firstButton; t < end && !given; ++t) {
            given = mapper.buttonMap[t] >= 0 || mapper.buttonSecondary[t][0].mapped();
        }
        if (given) mapped.push_back(accessory);
    }
    return mapped;
}

std::size_t DeviceProfile::reportedButtonCount() const {
    std::size_t count = spec_.buttonNames.size() - (spec_.forceButton && !spec_.buttonNames.empty() ? 1 : 0);
    if (sequentialButtons()) count -= 3;
    for (const Accessory& accessory : spec_.accessories) count -= std::min(count, accessory.buttonCount);
    return count;
}

DeviceProfile::DeviceProfile(DeviceProfileSpec spec) : spec_(std::move(spec)) {
    for (std::size_t i = 0; i < spec_.buttonNames.size() && i < 32; ++i) {
        if (!spec_.buttonNames[i].empty()) buttonMask_ |= 1U << i;
    }
    for (std::size_t i = 0; i < native_.size(); ++i) {
        const bool given = i < spec_.nativeButtonOrder.size() && spec_.nativeButtonOrder[i] < native_.size();
        native_[i] = given ? spec_.nativeButtonOrder[i] : static_cast<std::uint8_t>(i);
    }
}

std::uint32_t DeviceProfile::nativeButtons(const std::uint32_t buttons) const {
    if (spec_.nativeButtonOrder.empty()) return buttons;
    std::uint32_t out = 0;
    for (std::size_t i = 0; i < native_.size(); ++i) {
        if ((buttons >> i) & 1U) out |= 1U << native_[i];
    }
    return out;
}

TargetReport DeviceProfile::encode(const WheelState& state) const {
    TargetReport report;
    const float steeringFraction = (std::clamp(finiteOr(state.steering, 0.0F), -1.0F, 1.0F) + 1.0F) * 0.5F;
    report.steering = lerp(spec_.steeringRange, steeringFraction);
    report.throttle = encodePedal(state.throttle);
    report.brake = encodePedal(state.brake);
    report.clutch = encodePedal(state.clutch);
    report.leftLever = encodePedal(state.leftLever);
    report.rightLever = encodePedal(state.rightLever);
    report.handbrake = encodePedal(state.handbrake);
    report.buttons = state.buttons & buttonMask_;   // a mapped button the wheel does not have never reaches the game
    // (The Force button stays in: the Live tab shows it pressed; the game never gets it, as the wheel reports
    // reportedButtonCount() buttons.)
    report.hat = state.hat;
    report.combined = combinedPedals(report);
    return report;
}

WheelState DeviceProfile::decode(const TargetReport& report) const {
    WheelState state;
    state.steering = fractionOf(spec_.steeringRange, report.steering) * 2.0F - 1.0F;
    state.throttle = decodePedal(report.throttle);
    state.brake = decodePedal(report.brake);
    state.clutch = decodePedal(report.clutch);
    state.leftLever = decodePedal(report.leftLever);
    state.rightLever = decodePedal(report.rightLever);
    state.handbrake = decodePedal(report.handbrake);
    state.buttons = report.buttons;
    state.hat = report.hat;
    return state;
}

TargetReport withRgtMode(TargetReport report, const RgtMode mode) {
    constexpr std::int32_t kRest = 65535;   // the RGT's pedals and levers rest at the top
    const bool levers = mode.pedalSet == RgtPedalSet::Levers;
    // Pressed further = lower (released at the top): a pedal and its lever together read as the one pressed further.
    const std::int32_t gas = levers ? std::min(report.throttle, report.rightLever) : report.throttle;
    const std::int32_t brake = levers ? std::min(report.brake, report.leftLever) : report.brake;
    switch (mode.effectiveAxes()) {
        case RgtAxes::Two: {
            TargetReport pair;
            pair.throttle = gas;
            pair.brake = brake;
            report.brake = combinedPedals(pair);
            report.throttle = kRest;
            report.clutch = kRest;
            report.rightLever = kRest;
            break;
        }
        case RgtAxes::Three:
            report.brake = brake;
            report.throttle = gas;
            report.clutch = kRest;
            report.rightLever = kRest;
            break;
        case RgtAxes::Five:
            if (levers) {
                report.clutch = report.leftLever;   // Slider 0
            } else {
                report.rightLever = kRest;          // Slider 1: off with the clutch
            }
            break;
    }
    report.leftLever = kRest;
    return report;
}

ButtonLayout layoutButtons(const IDeviceProfile& profile, const std::function<bool(const ButtonGroup&)>& hide) {
    ButtonLayout layout;
    std::vector<ButtonGroup> groups = profile.buttonGroups();
    // Named buttons no group has (and every one, without groups): Below, in number order.
    std::vector<bool> placed(profile.buttonCount(), false);
    for (ButtonGroup& group : groups) {
        std::erase_if(group.buttons, [&](const std::size_t b) {
            if (b >= placed.size() || placed[b] || profile.buttonName(b).empty()) return true;   // unknown or twice
            placed[b] = true;
            return false;
        });
    }
    ButtonGroup rest{groups.empty() ? std::string() : std::string("OTHER"), {}, ButtonGroup::Place::Below};
    for (std::size_t b = 0; b < placed.size(); ++b) {
        if (!placed[b] && !profile.buttonName(b).empty()) rest.buttons.push_back(b);
    }
    if (!rest.buttons.empty()) groups.push_back(std::move(rest));

    const auto hidden = [&hide](const ButtonGroup& group) { return !group.name.empty() && hide && hide(group); };
    for (const ButtonGroup& group : groups) {
        if (!group.buttons.empty() && hidden(group)) layout.hidden.push_back(group.name);
    }
    float columnY[2] = {0.0F, 0.0F};
    const auto heading = [&](const int column, const float y, const std::string& name) {
        if (name.empty()) return 0.0F;
        layout.cells.push_back({column, y, true, name, 0});
        return kButtonHeadingH;
    };
    for (const ButtonGroup& group : groups) {   // the columns first
        if (group.place == ButtonGroup::Place::Below || group.buttons.empty()) continue;
        const int column = group.place == ButtonGroup::Place::Left ? 0 : 1;
        float& y = columnY[column];
        if (hidden(group)) continue;
        y += heading(column, y, group.name);
        for (const std::size_t b : group.buttons) {
            layout.cells.push_back({column, y, false, {}, b});
            y += kButtonRowH;
        }
    }
    float y = std::max(columnY[0], columnY[1]);
    for (const ButtonGroup& group : groups) {   // then below both, two a row
        if (group.place != ButtonGroup::Place::Below || group.buttons.empty() || hidden(group)) continue;
        y += heading(0, y, group.name);
        for (std::size_t i = 0; i < group.buttons.size(); ++i) {
            layout.cells.push_back({static_cast<int>(i % 2), y, false, {}, group.buttons[i]});
            if (i % 2 == 1 || i + 1 == group.buttons.size()) y += kButtonRowH;
        }
    }
    layout.height = y;
    return layout;
}

int DeviceProfile::coreButton(const CoreButton button) const {
    const auto index = static_cast<std::size_t>(button);
    return index < spec_.coreButtons.size() ? spec_.coreButtons[index] : -1;
}

int DeviceProfile::gearButton(const std::size_t gear) const {
    return gear < spec_.gearButtons.size() ? spec_.gearButtons[gear] : -1;
}

std::string_view DeviceProfile::buttonName(const std::size_t index) const {
    return index < spec_.buttonNames.size() ? std::string_view(spec_.buttonNames[index]) : std::string_view();
}

std::int32_t DeviceProfile::encodePedal(const float travel) const {
    const float clamped = std::clamp(finiteOr(travel, 0.0F), 0.0F, 1.0F);   // not a number: released
    return lerp(spec_.pedalRange, spec_.pedalsReleasedAtMax ? 1.0F - clamped : clamped);
}

float DeviceProfile::decodePedal(const std::int32_t value) const {
    const float fraction = fractionOf(spec_.pedalRange, value);
    return spec_.pedalsReleasedAtMax ? 1.0F - fraction : fraction;
}

DeviceProfileSpec g920Spec() {
    DeviceProfileSpec spec;
    spec.identity.shortName = "G920";
    spec.identity.vendorId = 0x046D;
    spec.identity.productId = 0xC262;
    spec.identity.productName = "Logitech G920 Driving Force Racing Wheel USB";
    spec.identity.rotationDeg = 900.0F;
    spec.steeringRange = {0, 65535};
    spec.pedalRange = {0, 65535};
    // Pressed = the low end: a real G923's pedals rest at 255, the top (its USB capture, 2026-11-01); the G920's,
    // the same family, assumed alike.
    spec.pedalsReleasedAtMax = true;
    // DirectInput button order in PC mode (joy.cpl buttons 1..11), then the Driving Force Shifter on the wheel's
    // shifter port: joy.cpl 12 for reverse, 13..18 for gears 1..6 (kG920Buttons). joy.cpl 19 is there but nothing
    // presses it. joy.cpl 11 is the Xbox button: mappable as any other, never auto-mapped.
    spec.buttonNames = {
        "A",      "B",      "X",      "Y",      "R Paddle", "L Paddle", "Menu", "View", "RSB", "LSB",
        "Xbox",   "Gear R", "Gear 1", "Gear 2", "Gear 3",   "Gear 4",   "Gear 5", "Gear 6", "",
    };
    // As the G25's and G27's: the paddles; the rim's other buttons (View, Menu, LSB, RSB) as WHEEL; A, B, X, Y as
    // DIAMOND, by place. The D-pad is a hat.
    using Place = ButtonGroup::Place;
    spec.buttonGroups = {
        {"PADDLES", {5, 4}, Place::Left},                // L Paddle, R Paddle
        {"WHEEL", {7, 6, 9, 8}, Place::Left},            // View, Menu, LSB, RSB: left and right, top to bottom
        {"DIAMOND", {3, 2, 1, 0}, Place::Right},         // Y, X, B, A: the diamond top, left, right, bottom
        {"XBOX", {10}, Place::Right},                    // the Xbox button, on the bottom spoke
        {"SHIFTER", {12, 13, 14, 15, 16, 17, 11}, Place::Below},
    };
    spec.coreButtons = {0, 1, 2, 3, 5, 4};   // A, B, X, Y, L Paddle, R Paddle
    spec.gearButtons = logitechGears(kG920FirstGear);
    spec.gearButtons[kReverseGear] = static_cast<int>(kG920ReverseButton);
    return spec;
}

DeviceProfileSpec g25Spec() {
    DeviceProfileSpec spec;
    spec.identity.shortName = "G25";
    spec.identity.vendorId = 0x046D;
    spec.identity.productId = 0xC299;
    spec.identity.productName = "Logitech G25 Racing Wheel USB";
    spec.identity.rotationDeg = 900.0F;
    spec.identity.centringSpring = true;   // Logitech's software had one for it (CentringSpring.hpp)
    spec.steeringRange = {0, 65535};
    spec.pedalRange = {0, 65535};
    spec.pedalsReleasedAtMax = true;   // Logitech's pedals of that time report released as the top of the range
    // As games of its time saw it on Windows (Logitech's driver), from several sources (docs/target-g25.md): the
    // shifter's 4 red buttons 0-3 (left to right), the paddles 4 (right) and 5 (left), the wheel's two buttons
    // 6 (right) and 7 (left), gears 1-6 and reverse 8-14 (Logitech's own numbering; in sequential mode the shifter
    // presses 8 and 9), the shifter's 4 black buttons 15-18 (its diamond: top, left, bottom, right). The D-pad is a
    // hat. The native order (kG25Buttons) besides it.
    spec.buttonNames = {
        "Red 1",  "Red 2",  "Red 3",  "Red 4",  "R Paddle", "L Paddle", "R Wheel", "L Wheel",
        "Gear 1", "Gear 2", "Gear 3", "Gear 4", "Gear 5",   "Gear 6",   "Gear R",
        "Blk top", "Blk left", "Blk bottom", "Blk right",
        // The sequential mode's, WheelBri's own (sequentialMode), named as the TMX's and RGT's sequential shifters.
        "Shifter +", "Shifter -", "Mode switch",
    };
    using Place = ButtonGroup::Place;
    // The wheel's two groups side by side on top, the shifter unit's under them: both columns as tall (the wheel's
    // left and the shifter's right, as the G27's, left one column much shorter). The sequential mode's three after
    // the gears, in the shifter's group (the real one is a dial on the shifter): Mode switch beside Gear R, so that
    // Shifter + and Shifter - share the last row.
    spec.buttonGroups = {
        {"PADDLES", {5, 4}, Place::Left},                // L Paddle, R Paddle
        {"WHEEL", {7, 6}, Place::Right},                 // L Wheel, R Wheel
        {"RED", {0, 1, 2, 3}, Place::Left},              // the shifter's red buttons, left to right
        {"BLACK", {15, 16, 17, 18}, Place::Right},       // the shifter's black diamond
        {"SHIFTER", {8, 9, 10, 11, 12, 13, 14, 21, 19, 20}, Place::Below},
    };
    spec.sequentialMode = true;
    spec.nativeButtonOrder = kG25NativeOrder;
    spec.nativeButtonOrder.insert(spec.nativeButtonOrder.end(), {19, 20, 21});   // never reported: as they are
    // An Xbox-style rim's A, B, X, Y on the black diamond by place (bottom 17, right 18, left 16, top 15); paddles.
    spec.coreButtons = {17, 18, 16, 15, 5, 4};
    spec.gearButtons = logitechGears(kG25FirstGear);
    return spec;
}

DeviceProfileSpec g27Spec() {
    DeviceProfileSpec spec;
    spec.identity.shortName = "G27";
    spec.identity.vendorId = 0x046D;
    spec.identity.productId = 0xC29B;
    spec.identity.productName = "Logitech G27 Racing Wheel USB";
    spec.identity.rotationDeg = 900.0F;
    spec.identity.centringSpring = true;   // Logitech's software had one for it (CentringSpring.hpp)
    spec.steeringRange = {0, 65535};
    spec.pedalRange = {0, 65535};
    spec.pedalsReleasedAtMax = true;   // as the G25's
    // kG27Buttons: from users' reports, unverified (docs/target-g27.md).
    spec.buttonNames = {
        "Red 1",     "Red 2",     "Red 3",     "Red 4",     "R Paddle", "L Paddle", "R Wheel 1", "L Wheel 1",
        "Gear 1",    "Gear 2",    "Gear 3",    "Gear 4",    "Gear 5",   "Gear 6",   "Gear R",
        "Black 1",   "Black 2",   "Black 3",   "Black 4",
        "R Wheel 2", "L Wheel 2", "R Wheel 3", "L Wheel 3",
    };
    using Place = ButtonGroup::Place;
    spec.buttonGroups = {
        {"WHEEL", {7, 6, 20, 19, 22, 21}, Place::Left},  // left and right, top to bottom
        {"PADDLES", {5, 4}, Place::Left},                // L Paddle, R Paddle
        {"RED", {0, 1, 2, 3}, Place::Right},             // the shifter's red buttons
        {"BLACK", {15, 16, 17, 18}, Place::Right},       // the shifter's black buttons
        {"SHIFTER", {8, 9, 10, 11, 12, 13, 14}, Place::Below},
    };
    spec.nativeButtonOrder = kG27NativeOrder;
    spec.coreButtons = {17, 18, 16, 15, 5, 4};   // as the G25's: Black 1-4 are its diamond's top, left, bottom, right
    spec.gearButtons = logitechGears(kG27FirstGear);
    return spec;
}

DeviceProfileSpec g923Spec() {
    DeviceProfileSpec spec = g920Spec();   // the same axes, ranges and first 19 buttons
    spec.identity.shortName = "G923";
    spec.identity.productId = 0xC26E;
    spec.identity.productName = "Logitech G923 Racing Wheel for Xbox One and PC";
    // kG923Buttons: the G920's, then the 5 the G920 lacks; the order is unverified (docs/target-g923.md).
    spec.buttonNames.insert(spec.buttonNames.end(), {"Plus", "Minus", "Dial Right", "Dial Left", "Dial Enter"});
    using Place = ButtonGroup::Place;
    // As the G920's, with Plus and Minus on the left and the dial on the right (the order of Logitech's guide's
    // callouts; which side each is on: not confirmed).
    spec.buttonGroups = {
        {"PADDLES", {5, 4}, Place::Left},                // L Paddle, R Paddle
        {"WHEEL", {7, 6, 9, 8}, Place::Left},            // View, Menu, LSB, RSB: left and right, top to bottom
        {"ROCKER", {19, 20}, Place::Left},               // Plus, Minus
        {"DIAMOND", {3, 2, 1, 0}, Place::Right},         // Y, X, B, A: the diamond top, left, right, bottom
        {"DIAL", {22, 21, 23}, Place::Right},            // Dial Left, Dial Right, Dial Enter
        {"XBOX", {10}, Place::Right},                    // the Xbox button, on the bottom spoke
        {"SHIFTER", {12, 13, 14, 15, 16, 17, 11}, Place::Below},
    };
    return spec;
}

DeviceProfileSpec rgtSpec() {
    DeviceProfileSpec spec;
    spec.identity.shortName = "RGT";
    spec.identity.vendorId = 0x044F;
    spec.identity.productId = 0xB653;
    spec.identity.productName = "RGT Force Feedback Pro";
    spec.identity.rotationDeg = 270.0F;
    spec.identity.centringSpring = true;   // Thrustmaster's Control Panel had one ("By the wheel", 0-100%)
    spec.steeringRange = {0, 65535};
    spec.pedalRange = {0, 65535};
    spec.pedalsReleasedAtMax = true;   // a real RGT's pedals rest at 255 (linux-input 2008, evtest)
    // As printed on the real wheel (Thrustmaster's front view): the paddles say DOWN and UP, the sequential
    // shifter's base + and -; the rim's buttons carry nothing, so their number.
    spec.buttonNames = {"Down",     "Up",       "Button 3", "Button 4", "Button 5",  "Button 6", "Button 7",
                        "Button 8", "Shifter +", "Shifter -", "Button 11", "Button 12", "Force"};
    spec.forceButton = true;   // the last: WheelBri's own, never reported (kRgtForceButton)
    using Place = ButtonGroup::Place;
    // The rim has four buttons on its right, a diamond (DIAMOND), and three on its bottom spoke, the Force button
    // among them (WHEEL) (a 2009 review, lanoc.org, and the user). Which of Button 3-8 is where: not known (no document
    // gives it); placed as the Shadow picture has them.
    spec.buttonGroups = {
        {"PADDLES", {0, 1}, Place::Left},                          // DOWN, UP
        {"WHEEL", {6, 7, kRgtForceButton}, Place::Left},           // Button 7, 8, Force (centring spring off / on)
        {"DIAMOND", {2, 3, 4, 5}, Place::Right},                   // Button 3-6
        {"SHIFTER", {8, 9, 10, 11}, Place::Below},                 // Shifter +, -; Button 11, 12 (not reported)
    };
    // An Xbox-style rim's A, B, X, Y where Race Driver: GRID's RGT preset has Select (6), Back (5), Boost (4) and
    // Look back (3); the paddles on the paddles.
    spec.coreButtons = {5, 4, 3, 2, 0, 1};
    return spec;
}

DeviceProfileSpec tmxSpec() {
    DeviceProfileSpec spec;
    spec.identity.shortName = "TMX";
    spec.identity.vendorId = 0x044F;
    spec.identity.productId = 0xB67F;
    spec.identity.productName = "Thrustmaster TMX Racing Wheel";
    spec.identity.rotationDeg = 900.0F;   // 140-900 (Thrustmaster's help center, KB 1829)
    spec.identity.centringSpring = true;   // Thrustmaster's Control Panel: Auto-Center "by the wheel"
    spec.steeringRange = {0, 65535};
    spec.pedalRange = {0, 65535};
    spec.pedalsReleasedAtMax = true;   // a real TMX's pedals rest at 1023 of 0..1023 (captures/tmx)
    // As two games' TMX presets (044F:B67F) name them: Project Motor Racing's Thrustmaster_TMX.xml (each button's
    // label) and Forza Horizon 5's TMX profile (UI_OK 4, UI_CANCEL 8, UI_X 2, UI_Y 9, UI_BACK 6, UI_START 7, shift
    // down 0, up 1); DiRT Rally 2.0's agrees. LSB and RSB (5, 10): Project Motor Racing's only. 12: the Xbox
    // button, on the base (Thrustmaster's TMX PRO manual, "PC mapping": 13); mappable, never auto-mapped.
    spec.buttonNames = {"L Paddle", "R Paddle", "X", "LB", "A", "LSB", "View",
                        "Menu",     "B",        "Y", "RSB", "RB", "Xbox",
                        // the TH8A's (kTh8aButtons), its own device
                        "Gear 1", "Gear 2", "Gear 3", "Gear 4", "Gear 5", "Gear 6", "Gear 7", "Reverse",
                        "Shifter -", "Shifter +",
                        // the TSS Handbrake's (kTssButtons), its own device
                        "TSS -", "TSS +"};
    static_assert(kTmxAllButtons == 25, "13 on the wheel, 10 on the TH8A, 2 on the TSS");
    using Place = ButtonGroup::Place;
    spec.buttonGroups = {
        {"PADDLES", {0, 1}, Place::Left},                // L Paddle, R Paddle
        {"XBOX", {12}, Place::Left},                     // the Xbox button, on the base: under PADDLES, so both
                                                         // columns are about as tall as DIAMOND
        // LB, LSB, RSB, RB, View, Menu: two a row, as on the wheel (the lower pods outer and inner, then the bottom
        // spoke's pair), left to right
        {"WHEEL", {3, 5, 10, 11, 6, 7}, Place::Below},
        {"DIAMOND", {9, 2, 8, 4}, Place::Right},         // Y, X, B, A: the diamond top, left, right, bottom
        // The TH8A: two a row as on its gate (1 2, 3 4, 5 6, 7 R), then - and +
        {"SHIFTER", {13, 14, 15, 16, 17, 18, 19, 20, 21, 22}, Place::Below},
        // The TSS Handbrake's sequential mode (its lever is an axis: the Mapping tab's AXES)
        {"HANDBRAKE", {23, 24}, Place::Below},
    };
    spec.coreButtons = {4, 8, 2, 9, 0, 1};   // A, B, X, Y, L Paddle, R Paddle
    spec.gearButtons = {13, 14, 15, 16, 17, 18, 19, 20};   // Gear 1 .. Gear 7, Reverse: the TH8A's buttons 1-8
    spec.accessories = {
        {"TH8A", kTh8aVendorId, kTh8aProductId, "T500 RS Gear Shift", kTmxTh8aFirst, kTh8aButtons, false},
        {"TSS", kTssVendorId, kTssProductId, "TSS Handbrake", kTmxTssFirst, kTssButtons, true},
    };
    return spec;
}

std::unique_ptr<IDeviceProfile> makeProfile(const std::string_view name) {
    if (name == "g920") {
        return std::make_unique<DeviceProfile>(g920Spec());
    }
    if (name == "g25") {
        return std::make_unique<DeviceProfile>(g25Spec());
    }
    if (name == "g27") {
        return std::make_unique<DeviceProfile>(g27Spec());
    }
    if (name == "g923") {
        return std::make_unique<DeviceProfile>(g923Spec());
    }
    if (name == "tm_rgt") {
        return std::make_unique<DeviceProfile>(rgtSpec());
    }
    if (name == "tm_tmx") {
        return std::make_unique<DeviceProfile>(tmxSpec());
    }
    return nullptr;
}

}  // namespace wheelbri
