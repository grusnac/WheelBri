// SPDX-License-Identifier: GPL-3.0-or-later
#include "ShadowView.hpp"

#include "UiStyle.hpp"

#include <algorithm>
#include <cctype>
#include <cmath>
#include <cstdio>
#include <functional>
#include <optional>
#include <tuple>
#include <utility>

namespace wheelbri::service {

namespace {

using ui::Colour;

constexpr float kPi = 3.14159265F;

// The G25's and G27's buttons as named (DeviceProfile.hpp, g25Spec, g27Spec): Driver order, 0-based. 0..18 are the
// same on both; the G27 adds its wheel's lower buttons 19..22.
constexpr std::size_t kRed1 = 0;            // red 1-4: 0..3, left to right
constexpr std::size_t kRPaddle = 4;
constexpr std::size_t kLPaddle = 5;
constexpr std::size_t kRWheel = 6;           // the G27's R Wheel 1
constexpr std::size_t kLWheel = 7;           // the G27's L Wheel 1
constexpr std::size_t kGear1 = 8;           // gears 1-6: 8..13, reverse 14
constexpr std::size_t kGearR = 14;
constexpr std::size_t kBlkTop = 15;         // the black diamond: top, left, bottom, right 15..18 (G27: Black 1-4)
constexpr std::size_t kRWheel2 = 19;        // the G27 only
constexpr std::size_t kLWheel2 = 20;
constexpr std::size_t kRWheel3 = 21;
constexpr std::size_t kLWheel3 = 22;
constexpr std::size_t kG25Buttons = 19;
constexpr std::size_t kG27Buttons = 23;

// The G920's (g920Spec): A B X Y 0..3, the paddles as above, Menu, View, RSB, LSB, Xbox 6..10, gear R 11, 1-6
// 12..17.
constexpr std::size_t kMenu = 6;
constexpr std::size_t kView = 7;
constexpr std::size_t kRsb = 8;
constexpr std::size_t kLsb = 9;
constexpr std::size_t kXbox = 10;
constexpr std::size_t kG920GearR = 11;
constexpr std::size_t kG920Gear1 = 12;
constexpr std::size_t kG920Buttons = 19;
// The G923 (Xbox and PC): the G920's 0..18, then its Plus / Minus rocker and the dial (g923Spec).
constexpr std::size_t kPlus = 19;
constexpr std::size_t kMinus = 20;
constexpr std::size_t kDialRight = 21;
constexpr std::size_t kDialLeft = 22;
constexpr std::size_t kDialEnter = 23;
constexpr std::size_t kG923Buttons = 24;
// The RGT's (rgtSpec): the paddles Down and Up, Button 3-8 on the rim, the stick's + and -, the base's 11 and 12.
constexpr std::size_t kRgtDown = 0;
constexpr std::size_t kRgtUp = 1;
constexpr std::size_t kRgtStickPlus = 8;
constexpr std::size_t kRgtStickMinus = 9;
constexpr std::size_t kRgtBaseLeft = 10;
constexpr std::size_t kRgtBaseRight = 11;
// The RGT's wheel: about 15% bigger than the Logitech wheels', a little lower so its steering line clears the heading.
constexpr float kRgtWheelY = 250.0F;   // every wheel the TMX's size and place (kTmxWheelR, kTmxWheelY)
constexpr float kRgtWheelR = 152.0F;

// The TMX's (tmxSpec): the paddles 0 and 1, X 2, the lower left pod's outer and inner 3 and 5, A 4, View and Menu 6
// and 7, B 8, Y 9, the lower right pod's inner and outer 10 and 11, the base's Xbox button 12 (Thrustmaster's TMX PRO
// manual, "PC mapping": 1-13).
constexpr std::size_t kTmxLPaddle = 0;
constexpr std::size_t kTmxRPaddle = 1;
constexpr std::size_t kTmxX = 2;
constexpr std::size_t kTmxLeftOuter = 3;
constexpr std::size_t kTmxA = 4;
constexpr std::size_t kTmxLeftInner = 5;
constexpr std::size_t kTmxView = 6;
constexpr std::size_t kTmxMenu = 7;
constexpr std::size_t kTmxB = 8;
constexpr std::size_t kTmxY = 9;
constexpr std::size_t kTmxRightInner = 10;
constexpr std::size_t kTmxRightOuter = 11;
constexpr std::size_t kTmxXbox = 12;
// The TMX's accessories beside its pedals (the pedals end at x 410): the TH8A, then the TSS Handbrake.
constexpr float kTh8aX = 426.0F;
constexpr float kTh8aW = 256.0F;
constexpr float kTh8aH = 200.0F;
constexpr float kTssX = 700.0F;
constexpr float kTssW = 160.0F;   // wide and low: its lever ends under the TH8A's top
// The TMX's wheel: a little bigger than the RGT's, its face (pods, buttons, hub) the RGT's size, so the paddles fit
// between the pods and the rim with room either side; a little lower, its steering line clear of the heading.
constexpr float kTmxWheelY = 250.0F;
constexpr float kTmxWheelR = 152.0F;
constexpr float kTmxFaceR = 140.0F;

// The picture is laid out on the design's coordinates (the sketches': its heading at y 54); draw() moves it to `top`.
constexpr float kDesignTop = 54.0F;

// Wheel.
// Its centre: the labels beside it get 12 characters on the left (cx - R - 24 = 100) and from cx + R + 30 on the
// right, short of the list column (kListX).
constexpr float kWheelX = 276.0F;
// A label in a row of names beside the wheel (A B X Y, Y X, LB LSB): its first characters, so a row of four ends
// short of the list column.
constexpr std::size_t kRowChars = 3;
constexpr float kWheelY = 250.0F;   // the TMX's size and place, as every wheel's
constexpr float kWheelR = 152.0F;
// Pedals.
constexpr float kPedalsX = 30.0F;
constexpr float kPedalsY = 412.0F;
constexpr float kPedalsH = 230.0F;   // their base's bottom: the baseline every shifter and accessory stands on too
// Every unit beside the pedals stands on their baseline, 16 px after them (the pedals end at x 410), and has only its
// name under it; its buttons' labels sit inside it.
constexpr float kUnitX = 426.0F;
// The G920's Driving Force Shifter: a box with the gate in its boot, no buttons: the TH8A's size and gate.
constexpr float kDfsX = kUnitX;
constexpr float kDfsW = 256.0F;
constexpr float kDfsH = 200.0F;
constexpr float kDfsY = kPedalsY + kPedalsH - kDfsH;
// Shifter (its button panel left, the gate right).
constexpr float kShifterX = kUnitX;
constexpr float kShifterW = 500.0F;
constexpr float kShifterH = 262.0F;
constexpr float kShifterY = kPedalsY + kPedalsH - kShifterH;
// The right-hand list ends there (less the live view's block), clear of the tallest unit under it.
constexpr float kListBottom = 354.0F;
// The right-hand list starts here in the design (further right in a wider window).
constexpr float kListX = 600.0F;
constexpr float kListW = 356.0F;

constexpr float kSteeringTrackDeg = 150.0F;   // the arc round the rim: full lock either way

bool bit(const std::uint32_t bits, const std::size_t n) { return n < 32 && ((bits >> n) & 1U) != 0; }

std::string cut(std::string value, const std::size_t chars) {
    if (value.size() > chars) value.resize(chars);
    return value;
}

// A label beside a gear's slot: the slots are only 32-36 px apart, so "Gear 1" shows as G1 and "Gear R" or "Reverse" as
// R; any other name its first 4 characters.
std::string gateLabel(const std::string& name) {
    std::string lower = name;
    for (char& c : lower) c = static_cast<char>(std::tolower(static_cast<unsigned char>(c)));
    if (lower == "reverse" || lower == "gear r") return "R";
    if (lower.size() > 5 && lower.rfind("gear ", 0) == 0) return "G" + cut(name.substr(5), 3);
    return cut(name, 4);
}

// A gear's print by its slot on every gate (the TH8A's): 1..7, R. The rig's label outside the boot is short: G1.., R.
// Every gate places them alike: a print 21 above its top-row slot or 14 under its bottom-row one, clear of the knob
// (r 11) by 2 either way; a label 13 above the boot or 6 under it, 4 from its edge either way (the letters fill the
// 8-pixel line from just above it, so a text under something starts lower than one over it ends).
std::string gearPrint(const std::size_t gear, const bool reverse) {
    return reverse ? std::string("R") : std::to_string(gear + 1);
}

// --- the G920's face, in the wheel's units (R = 1, x right, y down from its centre) --------------------------------

// The face's parts and their buttons' places, sized down from the photo's (Logitech's G920 front view) so the paddles
// show beside them, as on the real wheel; the buttons themselves keep their size, for their print.
constexpr float kFace = 0.88F;

// A right half (top to bottom) and its mirror image: the whole outline, clockwise.
std::vector<ShapePoint> mirrored(const std::vector<ShapePoint>& half) {
    std::vector<ShapePoint> all = half;
    for (auto it = half.rbegin(); it != half.rend(); ++it) all.push_back({-it->x, it->y});
    return all;
}

// Corners rounded off: each round cuts every corner of the closed outline at a quarter and three quarters of its
// sides (Chaikin); three rounds leave smooth curves.
std::vector<ShapePoint> rounded(std::vector<ShapePoint> points, const int rounds) {
    for (int round = 0; round < rounds; ++round) {
        std::vector<ShapePoint> next;
        next.reserve(points.size() * 2);
        for (std::size_t i = 0; i < points.size(); ++i) {
            const ShapePoint a = points[i];
            const ShapePoint b = points[(i + 1) % points.size()];
            next.push_back({0.75F * a.x + 0.25F * b.x, 0.75F * a.y + 0.25F * b.y});
            next.push_back({0.25F * a.x + 0.75F * b.x, 0.25F * a.y + 0.75F * b.y});
        }
        points = std::move(next);
    }
    return points;
}

// Sized by `scale` (the G920's kFace), and kept inside `reach` (the rim's outer edge: what runs under the rim stops
// there).
std::vector<ShapePoint> placed(std::vector<ShapePoint> points, const float scale = kFace, const float reach = 0.98F) {
    for (ShapePoint& p : points) {
        p = {p.x * scale, p.y * scale};
        const float d = std::hypot(p.x, p.y);
        if (d > reach) p = {p.x * reach / d, p.y * reach / d};
    }
    return points;
}

// The brushed plate across the middle (View, Menu, LSB and RSB sit on it) out to the rim, running down into the
// bottom spoke; open below it either side of the spoke.
const std::vector<ShapePoint>& g920Plate() {
    static const std::vector<ShapePoint> outline = placed(rounded(
        mirrored({{0.0F, -0.14F}, {1.10F, -0.14F}, {1.10F, 0.30F}, {0.62F, 0.31F}, {0.36F, 0.34F}, {0.22F, 0.42F},
                  {0.15F, 0.56F}, {0.20F, 0.78F}, {0.33F, 1.10F}, {0.0F, 1.10F}}),
        2));
    return outline;
}

// The black console over the plate's top: two wings (the D-pad's, A B X Y's), dipping between them over the hub.
// The G25's spokes (Logitech's front view): one brushed plate, no holes: an oval round the hub, slim side spokes
// straight out to the rim, curving down underneath into the bottom spoke, which narrows to a waist and widens a little
// into the rim.
const std::vector<ShapePoint>& g25Spokes() {
    static const std::vector<ShapePoint> outline = placed(
        rounded(mirrored({{0.0F, -0.34F}, {0.15F, -0.33F}, {0.28F, -0.25F}, {0.40F, -0.13F}, {0.70F, -0.12F},
                          {1.0F, -0.15F}, {1.0F, 0.12F}, {0.70F, 0.10F}, {0.42F, 0.11F}, {0.32F, 0.20F},
                          {0.24F, 0.32F}, {0.15F, 0.48F}, {0.13F, 0.60F}, {0.15F, 0.80F}, {0.18F, 1.0F},
                          {0.0F, 1.0F}}),
                2),
        1.0F);
    return outline;
}

// The G27's (Logitech's front view): brushed side spokes straight out, sweeping down into the rim underneath; a
// slim bottom spoke.
const std::vector<ShapePoint>& g27Spokes() {
    static const std::vector<ShapePoint> outline = placed(
        rounded(mirrored({{0.0F, -0.19F}, {0.40F, -0.19F}, {0.60F, -0.18F}, {1.0F, -0.20F}, {1.0F, 0.42F},
                          {0.62F, 0.38F}, {0.50F, 0.26F}, {0.40F, 0.20F}, {0.24F, 0.22F}, {0.14F, 0.32F},
                          {0.12F, 0.45F}, {0.12F, 0.75F}, {0.14F, 1.0F}, {0.0F, 1.0F}}),
                2),
        1.0F);
    return outline;
}

// The RGT's (Thrustmaster's front view): one black plate, the hub across the middle, side spokes straight out to the
// rim, curving down underneath into a wide bottom spoke that carries three buttons.
const std::vector<ShapePoint>& rgtSpokes() {
    static const std::vector<ShapePoint> outline = placed(
        rounded(mirrored({{0.0F, -0.30F}, {0.22F, -0.30F}, {0.38F, -0.26F}, {0.60F, -0.27F}, {1.0F, -0.30F},
                          {1.0F, 0.18F}, {0.70F, 0.19F}, {0.52F, 0.22F}, {0.40F, 0.30F}, {0.30F, 0.42F},
                          {0.25F, 0.60F}, {0.25F, 0.80F}, {0.30F, 1.0F}, {0.0F, 1.0F}}),
                2),
        1.0F);
    return outline;
}

// The TMX's (Thrustmaster's front view): one black plate, its top straight across between the button pods, side
// spokes straight out to the rim, its lower edge rising from the rim under the lower pods into a bottom spoke that
// narrows and widens again into the rim. Runs under the rim all round (no gaps where it meets it).
const std::vector<ShapePoint>& tmxPlate() {
    static const std::vector<ShapePoint> outline = placed(
        rounded(mirrored({{0.0F, -0.267F}, {0.23F, -0.267F}, {0.534F, -0.175F}, {1.0F, -0.175F}, {1.0F, 0.156F},
                          {0.534F, 0.138F}, {0.221F, 0.285F}, {0.175F, 0.414F}, {0.156F, 0.662F}, {0.21F, 1.0F},
                          {0.0F, 1.0F}}),
                2),
        1.0F);
    return outline;
}

const std::vector<ShapePoint>& g920Wings() {
    static const std::vector<ShapePoint> outline = placed(rounded(
        mirrored({{0.0F, -0.33F}, {0.10F, -0.34F}, {0.20F, -0.38F}, {0.30F, -0.41F}, {0.45F, -0.42F},
                  {0.58F, -0.40F}, {0.68F, -0.35F}, {0.73F, -0.27F}, {0.73F, -0.12F}, {0.67F, -0.05F},
                  {0.52F, -0.03F}, {0.38F, -0.03F}, {0.28F, 0.02F}, {0.0F, 0.04F}}),
        3));
    return outline;
}

}  // namespace

bool ShadowView::hasPicture(const IDeviceProfile& profile) {
    const std::string& name = profile.identity().shortName;
    return (name == "G25" && profile.buttonCount() == kG25Buttons + 3) ||   // the sequential mode's three after
           (name == "G27" && profile.buttonCount() == kG27Buttons) ||
           (name == "G920" && profile.buttonCount() == kG920Buttons) ||
           (name == "G923" && profile.buttonCount() == kG923Buttons) ||
           (name == "RGT" && profile.buttonCount() == kRgtForceButton + 1) ||
           (name == "TMX" && profile.buttonCount() == kTmxAllButtons);
}

ShadowView::ShadowView(ui::UiWindow& window, const IDeviceProfile& profile, const MapperConfig& mapper)
    : window_(window), profile_(profile), mapper_(mapper) {
    const std::string& name = profile.identity().shortName;
    if (name == "G27") picture_ = Picture::G27;
    if (name == "RGT") {
        picture_ = Picture::RGT;
        gear1_ = MapperConfig::kMaxTargetButtons;   // no gears: Shifter + and - are buttons 8 and 9
    }
    if (name == "TMX") {
        picture_ = Picture::TMX;
        gear1_ = MapperConfig::kMaxTargetButtons;   // no gears
    }
    if (name == "G920" || name == "G923") {
        picture_ = name == "G920" ? Picture::G920 : Picture::G923;
        gear1_ = kG920Gear1;
        gearR_ = kG920GearR;
    }
}

// --- what a control is called ---------------------------------------------------------------------------------------

std::string ShadowView::sourceLabel(const int device, const int index, const bool axis) const {
    if (index < 0) return {};
    if (device == 0) {
        if (axis) return index < static_cast<int>(RawInputState::kMaxAxes) ? mapper_.sourceAxisLabels[static_cast<std::size_t>(index)] : std::string();
        return index < static_cast<int>(MapperConfig::kMaxSourceButtons)
                   ? mapper_.sourceButtonLabels[static_cast<std::size_t>(index)]
                   : std::string();
    }
    if (device < 1 || static_cast<std::size_t>(device) > accessories_.size()) return {};
    const DeviceLabels& labels = accessories_[static_cast<std::size_t>(device - 1)];
    if (axis) return index < static_cast<int>(labels.axes.size()) ? labels.axes[static_cast<std::size_t>(index)] : std::string();
    return index < static_cast<int>(labels.buttons.size()) ? labels.buttons[static_cast<std::size_t>(index)] : std::string();
}

std::string ShadowView::sourceName(const int device, const int index, const bool axis) const {
    if (index < 0) return "--";
    std::string label = sourceLabel(device, index, axis);
    if (!label.empty()) return label;
    std::string owner = "Rig";
    if (device > 0 && static_cast<std::size_t>(device) <= accessories_.size()) {
        const DeviceLabels& labels = accessories_[static_cast<std::size_t>(device - 1)];
        owner = labels.name.empty() ? deviceId(labels.vendorId, labels.productId) : labels.name.substr(0, 10);
    }
    return owner + (axis ? " ax" : " ") + std::to_string(index);
}

bool ShadowView::driven(const std::size_t target) const {
    if (target >= MapperConfig::kMaxTargetButtons) return false;
    return mapper_.buttonMap[target] >= 0 || mapper_.buttonSecondary[target][0].mapped();
}

std::string ShadowView::number(const std::size_t target) const {
    // The G25's sequential mode, as its Mapping tab rows: Shifter + and Shifter - Gear 1's and Gear 2's numbers (what
    // the game gets from them in Sequential), Mode switch none.
    std::size_t numbered = target;
    if (const std::optional<SequentialButtons> seq = profile_.sequentialButtons()) {
        if (target == seq->modeSwitch) return {};
        if (target == seq->shiftUp || target == seq->shiftDown) {
            numbered = static_cast<std::size_t>(profile_.gearButton(target == seq->shiftUp ? 0 : 1));
        }
    }
    const int n = gameButtonNumber(profile_, order_, numbered);
    return n < 0 ? std::string() : std::to_string(n);
}

std::optional<std::size_t> ShadowView::gateSlot(const std::size_t target) const {
    if (gear1_ >= MapperConfig::kMaxTargetButtons) return std::nullopt;   // no gears
    if (target == gearR_) return 6;
    if (target >= gear1_ && target < gear1_ + 6) return target - gear1_;
    return std::nullopt;
}

std::string ShadowView::label(const std::size_t target) const {
    if (target < MapperConfig::kMaxTargetButtons) {
        std::string rig = sourceLabel(mapper_.buttonDevice[target], mapper_.buttonMap[target], false);
        if (!rig.empty()) return rig;
    }
    // None: the target's own name; a gear is just its print (1.., R) on the gate.
    if (const auto slot = gateSlot(target)) return gearPrint(*slot, *slot == 6);
    return std::string(profile_.buttonName(target));
}

std::string ShadowView::printed(const std::size_t target) const {
    if (picture_ == Picture::RGT) {   // the paddles' and the stick's print
        if (target == kRgtDown) return "DOWN";
        if (target == kRgtUp) return "UP";
        if (target == kRgtStickPlus) return "+";
        if (target == kRgtStickMinus) return "-";
        return {};
    }
    if (picture_ == Picture::TMX) {   // the letters printed over the four face buttons
        if (target == kTmxY || target == kTmxX || target == kTmxA || target == kTmxB) {
            return std::string(profile_.buttonName(target));
        }
        // The TH8A's gate (1..7, R) and the accessories' - and +.
        if (target >= kTmxTh8aFirst && target < kTmxTh8aFirst + kGearCount) {
            return gearPrint(target - kTmxTh8aFirst, target == kTmxTh8aFirst + kReverseGear);
        }
        if (target == kTmxTh8aFirst + 8 || target == kTmxTssFirst) return "-";
        if (target == kTmxTh8aFirst + 9 || target == kTmxTssFirst + 1) return "+";
        return {};
    }
    if (!xbox()) return {};
    if (target <= 3 || target == kRsb || target == kLsb) return std::string(profile_.buttonName(target));   // A B X Y
    if (picture_ == Picture::G923 && target == kPlus) return "+";
    if (picture_ == Picture::G923 && target == kMinus) return "-";
    if (const auto slot = gateSlot(target)) return gearPrint(*slot, *slot == 6);
    return {};   // View, Menu, Xbox: symbols; the paddles: nothing
}

std::string ShadowView::axisLabel(const PedalConfig& pedal, const char* const fallback) const {
    std::string rig = sourceLabel(pedal.sourceDevice, pedal.sourceAxis, true);
    return rig.empty() ? std::string(fallback) : rig;
}

std::string ShadowView::hatLabel(const std::size_t direction) const {
    static constexpr std::array<const char*, 4> kNames = {"Up", "Right", "Down", "Left"};
    const HatButtons& hat = mapper_.hatButtons;
    const std::array<int, 4> sources = {hat.up, hat.right, hat.down, hat.left};
    std::string rig = sourceLabel(hat.devices[direction], sources[direction], false);
    return rig.empty() ? std::string(kNames[direction]) : rig;
}

float ShadowView::steeringDegrees(const WheelState& state) const {
    return std::clamp(state.steering, -1.0F, 1.0F) * mapper_.steering.targetRotationDeg * 0.5F;
}

Colour ShadowView::controlColour(const std::size_t target, const std::uint32_t pressed, const Colour idle,
                                 const Colour off) const {
    if (bit(pressed, target)) return style::kActive;
    return driven(target) ? idle : off;
}

Colour ShadowView::labelColour(const std::size_t target, const std::uint32_t pressed) const {
    if (bit(pressed, target)) return style::kActive;
    return driven(target) ? style::kText : style::kFaint;
}

// --- drawing helpers ------------------------------------------------------------------------------------------------

void ShadowView::polygon(const std::initializer_list<ShapePoint> points, const Colour colour) {
    points_.assign(points.begin(), points.end());
    window_.fillPolygon(points_, colour);
}

void ShadowView::roundedRect(const float x, const float y, const float w, const float h, const float radius,
                             const Colour colour) {
    roundedRectOutline(x, y, w, h, radius);
    window_.fillPolygon(points_, colour);
}

void ShadowView::roundedRectOutline(const float x, const float y, const float w, const float h, const float radius) {
    const float r = std::min({radius, w / 2, h / 2});
    points_.clear();
    // The four corners' quarter circles, clockwise from the top left.
    const std::array<ShapePoint, 4> centres = {{{x + r, y + r}, {x + w - r, y + r}, {x + w - r, y + h - r}, {x + r, y + h - r}}};
    constexpr int kSteps = 8;
    for (std::size_t c = 0; c < centres.size(); ++c) {
        const float start = kPi + static_cast<float>(c) * kPi / 2;
        for (int i = 0; i <= kSteps; ++i) {
            const float a = start + static_cast<float>(i) * (kPi / 2) / kSteps;
            points_.push_back({centres[c].x + std::cos(a) * r, centres[c].y + std::sin(a) * r});
        }
    }
}

void ShadowView::roundedRectBelow(const float x, const float y, const float w, const float h, const float radius,
                                  const float fromY, const Colour colour) {
    if (fromY >= y + h) return;
    roundedRectOutline(x, y, w, h, radius);
    if (fromY <= y) {
        window_.fillPolygon(points_, colour);
        return;
    }
    // Cut the outline at fromY (it is convex, so one pass keeps it whole): the lit part keeps the face's own corners.
    std::vector<ShapePoint>& cut = cutPoints_;
    cut.clear();
    for (std::size_t i = 0; i < points_.size(); ++i) {
        const ShapePoint a = points_[i];
        const ShapePoint b = points_[(i + 1) % points_.size()];
        const bool aIn = a.y >= fromY;
        const bool bIn = b.y >= fromY;
        if (aIn) cut.push_back(a);
        if (aIn != bIn) cut.push_back({a.x + (b.x - a.x) * (fromY - a.y) / (b.y - a.y), fromY});
    }
    if (cut.size() >= 3) window_.fillPolygon(cut, colour);
}

void ShadowView::annularArc(const float cx, const float cy, const float outer, const float inner, const float fromDeg,
                            const float toDeg, const Colour colour) {
    // Angles clockwise from the top, as a wheel turns.
    const float from = std::min(fromDeg, toDeg);
    const float to = std::max(fromDeg, toDeg);
    if (to - from < 0.01F) return;
    const int steps = std::clamp(static_cast<int>((to - from) / 3.0F), 2, 120);
    points_.clear();
    for (int i = 0; i <= steps; ++i) {
        const float a = (from + (to - from) * static_cast<float>(i) / static_cast<float>(steps)) * kPi / 180.0F;
        points_.push_back({cx + std::sin(a) * outer, cy - std::cos(a) * outer});
    }
    for (int i = steps; i >= 0; --i) {
        const float a = (from + (to - from) * static_cast<float>(i) / static_cast<float>(steps)) * kPi / 180.0F;
        points_.push_back({cx + std::sin(a) * inner, cy - std::cos(a) * inner});
    }
    window_.fillPolygon(points_, colour);
}

void ShadowView::numberOn(const float x, const float y, const std::size_t target, const bool pressed) {
    const std::string n = number(target);
    window_.text(x - static_cast<float>(n.size()) * 4.0F, y - 4.0F, n,
                 pressed ? style::kDark : (driven(target) ? style::kText : style::kFaint));
}

Colour ShadowView::inkOn(const std::size_t target, const std::uint32_t pressed, const Colour idle) const {
    if (bit(pressed, target)) return style::kDark;
    return driven(target) ? idle : style::kFaint;
}

void ShadowView::printedOn(const float x, const float y, const std::size_t target, const Colour ink,
                           const Colour under) {
    if (target == kView) {   // two overlapping windows
        window_.fill(x - 5, y - 4, 6, 5, ink);
        window_.fill(x - 4, y - 3, 4, 3, under);
        window_.fill(x - 1, y - 1, 6, 5, ink);
        window_.fill(x, y, 4, 3, under);
    } else if (target == kMenu) {   // three lines
        for (const float k : {-3.0F, 0.0F, 3.0F}) window_.fill(x - 4, y + k - 1, 9, 1.6F, ink);
    } else if (target == kXbox) {   // the sphere with its X
        window_.fillEllipse(x, y, 6, 6, ink);
        for (const float d : {1.0F, -1.0F}) {
            constexpr float kW = 0.7F;
            polygon({{x - 4 - kW, y - d * (4 - kW)}, {x - 4 + kW, y - d * (4 + kW)}, {x + 4 + kW, y + d * (4 - kW)},
                     {x + 4 - kW, y + d * (4 + kW)}},
                    under);
        }
    } else {
        const std::string text = printed(target);
        if (!text.empty()) textCentred(x, y - 4, text, ink);
    }
}

void ShadowView::dpad(const float x, const float y, const float arm, const float half, const std::int8_t hat,
                      const Colour colour) {
    polygon({{x - half, y - half - arm}, {x + half, y - half - arm}, {x + half, y - half}, {x + half + arm, y - half},
             {x + half + arm, y + half}, {x + half, y + half}, {x + half, y + half + arm}, {x - half, y + half + arm},
             {x - half, y + half}, {x - half - arm, y + half}, {x - half - arm, y - half}, {x - half, y - half}},
            colour);
    // Hat 0..7 clockwise from up: the arms it presses (a diagonal lights two).
    if (hat == 7 || hat == 0 || hat == 1) window_.fill(x - half, y - half - arm, half * 2, arm, style::kActive);
    if (hat >= 1 && hat <= 3) window_.fill(x + half, y - half, arm, half * 2, style::kActive);
    if (hat >= 3 && hat <= 5) window_.fill(x - half, y + half, half * 2, arm, style::kActive);
    if (hat >= 5 && hat <= 7) window_.fill(x - half - arm, y - half, arm, half * 2, style::kActive);
}

void ShadowView::wheelShape(const std::vector<ShapePoint>& unit, const float cx, const float cy, const float r,
                            const Colour colour) {
    points_.clear();
    for (const ShapePoint& p : unit) points_.push_back({cx + p.x * r, cy + p.y * r});
    window_.fillPolygon(points_, colour);
}

void ShadowView::textLeftOf(const float rightX, const float y, const std::string& value, const Colour colour) {
    window_.text(rightX - static_cast<float>(value.size()) * ui::kCharWidth, y, value, colour);
}

void ShadowView::textCentred(const float x, const float y, const std::string& value, const Colour colour) {
    window_.text(x - static_cast<float>(value.size()) * ui::kCharWidth / 2, y, value, colour);
}

// --- the picture ----------------------------------------------------------------------------------------------------

float ShadowView::columnX() const { return std::max(kListX, window_.width() - kListW - 4); }

// The list's room ends above the shifter (it reaches under the list in the design's width).
float ShadowView::reserveTop() const { return Y(kListBottom) - columnReserve_; }

void ShadowView::draw(const WheelState& state, const TargetReport& report, const float top) {
    offY_ = top - kDesignTop;
    const float listX = columnX();
    style::headingBand(window_, 0, Y(54), listX - 10);
    style::heading(window_, 6, Y(54), "SHADOW");
    window_.text(62, Y(54),
                 xbox() ? "your labels beside, the " + profile_.identity().shortName + "'s own print on the buttons"
                        : std::string("your labels beside, the game's numbers on the buttons"),
                 style::kDim);
    style::headingBand(window_, listX, Y(54), window_.width() - listX);
    style::heading(window_, listX + 6, Y(54), "PRESSED NOW");
    // The legend, each word in its column's colour (as the force feedback's): your control -> the target's.
    window_.text(listX + 102, Y(54), "yours", style::kText);
    window_.text(listX + 102 + 6 * ui::kCharWidth, Y(54), "->", style::kDim);
    window_.text(listX + 102 + 9 * ui::kCharWidth, Y(54), profile_.identity().shortName, style::kActive);

    if (picture_ == Picture::RGT) {
        drawRgtWheel(state, report.buttons, report.hat);
    } else if (picture_ == Picture::TMX) {
        drawTmxWheel(state, report.buttons, report.hat);
    } else {
        drawWheel(state, report.buttons, report.hat);
    }
    drawPedals(state);
    if (picture_ == Picture::TMX) {
        // No shifter of its own: its accessories, devices of their own (as on a real PC).
        drawTh8a(report.buttons);
        drawTss(state, report.buttons);
    } else if (picture_ == Picture::RGT) {
        drawRgtShifter(report.buttons);
    } else if (xbox()) {
        drawDrivingForceShifter(report.buttons);
    } else {
        drawShifter(report.buttons, report.hat);
    }
    drawList(state, report, listX);
}

void ShadowView::drawWheel(const WheelState& state, const std::uint32_t pressed, const std::int8_t hat) {
    const float cx = kWheelX;
    const float cy = Y(kWheelY);
    const float R = kWheelR;
    const auto at = [&](const float x, const float y) { return ShapePoint{cx + x * R, cy + y * R}; };

    // The paddles: half-moon blades behind the red buttons (the G27's: Wheel 1), nearly upright (the top leaning in a
    // little; the G920's upright), the round side out, with rounded tips. Drawn first: the spokes and buttons are in
    // front of them. A blade is its middle line (bowed outwards) with edges offset square to it by a half width that
    // swells from the tips' to the middle's; each tip is a half circle of exactly the tip's half width, turned along
    // the blade, so it runs on from the edges. The G27's and G920's are long and wide, the G25's smaller (as the real
    // one); the number on the top part (on the G27: above Wheel 2; the G920's carry none).
    std::array<ShapePoint, 2> paddleNumber{};
    for (const auto& [target, side] : {std::pair{kLPaddle, -1.0F}, std::pair{kRPaddle, 1.0F}}) {
        // The G25's (Logitech's front view): smaller, with slimmer tips, from above the side spoke to just below it.
        const bool g25 = picture_ == Picture::G25;
        const ShapePoint centre = at(side * (g25 ? 0.55F : 0.62F), g25 ? -0.07F : 0.05F);
        const float tipHalf = (g25 ? 0.05F : 0.09F) * R;
        const float midHalf = (g25 ? 0.11F : 0.10F) * R;
        const float length = (g25 ? 0.80F : 1.0F) * R - 2 * tipHalf;   // between the tips' centres
        const float numberAt = g25 ? 0.14F : 0.06F;                    // along the blade, from its top
        const float tilt = (xbox() ? 0.0F : 5.0F) * kPi / 180.0F;
        constexpr int kSteps = 32;
        constexpr int kCapSteps = 12;
        // A point of the blade's own frame (x outwards, y down, from `centre`) on the window.
        const auto place = [&](const float lx, const float ly) {
            const float xr = lx * std::cos(tilt) + ly * std::sin(tilt);
            const float yr = -lx * std::sin(tilt) + ly * std::cos(tilt);
            return ShapePoint{centre.x + side * xr, centre.y + yr};
        };
        const float bow = (g25 ? 0.10F : 0.125F) * R;
        const auto middle = [&](const float u) {
            return ShapePoint{bow * std::sin(kPi * u) - 0.09F * R, -length / 2 + length * u};
        };
        const auto tangent = [&](const float u) {   // along the blade, downwards
            const float dx = bow * kPi * std::cos(kPi * u);
            const float n = std::hypot(dx, length);
            return ShapePoint{dx / n, length / n};
        };
        const auto half = [&](const float u) { return tipHalf + (midHalf - tipHalf) * std::sin(kPi * u); };
        const auto edge = [&](const float u, const float sign) {   // +1 the outer edge, -1 the inner
            const ShapePoint m = middle(u);
            const ShapePoint t = tangent(u);
            return place(m.x + sign * t.y * half(u), m.y - sign * t.x * half(u));
        };
        // A tip: the half circle round its centre, from one edge's normal round the end to the other. `from` -1 (the
        // top): from the inner edge, up over the end, to the outer; +1 (the bottom): from the outer, under, to the inner.
        const auto cap = [&](const float u, const float from) {
            const ShapePoint m = middle(u);
            const ShapePoint t = tangent(u);
            const ShapePoint n{t.y, -t.x};   // the outward normal
            for (int i = 0; i <= kCapSteps; ++i) {
                const float a = kPi * static_cast<float>(i) / kCapSteps;
                const float dx = from * (n.x * std::cos(a) + t.x * std::sin(a));
                const float dy = from * (n.y * std::cos(a) + t.y * std::sin(a));
                points_.push_back(place(m.x + dx * tipHalf, m.y + dy * tipHalf));
            }
        };
        points_.clear();
        cap(0, -1);   // the top tip: from the inner edge, over the end, to the outer one
        for (int i = 1; i < kSteps; ++i) points_.push_back(edge(static_cast<float>(i) / kSteps, 1));   // outer, down
        cap(1, 1);    // the bottom tip: from the outer edge, under the end, to the inner one
        for (int i = kSteps - 1; i > 0; --i) points_.push_back(edge(static_cast<float>(i) / kSteps, -1));   // inner, up
        window_.fillPolygon(points_, controlColour(target, pressed, style::kShadowEdge));
        const ShapePoint m = middle(numberAt);
        const ShapePoint number = place(m.x, m.y);
        paddleNumber[target == kLPaddle ? 0 : 1] = {number.x + side * 2, number.y};
    }

    drawFace(cx, cy, R);   // the spokes run under the rim

    drawRim(state, cx, cy, R);

    if (xbox()) {
        drawG920Buttons(cx, cy, R, pressed, hat);
    }

    // The red wheel buttons (none on the G920), with their labels outside the rim, level with them, placed as in
    // Logitech's front views. The G25: one a side on the side spoke, round in a black ring. The G27: three red bars a
    // side on the spoke's black strip near the rim, Wheel 2 above Wheel 1 and Wheel 3 below. Both a little bigger than
    // the real ones, for their numbers.
    struct WheelButton {
        std::size_t target;
        float side;
        float x;
        float y;
    };
    std::array<WheelButton, 6> buttons{};
    std::size_t count = 0;
    for (const float side : {-1.0F, 1.0F}) {
        const bool left = side < 0;
        if (xbox()) break;
        if (picture_ == Picture::G27) {
            buttons[count++] = {left ? kLWheel2 : kRWheel2, side, 0.61F, -0.09F};
            buttons[count++] = {left ? kLWheel : kRWheel, side, 0.61F, 0.04F};
            buttons[count++] = {left ? kLWheel3 : kRWheel3, side, 0.61F, 0.17F};
        } else {
            buttons[count++] = {left ? kLWheel : kRWheel, side, 0.53F, -0.01F};
        }
    }
    for (std::size_t i = 0; i < count; ++i) {
        const WheelButton& b = buttons[i];
        const ShapePoint p = at(b.side * b.x, b.y);
        const Colour colour = controlColour(b.target, pressed, style::kShadowRed, style::kShadowRedOff);
        if (picture_ == Picture::G27) {
            // Red bars, wider than tall (sized for the number), on the spoke's black strip.
            roundedRect(p.x - 0.09F * R, p.y - 0.05F * R, 0.18F * R, 0.10F * R, 3, colour);
        } else {
            // The G25's: round, in a black ring.
            window_.fillEllipse(p.x, p.y, 0.095F * R, 0.095F * R, style::kShadowBlack);
            window_.fillEllipse(p.x, p.y, 0.075F * R, 0.075F * R, colour);
        }
        numberOn(p.x, p.y, b.target, bit(pressed, b.target));
        const std::string name = cut(label(b.target), 12);
        if (b.side < 0) {
            textLeftOf(cx - R - 24, p.y - 4, name, labelColour(b.target, pressed));
        } else {
            window_.text(cx + R + 30, p.y - 4, name, labelColour(b.target, pressed));
        }
    }
    // The paddles' numbers (in front of the spokes; the G920's have nothing printed) and their labels, above the
    // buttons'.
    if (!xbox()) {
        numberOn(paddleNumber[0].x, paddleNumber[0].y, kLPaddle, bit(pressed, kLPaddle));
        numberOn(paddleNumber[1].x, paddleNumber[1].y, kRPaddle, bit(pressed, kRPaddle));
    }
    const float paddleLabelY = cy - R * 0.42F;   // level with the paddles' numbers
    textLeftOf(cx - R - 24, paddleLabelY, cut(label(kLPaddle), 12), labelColour(kLPaddle, pressed));
    window_.text(cx + R + 30, paddleLabelY, cut(label(kRPaddle), 12), labelColour(kRPaddle, pressed));
}

// The rim (leather), its stitching, the steering arc round it, the mark where the rim's top is now, and the steering
// line above it.
void ShadowView::drawRim(const WheelState& state, const float cx, const float cy, const float R) {
    window_.fillRing(cx, cy, R, R * 0.87F, style::kShadow);
    window_.fillRing(cx, cy, R * 0.935F + 0.5F, R * 0.935F - 0.5F, style::kShadowEdge);
    const float degrees = steeringDegrees(state);
    const float half = std::max(1.0F, mapper_.steering.targetRotationDeg * 0.5F);
    annularArc(cx, cy, R + 14, R + 8, -kSteeringTrackDeg, kSteeringTrackDeg, style::kPanel);
    // The arc and the mark go together: both at the same share of the track as the wheel is of its full lock, so the
    // mark ends where the arc does (full lock left: at the track's left end), never round the far side.
    const float turned = std::clamp(degrees / half, -1.0F, 1.0F) * kSteeringTrackDeg;
    annularArc(cx, cy, R + 14, R + 8, 0, turned, style::kActive);
    annularArc(cx, cy, R, R * 0.87F, turned - 4, turned + 4, style::kCaution);
    char line[48];
    std::snprintf(line, sizeof(line), "%s %+.0f deg", cut(axisLabel(PedalConfig{mapper_.steering.sourceAxis,
                                                                                mapper_.steering.sourceDevice},
                                                                    "Steering"),
                                                          12)
                                                          .c_str(),
                  static_cast<double>(degrees));
    window_.text(cx + 54, cy - R - 28, line, std::fabs(degrees) >= 0.5F ? style::kActive : style::kDim);
}

// The RGT (Thrustmaster's front view): light Down / Up tabs behind the spoke's top corners, the levers' tabs under
// the side spokes, the hub's silver ring, the D-pad left, four buttons right, three on the bottom spoke. Which
// physical button is which number is not documented: Button 3-6 on the four, 7 and 8 on the bottom spoke's upper
// pair; the rest show "?" (not reported, or not known yet).
void ShadowView::drawRgtWheel(const WheelState& state, const std::uint32_t pressed, const std::int8_t hat) {
    const float cx = kWheelX;
    const float cy = Y(kRgtWheelY);
    const float R = kRgtWheelR;
    const auto at = [&](const float x, const float y) { return ShapePoint{cx + x * R, cy + y * R}; };
    const float leftX = cx - R - 24;   // labels outside the rim, right-aligned on the left
    const float rightX = cx + R + 30;

    // Behind the spokes: the paddles' tabs (their lower part under the spoke) and the levers' (their top under it).
    struct Tab {
        std::size_t target;
        float side;
    };
    constexpr float kTabX = 0.60F;
    constexpr float kTabY = -0.33F;
    constexpr float kTabW = 0.36F;
    constexpr float kTabH = 0.22F;
    for (const Tab tab : {Tab{kRgtDown, -1.0F}, Tab{kRgtUp, 1.0F}}) {
        const ShapePoint c = at(tab.side * kTabX, kTabY);
        roundedRect(c.x - kTabW * R / 2, c.y - kTabH * R / 2, kTabW * R, kTabH * R, 6,
                    controlColour(tab.target, pressed, style::kShadowKey));
    }
    // The levers: lit from the bottom by their travel, as the pedals; steel when mapped, faint when not. With the
    // pedal set at Clutch ([tm_rgt]) the RGT does not report them: faint, whatever drives them.
    constexpr float kLeverX = 0.62F;
    constexpr float kLeverY = 0.32F;
    constexpr float kLeverW = 0.30F;
    constexpr float kLeverH = 0.18F;
    struct Lever {
        const PedalConfig* config;
        float value;
        const char* name;
        float side;
    };
    const std::array<Lever, 2> levers = {{{&mapper_.leftLever, state.leftLever, "Left lever", -1.0F},
                                          {&mapper_.rightLever, state.rightLever, "Right lever", 1.0F}}};
    const bool leversOff = rgtMode_ && rgtMode_->pedalSet == RgtPedalSet::Clutch;
    for (const Lever& lever : levers) {
        const ShapePoint c = at(lever.side * kLeverX, kLeverY);
        const float lx = c.x - kLeverW * R / 2;
        const float ly = c.y - kLeverH * R / 2;
        const bool used = !leversOff && lever.config->sourceAxis >= 0;
        const float v = used ? std::clamp(lever.value, 0.0F, 1.0F) : 0.0F;
        roundedRect(lx, ly, kLeverW * R, kLeverH * R, 7, used ? style::kSteel : style::kShadowOff);
        if (v > 0.0F) roundedRectBelow(lx, ly, kLeverW * R, kLeverH * R, 7, ly + kLeverH * R * (1.0F - v), style::kActive);
    }

    wheelShape(rgtSpokes(), cx, cy, R, style::kSteel);
    // The hub: a silver ring with six bolts round the black centre and its T.
    window_.fillEllipse(cx, cy, 0.27F * R, 0.27F * R, style::kShadowKey);
    window_.fillEllipse(cx, cy, 0.18F * R, 0.18F * R, style::kShadowBlack);
    for (int i = 0; i < 6; ++i) {
        const float a = (static_cast<float>(i) * 60.0F - 90.0F) * kPi / 180.0F;
        window_.fillEllipse(cx + std::cos(a) * 0.225F * R, cy + std::sin(a) * 0.225F * R, 3, 3, style::kShadowDeep);
    }
    textCentred(cx, cy - 4, "T", style::kShadowKey);

    drawRim(state, cx, cy, R);

    // The paddles' print on their visible part, their labels outside the rim.
    for (const Tab tab : {Tab{kRgtDown, -1.0F}, Tab{kRgtUp, 1.0F}}) {
        const ShapePoint c = at(tab.side * kTabX, kTabY - 0.03F);
        textCentred(c.x, c.y - 4, printed(tab.target), inkOn(tab.target, pressed, style::kDark));
        const std::string name = cut(label(tab.target), 12);
        if (tab.side < 0) {
            textLeftOf(leftX, c.y - 4, name, labelColour(tab.target, pressed));
        } else {
            window_.text(rightX, c.y - 4, name, labelColour(tab.target, pressed));
        }
    }
    // The levers' labels: what drives each (the rig's name, as the pedals'), "off: Clutch" when not reported; each
    // lever's percent on its visible part (the pedals' on their base), as the paddles' print on theirs.
    for (const Lever& lever : levers) {
        if (!leversOff) {
            const bool used = lever.config->sourceAxis >= 0;
            const float v = used ? std::clamp(lever.value, 0.0F, 1.0F) : 0.0F;
            char percent[8];
            std::snprintf(percent, sizeof(percent), "%.0f%%", static_cast<double>(v * 100.0F));
            const ShapePoint c = at(lever.side * kLeverX, kLeverY + 0.03F);
            textCentred(c.x, c.y - 4, percent, used ? style::kDark : style::kFaint);
        }
        const bool used = !leversOff && lever.config->sourceAxis >= 0;
        const std::string name = leversOff ? std::string("off: Clutch") : cut(axisLabel(*lever.config, lever.name), 12);
        const Colour colour = used && lever.value > 0.0F ? style::kActive : (used ? style::kText : style::kFaint);
        if (lever.side < 0) {
            textLeftOf(leftX, at(0, kLeverY).y - 4, name, colour);
        } else {
            window_.text(rightX, at(0, kLeverY).y - 4, name, colour);
        }
    }

    // The D-pad: a cross in a round black pad; "D-pad" beside it (its directions are the hat's, named in the list).
    const ShapePoint d = at(-0.53F, -0.04F);
    window_.fillEllipse(d.x, d.y, 0.12F * R + 1, 0.12F * R + 1, style::kShadowEdge);
    window_.fillEllipse(d.x, d.y, 0.12F * R, 0.12F * R, style::kShadowBlack);
    dpad(d.x, d.y, 0.068F * R, 0.035F * R, hat, style::kShadowControl);
    textLeftOf(leftX, d.y - 4, "D-pad", hat >= 0 && hat < 8 ? style::kActive : style::kDim);

    // The buttons: light round caps, the game's number on each; "?" where the number is not known.
    const auto button = [&](const ShapePoint p, const std::size_t target, const bool known) {
        window_.fillEllipse(p.x, p.y, 0.055F * R + 1, 0.055F * R + 1, style::kShadowEdge);
        if (!known) {
            window_.fillEllipse(p.x, p.y, 0.055F * R, 0.055F * R, style::kShadowOff);
            textCentred(p.x, p.y - 4, "?", style::kFaint);
            return;
        }
        window_.fillEllipse(p.x, p.y, 0.055F * R, 0.055F * R, controlColour(target, pressed, style::kShadowControl));
        numberOn(p.x, p.y, target, bit(pressed, target));
    };
    // The four on the right (top, left, right, bottom: Button 3, 4, 5, 6); their labels in a row beside.
    const ShapePoint f = at(0.50F, -0.04F);
    constexpr float kStep = 0.095F;
    const std::array<std::pair<float, float>, 4> four = {{{0, -kStep}, {-kStep, 0}, {kStep, 0}, {0, kStep}}};
    for (std::size_t i = 0; i < four.size(); ++i) {
        button({f.x + four[i].first * R, f.y + four[i].second * R}, 2 + i, true);
    }
    float x = rightX;
    for (std::size_t t = 2; t < 6; ++t) {
        const std::string name = cut(label(t), kRowChars);
        window_.text(x, f.y - 4, name, labelColour(t, pressed));
        x += static_cast<float>(name.size() + 1) * ui::kCharWidth;
    }
    // The bottom spoke's three: Button 7 and 8 the upper pair, labels outside the rim; the lower one the Force button:
    // "F" on it, lit while pressed; left, while running, whether the centring spring plays (it switches it), right,
    // what drives it.
    const ShapePoint b7 = at(-0.10F, 0.47F);
    const ShapePoint b8 = at(0.10F, 0.47F);
    button(b7, 6, true);
    button(b8, 7, true);
    textLeftOf(leftX, b7.y - 4, cut(label(6), 12), labelColour(6, pressed));
    window_.text(rightX, b8.y - 4, cut(label(7), 12), labelColour(7, pressed));
    const ShapePoint force = at(0, 0.58F);
    const Colour forceColour = controlColour(kRgtForceButton, pressed, style::kShadowControl);
    window_.fillEllipse(force.x, force.y, 0.055F * R + 1, 0.055F * R + 1, style::kShadowEdge);
    window_.fillEllipse(force.x, force.y, 0.055F * R, 0.055F * R, forceColour);
    textCentred(force.x, force.y - 4, "F", inkOn(kRgtForceButton, pressed, style::kText));
    if (springOn_) {
        textLeftOf(leftX, force.y - 4, *springOn_ ? "Force: on" : "Force: off",
                   *springOn_ ? style::kActive : style::kDim);
    }
    window_.text(rightX, force.y - 4, cut(label(kRgtForceButton), 12), labelColour(kRgtForceButton, pressed));
}

// The TMX (Thrustmaster's front view of the TMX, its TMX PRO manual's PC mapping for the numbers): the long paddles
// behind the side spokes, the black plate under the rim, the raised pods (Y X and A B over the hub's sides, two
// buttons each lower down, "LB" and "RB" printed under them), the D-pad left of the hub, View and Menu at the top of
// the bottom spoke, and the base's Xbox button where it shows through the wheel, lower right. The face the RGT's size
// in a slightly bigger rim (kTmxWheelR), so the curved paddles fit between them. The face buttons in their own colours,
// the game's number on each button.
void ShadowView::drawTmxWheel(const WheelState& state, const std::uint32_t pressed, const std::int8_t hat) {
    const float cx = kWheelX;
    const float cy = Y(kTmxWheelY);
    const float R = kTmxWheelR;   // the rim's
    const float F = kTmxFaceR;    // the face's: its places and sizes below are in these units
    const auto at = [&](const float x, const float y) { return ShapePoint{cx + x * F, cy + y * F}; };
    const float leftX = cx - R - 24;   // labels outside the rim, right-aligned on the left
    const float rightX = cx + R + 30;

    // The paddles: wide curved blades following the rim, between it and the pods with room either side, from above
    // the side spokes to below them (their middles behind the spokes): widest in the middle, narrowing to round tips,
    // as the real ones. Drawn first: the plate is in front of them.
    constexpr float kBladeMid = 0.765F;    // the blade's middle line, of the rim's radius (its inside is at 0.87)
    constexpr float kBladeHalf = 0.065F;   // half its width at the middle, at the tips
    constexpr float kBladeTip = 0.035F;
    constexpr float kBladeFrom = 42.0F;    // degrees from the top, clockwise on the right
    constexpr float kBladeTo = 124.0F;
    constexpr int kBladeSteps = 28;
    const auto halfAt = [&](const float u) { return kBladeTip + (kBladeHalf - kBladeTip) * std::sin(kPi * u); };
    const auto onBlade = [&](const float side, const float deg, const float radius) {
        const float a = deg * kPi / 180.0F;
        return ShapePoint{cx + side * std::sin(a) * radius * R, cy - std::cos(a) * radius * R};
    };
    for (const auto& [target, side] : {std::pair{kTmxLPaddle, -1.0F}, std::pair{kTmxRPaddle, 1.0F}}) {
        const Colour colour = controlColour(target, pressed, style::kShadowEdge);
        points_.clear();
        for (int i = 0; i <= kBladeSteps; ++i) {   // the outer edge, from the top tip down
            const float u = static_cast<float>(i) / kBladeSteps;
            points_.push_back(onBlade(side, kBladeFrom + (kBladeTo - kBladeFrom) * u, kBladeMid + halfAt(u)));
        }
        for (int i = kBladeSteps; i >= 0; --i) {   // the inner edge, back up
            const float u = static_cast<float>(i) / kBladeSteps;
            points_.push_back(onBlade(side, kBladeFrom + (kBladeTo - kBladeFrom) * u, kBladeMid - halfAt(u)));
        }
        window_.fillPolygon(points_, colour);
        for (const float deg : {kBladeFrom, kBladeTo}) {   // the round tips
            const ShapePoint tip = onBlade(side, deg, kBladeMid);
            window_.fillEllipse(tip.x, tip.y, kBladeTip * R, kBladeTip * R, colour);
        }
    }

    // The plate, under the rim all round; the pods on it, a shade darker.
    wheelShape(tmxPlate(), cx, cy, R, style::kSteel);
    const auto pod = [&](const float x0, const float y0, const float x1, const float y1) {
        const ShapePoint a = at(x0, y0);
        const ShapePoint b = at(x1, y1);
        roundedRect(std::min(a.x, b.x), a.y, std::fabs(b.x - a.x), b.y - a.y, 0.08F * F, style::kShadowConsole);
    };
    pod(-0.60F, -0.38F, -0.24F, -0.14F);   // Y X
    pod(0.24F, -0.38F, 0.60F, -0.14F);     // A B
    pod(-0.55F, 0.11F, -0.19F, 0.345F);     // the lower left pair, LB printed under it
    pod(0.19F, 0.11F, 0.55F, 0.345F);       // the lower right pair, RB

    // The hub: the glossy black cap with Thrustmaster's mark in a bright edge, six bolts round it.
    window_.fillEllipse(cx, cy, 0.15F * F + 1, 0.15F * F + 1, style::kShadowKey);
    window_.fillEllipse(cx, cy, 0.15F * F, 0.15F * F, style::kShadowBlack);
    for (int i = 0; i < 6; ++i) {
        const float a = (static_cast<float>(i) * 60.0F - 90.0F) * kPi / 180.0F;
        window_.fillEllipse(cx + std::cos(a) * 0.205F * F, cy + std::sin(a) * 0.205F * F, 3, 3, style::kShadowDeep);
    }
    textCentred(cx, cy - 4, "TM", style::kShadowKey);

    drawRim(state, cx, cy, R);

    // A round button with the game's number on it; `idle` its colour at rest, `ink` the number's.
    const auto button = [&](const ShapePoint p, const std::size_t target, const float r, const Colour idle,
                            const Colour ink) {
        const bool down = bit(pressed, target);
        const Colour colour = controlColour(target, pressed, idle);
        window_.fillEllipse(p.x, p.y, r + 1, r + 1, style::kShadowEdge);
        window_.fillEllipse(p.x, p.y, r, r, colour);
        const std::string n = number(target);
        window_.text(p.x - static_cast<float>(n.size()) * 4.0F, p.y - 4.0F, n,
                     down ? style::kDark : (driven(target) ? ink : style::kFaint));
    };
    // Labels in a row outside the rim, each in its own state's colour: right-aligned on the left, from rightX on the
    // right.
    const auto row = [&](const float y, const std::initializer_list<std::size_t> targets, const bool left) {
        std::string all;
        for (const std::size_t t : targets) all += (all.empty() ? "" : " ") + cut(label(t), kRowChars);
        float x = left ? leftX - static_cast<float>(all.size()) * ui::kCharWidth : rightX;
        for (const std::size_t t : targets) {
            const std::string name = cut(label(t), kRowChars);
            window_.text(x, y, name, labelColour(t, pressed));
            x += static_cast<float>(name.size() + 1) * ui::kCharWidth;
        }
    };
    const auto beside = [&](const float y, const std::size_t target, const bool left) {
        const std::string name = cut(label(target), 12);
        if (left) {
            textLeftOf(leftX, y, name, labelColour(target, pressed));
        } else {
            window_.text(rightX, y, name, labelColour(target, pressed));
        }
    };

    // The paddles' numbers on their upper parts (above the side spokes), their labels level with them.
    for (const auto& [target, side] : {std::pair{kTmxLPaddle, -1.0F}, std::pair{kTmxRPaddle, 1.0F}}) {
        const ShapePoint p = onBlade(side, 54.0F, kBladeMid);
        numberOn(p.x, p.y, target, bit(pressed, target));
        beside(p.y - 4, target, side < 0);
    }

    // Y X and A B: the colours of their caps, their letters printed over them, as on the real wheel.
    constexpr float kFaceR = 0.065F;
    struct Face {
        std::size_t target;
        float x;
        Colour cap;
    };
    const std::array<Face, 4> faces = {{{kTmxY, -0.50F, style::kLetterY},
                                        {kTmxX, -0.34F, style::kLetterX},
                                        {kTmxA, 0.34F, style::kLetterA},
                                        {kTmxB, 0.50F, style::kLetterB}}};
    constexpr float kFaceY = -0.22F;
    for (const Face& face : faces) {
        const ShapePoint p = at(face.x, kFaceY);
        button(p, face.target, kFaceR * F, face.cap, style::kDark);
        textCentred(p.x, at(0, -0.355F).y - 4, printed(face.target), style::kDim);
    }
    row(at(0, kFaceY).y - 4, {kTmxY, kTmxX}, true);
    row(at(0, kFaceY).y - 4, {kTmxA, kTmxB}, false);

    // The D-pad: a cross in a round black pad; "D-pad" beside it (its directions are the hat's, named in the list).
    const ShapePoint d = at(-0.30F, -0.01F);
    window_.fillEllipse(d.x, d.y, 0.095F * F + 1, 0.095F * F + 1, style::kShadowEdge);
    window_.fillEllipse(d.x, d.y, 0.095F * F, 0.095F * F, style::kShadowBlack);
    dpad(d.x, d.y, 0.055F * F, 0.028F * F, hat, style::kShadowControl);
    textLeftOf(leftX, d.y - 4, "D-pad", hat >= 0 && hat < 8 ? style::kActive : style::kDim);

    // The lower pods' pairs, outer and inner; "LB" and "RB" printed under them.
    constexpr float kPairY = 0.20F;
    const std::array<std::pair<std::size_t, float>, 4> pairs = {{{kTmxLeftOuter, -0.45F},
                                                                 {kTmxLeftInner, -0.29F},
                                                                 {kTmxRightInner, 0.29F},
                                                                 {kTmxRightOuter, 0.45F}}};
    for (const auto& [target, x] : pairs) button(at(x, kPairY), target, kFaceR * F, style::kShadowControl, style::kText);
    textCentred(at(-0.37F, 0).x, at(0, 0.305F).y - 4, "LB", style::kDim);
    textCentred(at(0.37F, 0).x, at(0, 0.305F).y - 4, "RB", style::kDim);
    row(at(0, kPairY).y - 4, {kTmxLeftOuter, kTmxLeftInner}, true);
    row(at(0, kPairY).y - 4, {kTmxRightInner, kTmxRightOuter}, false);

    // View and Menu, small, at the top of the bottom spoke; their labels outside the rim, below the pods'.
    constexpr float kSmallR = 0.055F;
    const ShapePoint view = at(-0.075F, 0.40F);
    const ShapePoint menu = at(0.075F, 0.40F);
    button(view, kTmxView, kSmallR * F, style::kShadowBlack, style::kText);
    button(menu, kTmxMenu, kSmallR * F, style::kShadowBlack, style::kText);
    beside(view.y - 4, kTmxView, true);
    beside(menu.y - 4, kTmxMenu, false);

    // The base's Xbox button, where it shows through the wheel (between the bottom spoke and the rim, lower right).
    const ShapePoint xboxButton = at(0.51F, 0.60F);
    button(xboxButton, kTmxXbox, kFaceR * F, style::kShadowKey, style::kDark);
    beside(xboxButton.y - 4, kTmxXbox, false);
}

// The RGT's sequential shifter on its base, the base's bottom level with the pedals': the knob leans to the side the
// game sees pressed (- away, + towards you, as printed on the base); the base's two buttons "?" (not reported).
void ShadowView::drawRgtShifter(const std::uint32_t pressed) {
    constexpr float kBaseX = kUnitX;
    constexpr float kBaseW = 190.0F;
    constexpr float kBaseH = 96.0F;
    const float bottom = Y(kPedalsY + kPedalsH);   // on the pedals' baseline
    const float top = bottom - kBaseH;
    const float sx = kBaseX + kBaseW / 2;
    polygon({{kBaseX, bottom}, {kBaseX + kBaseW, bottom}, {kBaseX + kBaseW - 12, top}, {kBaseX + 12, top}},
            style::kShadow);
    // The base's two buttons on its front, Button 11 and 12 (a real RGT does not report them), each with its number,
    // lit while pressed; each label under its button, inside the base.
    for (const auto& [dx, target] : {std::pair{-44.0F, kRgtBaseLeft}, std::pair{44.0F, kRgtBaseRight}}) {
        window_.fillEllipse(sx + dx, top + 30, 10, 10, style::kShadowEdge);
        window_.fillEllipse(sx + dx, top + 30, 9, 9, controlColour(target, pressed, style::kShadowControl));
        numberOn(sx + dx, top + 30, target, bit(pressed, target));
        textCentred(sx + dx, top + 48, cut(label(target), 11), labelColour(target, pressed));
    }
    textCentred(sx, bottom + 8, "Shifter", style::kDim);
    // The stick and its knob.
    const bool plus = bit(pressed, kRgtStickPlus);
    const bool minus = bit(pressed, kRgtStickMinus);
    const float lean = minus && !plus ? -10.0F : (plus && !minus ? 10.0F : 0.0F);
    const float knobY = top - 110 + lean;
    window_.fillEllipse(sx, top + 2, 20, 8, style::kShadowBlack);   // the boot
    window_.fill(sx - 5, knobY + 60, 10, top - knobY - 58, style::kShadowBlack);
    roundedRect(sx - 23, knobY - 1, 46, 78, 19, plus || minus ? style::kActive : style::kShadowEdge);
    roundedRect(sx - 22, knobY, 44, 76, 18, style::kShadowKey);
    // - and + as printed (- above): each a small cap with its print, lit while pressed; the label beside.
    struct Mark {
        std::size_t target;
        float y;
    };
    for (const Mark mark : {Mark{kRgtStickMinus, top - 82}, Mark{kRgtStickPlus, top - 46}}) {
        const float mx = sx + 40;
        const Colour colour = controlColour(mark.target, pressed, style::kShadowControl);
        window_.fillEllipse(mx, mark.y, 10, 10, colour);
        textCentred(mx, mark.y - 4, printed(mark.target), inkOn(mark.target, pressed));
        window_.text(mx + 16, mark.y - 4, cut(label(mark.target), 12), labelColour(mark.target, pressed));
    }
}

void ShadowView::drawPedals(const WheelState& state) {
    const float x = kPedalsX;
    const float y = Y(kPedalsY);
    constexpr float kW = 380;
    constexpr float kH = 230;
    // The base: a sloped plate.
    polygon({{x, y + kH}, {x + kW, y + kH}, {x + kW - 14, y + kH - 46}, {x + 14, y + kH - 46}}, style::kShadow);
    constexpr float kPedalW = 78;
    constexpr float kGap = (kW - 3 * kPedalW) / 4;
    struct Pedal {
        const PedalConfig* config;
        float value;
        const char* name;
    };
    const std::array<Pedal, 3> pedals = {{{&mapper_.clutch, state.clutch, "Clutch"},
                                          {&mapper_.brake, state.brake, "Brake"},
                                          {&mapper_.throttle, state.throttle, "Throttle"}}};
    const bool g920 = xbox();   // the G920's pedals (the G923's alike)
    for (std::size_t i = 0; i < pedals.size(); ++i) {
        const Pedal& pedal = pedals[i];
        float px = x + kGap + static_cast<float>(i) * (kPedalW + kGap);
        float pw = kPedalW;
        float top = y + 36;
        float faceH = kH - 92;
        if (g920 && i == 2) {   // the G920's throttle: taller and narrower
            px += 8;
            pw -= 16;
            top -= 12;
            faceH += 12;
        }
        const float v = std::clamp(pedal.value, 0.0F, 1.0F);
        const bool used = pedal.config->sourceAxis >= 0;
        const float litFrom = top + faceH - faceH * v;
        window_.fill(px + pw / 2 - 6, top + faceH - 6, 12, 40, style::kShadowEdge);   // the arm
        if (g920) {
            // Squarer faces with short ribs across them (green where it is lit).
            roundedRect(px, top, pw, faceH, 10, used ? style::kSteel : style::kShadowOff);
            if (v > 0.0F) roundedRectBelow(px, top, pw, faceH, 10, litFrom, style::kActive);
            for (int r = 0; r < 7; ++r) {
                const float ry = top + 14 + static_cast<float>(r) * (faceH - 24) / 6;
                window_.fill(px + 12, ry, pw - 24, 3, v > 0.0F && ry > litFrom ? style::kActiveDeep : style::kShadowDeep);
            }
        } else {
            roundedRect(px, top, pw, faceH, 30, used ? style::kSteel : style::kShadowOff);   // the round-topped face
            if (v > 0.0F) roundedRectBelow(px, top, pw, faceH, 30, litFrom, style::kActive);
            // The face's rows of holes (green where it is lit).
            for (int r = 0; r < 5; ++r) {
                for (int c = 0; c < 3; ++c) {
                    const float hx = px + 20 + static_cast<float>(c) * 19;
                    const float hy = top + 26 + static_cast<float>(r) * 19;
                    window_.fillEllipse(hx, hy, 3.2F, 3.2F,
                                        v > 0.0F && hy > litFrom ? style::kActiveDeep : style::kShadowDeep);
                }
            }
        }
        const Colour colour = v > 0.0F ? style::kActive : (used ? style::kText : style::kFaint);
        textCentred(px + pw / 2, top - 18, cut(axisLabel(*pedal.config, pedal.name), 12), colour);
        char percent[8];
        std::snprintf(percent, sizeof(percent), "%.0f%%", static_cast<double>(v * 100.0F));
        textCentred(px + pw / 2, y + kH - 28, percent, v > 0.0F ? style::kActive : style::kDim);
    }
}

void ShadowView::drawShifter(const std::uint32_t pressed, const std::int8_t hat) {
    const float x = kShifterX;
    const float y = Y(kShifterY);
    roundedRect(x - 1, y - 1, kShifterW + 2, kShifterH + 2, 19, style::kShadowEdge);
    roundedRect(x, y, kShifterW, kShifterH, 18, style::kShadow);
    // The button panel on the left: the black diamond on top, the D-pad, the red row along the bottom.
    roundedRect(x + 10, y + 10, 280, kShifterH - 20, 10, style::kShadowPanel);
    const float mid = x + 150;
    constexpr float kStep = 64;   // the red row's spacing

    const float dcx = mid;
    const float dcy = y + 66;
    const std::array<std::pair<float, float>, 4> diamond = {{{0, -24}, {-26, 0}, {0, 24}, {26, 0}}};   // top, left, bottom, right
    for (std::size_t i = 0; i < diamond.size(); ++i) {
        const std::size_t target = kBlkTop + i;
        const auto [ox, oy] = diamond[i];
        window_.fillEllipse(dcx + ox, dcy + oy, 12, 12, style::kShadowEdge);
        window_.fillEllipse(dcx + ox, dcy + oy, 11, 11, controlColour(target, pressed, style::kShadowBlack));
        numberOn(dcx + ox, dcy + oy, target, bit(pressed, target));
        const std::string name = cut(label(target), 12);
        if (oy != 0) {   // top, bottom: to its right
            window_.text(dcx + ox + 16, dcy + oy - 4, name, labelColour(target, pressed));
        } else if (ox > 0) {
            window_.text(dcx + ox + 16, dcy + oy - 4, name, labelColour(target, pressed));
        } else {
            textLeftOf(dcx + ox - 16, dcy + oy - 4, name, labelColour(target, pressed));
        }
    }

    // The D-pad (the G25's hat), each direction's label by its arm.
    const float dx = mid;
    const float dy = y + 158;
    constexpr float kArm = 17;
    constexpr float kHalf = 8;
    dpad(dx, dy, kArm, kHalf, hat, style::kShadowControl);
    const bool up = hat == 7 || hat == 0 || hat == 1;
    const bool right = hat >= 1 && hat <= 3;
    const bool down = hat >= 3 && hat <= 5;
    const bool left = hat >= 5 && hat <= 7;
    const auto hatColour = [](const bool on) { return on ? style::kActive : style::kDim; };
    window_.text(dx + 30, dy - kHalf - kArm, cut(hatLabel(0), 12), hatColour(up));
    window_.text(dx + 30, dy - 4, cut(hatLabel(1), 12), hatColour(right));
    window_.text(dx + 30, dy + kArm, cut(hatLabel(2), 12), hatColour(down));
    textLeftOf(dx - 30, dy - 4, cut(hatLabel(3), 12), hatColour(left));

    // The red row: each label right under its button (cut to the spacing).
    const float ry = y + 214;
    for (std::size_t k = 0; k < 4; ++k) {
        const std::size_t target = kRed1 + k;
        const float bx = mid + (static_cast<float>(k) - 1.5F) * kStep;
        window_.fillEllipse(bx, ry, 13, 13, controlColour(target, pressed, style::kShadowRed, style::kShadowRedOff));
        numberOn(bx, ry, target, bit(pressed, target));
        textCentred(bx, ry + 18, cut(label(target), 7), labelColour(target, pressed));
    }

    // The gate: in the round boot (six bolts) on the right, the TH8A's boot and gate: small dots, each gear's print
    // (1.., R) by its slot inside the boot, the rig's label for a mapped gear just outside the boot (above the top row,
    // below the bottom one); the knob in the gear the game sees engaged. The game's numbers are in the list.
    const float bcx = x + 395;   // between the button panel (its right edge at x + 290) and the box's
    const float bcy = y + 131;
    constexpr float kBoot = 62;
    window_.fillEllipse(bcx, bcy, kBoot + 1, kBoot + 1, style::kShadowEdge);
    window_.fillEllipse(bcx, bcy, kBoot, kBoot, style::kShadowPanel);
    for (int i = 0; i < 6; ++i) {
        const float a = static_cast<float>(i) * kPi / 3;
        window_.fillEllipse(bcx + std::cos(a) * (kBoot - 6), bcy + std::sin(a) * (kBoot - 6), 2, 2, style::kShadowDeep);
    }
    const std::array<float, 4> cols = {bcx - 36, bcx - 12, bcx + 12, bcx + 36};
    const float gateTop = bcy - 21;
    const float gateBottom = bcy + 21;
    const std::optional<SequentialButtons> seq = profile_.sequentialButtons();
    if (picture_ == Picture::G25 && seq) {
        // The G25's dial (push the knob down and turn it): its Sequential light, lit in sequential; the rig's label
        // of Mode switch beside it. Not an input the game sees.
        const bool on = sequential_;
        const std::size_t mode = seq->modeSwitch;
        window_.fillEllipse(x + 326, y + 30, 11, 11, bit(pressed, mode) ? style::kActive : style::kShadowEdge);
        window_.fillEllipse(x + 326, y + 30, 10, 10, on ? style::kCaution : style::kShadowDeep);
        textCentred(x + 326, y + 46, on ? "SEQ" : "H", on ? style::kCaution : style::kFaint);
        const std::string rig = sourceLabel(mapper_.buttonDevice[mode], mapper_.buttonMap[mode], false);
        if (!rig.empty()) window_.text(x + 342, y + 26, cut(rig, 10), labelColour(mode, pressed));
    }
    if (picture_ == Picture::G25 && seq && sequential_) {
        // Sequential: a +/- slot over the boot, Gear 1 (+, pushed) on top and Gear 2 (-, pulled) below, each with its
        // game number; the rig's labels of Shifter + and Shifter - outside the boot, as the gates' are.
        window_.fill(bcx - 4, gateTop - 3, 8, gateBottom - gateTop + 6, style::kShadowDeep);
        const std::array<std::pair<std::size_t, std::size_t>, 2> ends = {{{kGear1, seq->shiftUp},
                                                                          {kGear1 + 1, seq->shiftDown}}};
        for (std::size_t i = 0; i < ends.size(); ++i) {
            const auto [target, source] = ends[i];
            const float sy = i == 0 ? gateTop : gateBottom;
            window_.fillEllipse(bcx, sy, 11, 11, controlColour(target, pressed, style::kShadowControl));
            numberOn(bcx, sy, target, bit(pressed, target));
            textLeftOf(bcx - 16, sy - 4, i == 0 ? "+" : "-", bit(pressed, target) ? style::kActive : style::kDim);
            const std::string rig = sourceLabel(mapper_.buttonDevice[source], mapper_.buttonMap[source], false);
            if (!rig.empty()) {
                textCentred(bcx, i == 0 ? bcy - kBoot - 13 : bcy + kBoot + 6, gateLabel(rig),
                            labelColour(source, pressed));
            }
        }
        textCentred(x + kShifterW / 2, y + kShifterH + 8, "G25 Shifter", style::kDim);
        return;
    }
    window_.fill(cols[0] - 3, bcy - 3, cols[3] - cols[0] + 6, 6, style::kShadowDeep);
    for (std::size_t i = 0; i < cols.size(); ++i) {
        const float from = i == 3 ? bcy : gateTop;   // reverse: down only, right of 6
        window_.fill(cols[i] - 3, from - 3, 6, gateBottom - from + 6, style::kShadowDeep);
    }
    // Gears 1, 3, 5 up; 2, 4, 6 down; R down at the right.
    const std::array<ShapePoint, 7> slots = {{{cols[0], gateTop}, {cols[0], gateBottom}, {cols[1], gateTop},
                                              {cols[1], gateBottom}, {cols[2], gateTop}, {cols[2], gateBottom},
                                              {cols[3], gateBottom}}};
    std::optional<std::size_t> engaged;
    for (std::size_t g = 0; g < slots.size(); ++g) {
        const std::size_t target = kGear1 + g;
        const ShapePoint slot = slots[g];
        const bool up = slot.y < bcy;
        if (bit(pressed, target) && !engaged) engaged = g;
        window_.fillEllipse(slot.x, slot.y, 5, 5, controlColour(target, pressed, style::kShadowControl));
        const Colour ink = bit(pressed, target) ? style::kActive : labelColour(target, pressed);
        textCentred(slot.x, up ? gateTop - 21 : gateBottom + 14, gearPrint(g, g + 1 == slots.size()), ink);
        const std::string rig = sourceLabel(mapper_.buttonDevice[target], mapper_.buttonMap[target], false);
        if (!rig.empty()) {
            textCentred(slot.x, up ? bcy - kBoot - 13 : bcy + kBoot + 6, gateLabel(rig), labelColour(target, pressed));
        }
    }
    const ShapePoint knob = engaged ? slots[*engaged] : ShapePoint{(cols[1] + cols[2]) / 2, bcy};
    window_.fillEllipse(knob.x, knob.y, 11, 11, engaged ? style::kActive : style::kShadowEdge);
    window_.fillEllipse(knob.x, knob.y, 9, 9, style::kShadowKnob);
    if (engaged) {
        textCentred(knob.x, knob.y - 4, gearPrint(*engaged, *engaged + 1 == slots.size()), style::kActive);
    } else {
        window_.fillEllipse(knob.x - 3, knob.y - 4, 4, 4, style::kShadowKnobTop);
    }
    // The G25's H / sequential knob without a sequential mode (drawn above with one): dim. The G27 has none.
    if (picture_ == Picture::G25 && !seq) {
        window_.fillEllipse(x + 326, y + 30, 11, 11, style::kShadowEdge);
        window_.fillEllipse(x + 326, y + 30, 10, 10, style::kShadowDeep);
        window_.text(x + 322, y + 46, "H", style::kFaint);
    }
    textCentred(x + kShifterW / 2, y + kShifterH + 8, picture_ == Picture::G25 ? "G25 Shifter" : "G27 Shifter",
                style::kDim);
}

// --- the G920 -------------------------------------------------------------------------------------------------------

void ShadowView::drawFace(const float cx, const float cy, const float r) {
    if (xbox()) {
        drawG920Face(cx, cy, r);
        return;
    }
    if (picture_ == Picture::G27) {
        // Logitech's front view: the brushed spokes; a black strip at each side spoke's end for the three red
        // buttons; the hub a black disc ringed by six bolts; the ten rev lights above it (the game's output: never
        // lit here).
        wheelShape(g27Spokes(), cx, cy, r, style::kAluminium);
        for (const float side : {-1.0F, 1.0F}) {
            roundedRect(cx + side * 0.61F * r - 0.12F * r, cy - 0.17F * r, 0.24F * r, 0.42F * r, 5, style::kShadowBlack);
        }
        const float hubY = cy + 0.02F * r;
        window_.fillEllipse(cx, hubY, 0.27F * r + 1, 0.27F * r + 1, style::kShadowEdge);
        window_.fillEllipse(cx, hubY, 0.27F * r, 0.27F * r, style::kShadowBlack);
        for (int i = 0; i < 6; ++i) {   // silver bolts round the black hub
            const float a = (90.0F + static_cast<float>(i) * 60.0F) * kPi / 180.0F;
            window_.fillEllipse(cx + std::cos(a) * 0.20F * r, hubY - std::sin(a) * 0.20F * r, 0.03F * r, 0.03F * r,
                                style::kShadowKnobTop);
        }
        roundedRect(cx - 0.22F * r, cy - 0.29F * r, 0.44F * r, 0.08F * r, 3, style::kShadowBlack);
        for (int i = 0; i < 10; ++i) {
            const float lx = -0.18F + static_cast<float>(i) * 0.04F;
            window_.fillEllipse(cx + lx * r, cy - 0.25F * r, 0.014F * r, 0.014F * r, style::kShadowEdge);
        }
        return;
    }
    // The G25 (Logitech's front view): one brushed plate, no holes; the hub a grey disc with six black bolts round
    // the black centre cap, a little above the wheel's centre.
    wheelShape(g25Spokes(), cx, cy, r, style::kAluminium);
    const float hubY = cy - 0.06F * r;
    window_.fillEllipse(cx, hubY, 0.26F * r + 1, 0.26F * r + 1, style::kShadowEdge);
    window_.fillEllipse(cx, hubY, 0.26F * r, 0.26F * r, style::kShadowControl);
    for (int i = 0; i < 6; ++i) {
        const float a = (90.0F + static_cast<float>(i) * 60.0F) * kPi / 180.0F;
        window_.fillEllipse(cx + std::cos(a) * 0.19F * r, hubY - std::sin(a) * 0.19F * r, 0.035F * r, 0.035F * r,
                            style::kShadowBlack);
    }
    window_.fillEllipse(cx, hubY, 0.10F * r, 0.10F * r, style::kShadowBlack);
}

void ShadowView::drawG920Face(const float cx, const float cy, const float r) {
    // As the real one (Logitech's front view): the brushed plate and bottom spoke, the black wings over the plate's
    // top, and the hub over both: a dark ring of six bolts round the glossy cap with the G. No rev lights: the G920
    // has none. Everything runs under the rim.
    // The G923's (Logitech's Xbox front view): the same body, its plate dark brushed, ten rev lights over the hub.
    const bool g923 = picture_ == Picture::G923;
    wheelShape(g920Plate(), cx, cy, r, g923 ? style::kSteel : style::kAluminium);
    wheelShape(g920Wings(), cx, cy, r, style::kShadowConsole);
    if (g923) {
        for (int i = 0; i < 10; ++i) {   // the game's output: never lit here
            const float a = (-27.0F + static_cast<float>(i) * 6.0F) * kPi / 180.0F;
            window_.fillEllipse(cx + std::sin(a) * 0.355F * kFace * r, cy + (0.04F - 0.355F * std::cos(a)) * kFace * r,
                                0.017F * r, 0.017F * r, style::kShadowEdge);
        }
    }
    const float hubY = cy + 0.04F * kFace * r;
    window_.fillEllipse(cx, hubY, 0.30F * kFace * r + 1, 0.30F * kFace * r + 1, style::kShadowEdge);
    window_.fillEllipse(cx, hubY, 0.30F * kFace * r, 0.30F * kFace * r, style::kShadowDeep);
    for (int i = 0; i < 6; ++i) {
        const float a = (90.0F + static_cast<float>(i) * 60.0F) * kPi / 180.0F;
        window_.fillEllipse(cx + std::cos(a) * 0.245F * kFace * r, hubY - std::sin(a) * 0.245F * kFace * r,
                            0.024F * r, 0.024F * r, style::kShadowEdge);
    }
    window_.fillEllipse(cx, hubY, 0.185F * kFace * r + 1, 0.185F * kFace * r + 1, style::kShadowEdge);
    window_.fillEllipse(cx, hubY, 0.185F * kFace * r, 0.185F * kFace * r, style::kShadowKnob);
    window_.text(cx - 4, hubY - 4, "G", style::kFaint);
}

void ShadowView::drawG920Buttons(const float cx, const float cy, const float r, const std::uint32_t pressed,
                                 const std::int8_t hat) {
    // Places as on the real wheel (sized down with the face, kFace); sizes kept for their print.
    const auto at = [&](const float x, const float y) { return ShapePoint{cx + x * kFace * r, cy + y * kFace * r}; };
    const float leftX = cx - r - 24;    // labels outside the rim, right-aligned on the left
    const float rightX = cx + r + 30;

    // The D-pad on the left wing: a slim cross in a round dark bezel; "D-pad" beside it (its directions are the
    // hat's, named in the list).
    const ShapePoint d = at(-0.48F, -0.22F);
    window_.fillEllipse(d.x, d.y, 0.12F * r + 1, 0.12F * r + 1, style::kShadowEdge);
    window_.fillEllipse(d.x, d.y, 0.12F * r, 0.12F * r, style::kShadowBlack);
    dpad(d.x, d.y, 0.068F * r, 0.032F * r, hat, style::kShadowControl);
    textLeftOf(leftX, d.y - 4, "D-pad", hat >= 0 && hat < 8 ? style::kActive : style::kDim);

    // A B X Y on the right wing: black buttons, their letters in Xbox's colours; their labels in a row beside.
    struct Face {
        std::size_t target;
        float x;
        float y;
        Colour letter;
    };
    const ShapePoint f = at(0.48F, -0.22F);
    const std::array<Face, 4> faces = {{{3, 0, -0.10F, style::kLetterY}, {2, -0.10F, 0, style::kLetterX},
                                        {1, 0.10F, 0, style::kLetterB}, {0, 0, 0.10F, style::kLetterA}}};
    for (const Face& face : faces) {
        const float x = f.x + face.x * r;
        const float y = f.y + face.y * r;
        const Colour colour = controlColour(face.target, pressed, style::kShadowBlack);
        window_.fillEllipse(x, y, 0.05F * r + 1, 0.05F * r + 1, style::kShadowEdge);
        window_.fillEllipse(x, y, 0.05F * r, 0.05F * r, colour);
        printedOn(x, y, face.target, inkOn(face.target, pressed, face.letter), colour);
    }
    float x = rightX;
    for (std::size_t t = 0; t < 4; ++t) {   // A B X Y
        const std::string name = cut(label(t), kRowChars);
        window_.text(x, f.y - 4, name, labelColour(t, pressed));
        x += static_cast<float>(name.size() + 1) * ui::kCharWidth;
    }

    // View and Menu beside the hub, LSB and RSB lower out on the plate: light keycaps with dark print, the top
    // corner nearer the hub cut off, as the real ones.
    struct Key {
        std::size_t target;
        float x;
        float y;
        float w;
        float h;
    };
    const bool g923 = picture_ == Picture::G923;   // black keys with light print, LSB / RSB further out
    const float keyY = g923 ? 0.09F : 0.07F;
    const float stickX = g923 ? 0.70F : 0.58F;
    const float stickY = g923 ? 0.19F : 0.24F;
    const std::array<Key, 4> keys = {{{kView, -0.44F, keyY, 0.115F, 0.12F}, {kMenu, 0.44F, keyY, 0.115F, 0.12F},
                                      {kLsb, -stickX, stickY, 0.25F, 0.11F}, {kRsb, stickX, stickY, 0.25F, 0.11F}}};
    for (const Key& key : keys) {
        const ShapePoint c = at(key.x, key.y);
        const float x0 = c.x - key.w * r / 2;
        const float x1 = c.x + key.w * r / 2;
        const float y0 = c.y - key.h * r / 2;
        const float y1 = c.y + key.h * r / 2;
        const float cutBy = key.h * r * 0.45F;
        std::array<ShapePoint, 5> corners{};
        if (key.x < 0) {   // left of the hub: its top right corner cut
            corners = {{{x0, y0}, {x1 - cutBy, y0}, {x1, y0 + cutBy}, {x1, y1}, {x0, y1}}};
        } else {
            corners = {{{x0 + cutBy, y0}, {x1, y0}, {x1, y1}, {x0, y1}, {x0, y0 + cutBy}}};
        }
        points_.clear();   // the corners rounded a little: each side's ends cut at a fifth
        for (std::size_t i = 0; i < corners.size(); ++i) {
            const ShapePoint a = corners[i];
            const ShapePoint b = corners[(i + 1) % corners.size()];
            points_.push_back({0.8F * a.x + 0.2F * b.x, 0.8F * a.y + 0.2F * b.y});
            points_.push_back({0.2F * a.x + 0.8F * b.x, 0.2F * a.y + 0.8F * b.y});
        }
        const Colour colour = controlColour(key.target, pressed, g923 ? style::kShadowBlack : style::kShadowKey);
        window_.fillPolygon(points_, colour);
        printedOn(c.x, c.y, key.target,
                  g923 ? inkOn(key.target, pressed)
                       : (driven(key.target) || bit(pressed, key.target) ? style::kDark : style::kFaint),
                  colour);
        const std::string name = cut(label(key.target), 12);
        if (key.x < 0) {
            textLeftOf(leftX, c.y - 4, name, labelColour(key.target, pressed));
        } else {
            window_.text(rightX, c.y - 4, name, labelColour(key.target, pressed));
        }
    }

    // The Xbox button on the bottom spoke, its little light above it; its label under it.
    const ShapePoint xb = at(0, 0.57F);
    window_.fillEllipse(xb.x, xb.y - 0.10F * r, 1.2F, 1.2F, style::kShadowLamp);
    const Colour colour = controlColour(kXbox, pressed, style::kShadowBlack);
    window_.fillEllipse(xb.x, xb.y, 0.065F * r + 1, 0.065F * r + 1, style::kShadowEdge);
    window_.fillEllipse(xb.x, xb.y, 0.065F * r, 0.065F * r, colour);
    printedOn(xb.x, xb.y, kXbox, inkOn(kXbox, pressed), colour);
    textCentred(xb.x, xb.y + 0.09F * r, cut(label(kXbox), 12), labelColour(kXbox, pressed));

    if (g923) drawG923Extras(at, r, leftX, rightX, pressed);
}

void ShadowView::drawG923Extras(const std::function<ShapePoint(float, float)>& at, const float r, const float leftX,
                                const float rightX, const std::uint32_t pressed) {
    const float cy = at(0, 0).y;
    // The Plus / Minus rocker, low on the left: a round button split across, + on top, - below, in a black housing;
    // the same size as the dial and level with it.
    constexpr float kLowY = 0.42F;
    constexpr float kHousing = 0.15F;
    const ShapePoint pm = at(-0.33F, kLowY);
    const float pmR = 0.10F * r;
    window_.fillEllipse(pm.x, pm.y, kHousing * r, kHousing * r, style::kShadowBlack);
    window_.fillEllipse(pm.x, pm.y, pmR + 1, pmR + 1, style::kShadowEdge);
    for (const auto& [target, sign] : {std::pair{kPlus, -1.0F}, std::pair{kMinus, 1.0F}}) {
        points_.clear();   // the half disc: the top half for Plus, the bottom for Minus
        for (int i = 0; i <= 16; ++i) {
            const float a = kPi * static_cast<float>(i) / 16;
            points_.push_back({pm.x + std::cos(a) * pmR, pm.y + sign * (std::sin(a) * pmR)});
        }
        const Colour colour = controlColour(target, pressed, style::kShadowKnob);
        window_.fillPolygon(points_, colour);
        textCentred(pm.x, pm.y + sign * 0.05F * r - 4, printed(target), inkOn(target, pressed));
    }
    window_.fill(pm.x - pmR, pm.y - 0.75F, pmR * 2, 1.5F, style::kShadowBlack);   // the split
    textLeftOf(leftX, cy + 0.30F * r - 4, cut(label(kPlus), 12), labelColour(kPlus, pressed));
    textLeftOf(leftX, cy + 0.41F * r - 4, cut(label(kMinus), 12), labelColour(kMinus, pressed));

    // The dial, low on the right: a toothed ring (its left half lights for Dial Left, its right half for Dial Right)
    // round the Enter button.
    const ShapePoint dl = at(0.33F, kLowY);
    window_.fillEllipse(dl.x, dl.y, kHousing * r, kHousing * r, style::kShadowBlack);
    for (int i = 0; i < 14; ++i) {
        const float a = (static_cast<float>(i) + 0.5F) * 2 * kPi / 14;
        const std::size_t target = std::sin(a) < 0 ? kDialLeft : kDialRight;
        window_.fillEllipse(dl.x + std::sin(a) * 0.123F * r, dl.y - std::cos(a) * 0.123F * r, 0.025F * r, 0.025F * r,
                            controlColour(target, pressed, style::kShadowControl));
    }
    window_.fillEllipse(dl.x, dl.y, 0.10F * r + 1, 0.10F * r + 1, style::kShadowEdge);
    window_.fillEllipse(dl.x, dl.y, 0.10F * r, 0.10F * r, style::kShadowBlack);
    const Colour enter = controlColour(kDialEnter, pressed, style::kShadowKnob);
    window_.fillEllipse(dl.x, dl.y, 0.075F * r, 0.075F * r, enter);
    const Colour ink = inkOn(kDialEnter, pressed);   // the Enter arrow: down the right, back to the left
    window_.fill(dl.x + 2, dl.y - 4, 1.6F, 5, ink);
    window_.fill(dl.x - 3, dl.y + 0.4F, 6.6F, 1.6F, ink);
    polygon({{dl.x - 5, dl.y + 1.2F}, {dl.x - 2, dl.y - 1.6F}, {dl.x - 2, dl.y + 4}}, ink);
    window_.text(rightX, cy + 0.30F * r - 4, cut(label(kDialEnter), 12), labelColour(kDialEnter, pressed));
    window_.text(rightX, cy + 0.41F * r - 4, cut(label(kDialRight), 12), labelColour(kDialRight, pressed));
    window_.text(rightX, cy + 0.52F * r - 4, cut(label(kDialLeft), 12), labelColour(kDialLeft, pressed));
}

void ShadowView::drawDrivingForceShifter(const std::uint32_t pressed) {
    // The Driving Force Shifter: a box on the pedals' baseline, the stick in a round boot, no buttons: the TH8A's size
    // and gate: small dots, each gear's print (1.., R) by its slot inside the boot, the rig's label for a mapped gear just
    // outside the boot (above the top row, below the bottom one); only its name under it.
    const float x = kDfsX;
    const float y = Y(kDfsY);
    roundedRect(x - 1, y - 1, kDfsW + 2, kDfsH + 2, 23, style::kShadowEdge);
    roundedRect(x, y, kDfsW, kDfsH, 22, style::kShadow);
    const float bcx = x + kDfsW / 2;
    const float bcy = y + kDfsH / 2;
    constexpr float kBoot = 62;   // the TH8A's boot and gate
    window_.fillEllipse(bcx, bcy, kBoot + 1, kBoot + 1, style::kShadowEdge);
    window_.fillEllipse(bcx, bcy, kBoot, kBoot, style::kShadowPanel);
    const std::array<float, 4> cols = {bcx - 36, bcx - 12, bcx + 12, bcx + 36};
    const float gateTop = bcy - 21;
    const float gateBottom = bcy + 21;
    window_.fill(cols[0] - 3, bcy - 3, cols[3] - cols[0] + 6, 6, style::kShadowDeep);
    for (std::size_t i = 0; i < cols.size(); ++i) {
        const float from = i == 3 ? bcy : gateTop;   // reverse: down only, right of 6
        window_.fill(cols[i] - 3, from - 3, 6, gateBottom - from + 6, style::kShadowDeep);
    }
    // Gears 1, 3, 5 up; 2, 4, 6 down; R down at the right.
    const std::array<ShapePoint, 7> slots = {{{cols[0], gateTop}, {cols[0], gateBottom}, {cols[1], gateTop},
                                              {cols[1], gateBottom}, {cols[2], gateTop}, {cols[2], gateBottom},
                                              {cols[3], gateBottom}}};
    std::optional<std::size_t> engaged;
    for (std::size_t g = 0; g < slots.size(); ++g) {
        const std::size_t target = slotTarget(g);
        const ShapePoint slot = slots[g];
        const bool up = slot.y < bcy;
        if (bit(pressed, target) && !engaged) engaged = g;
        window_.fillEllipse(slot.x, slot.y, 5, 5, controlColour(target, pressed, style::kShadowControl));
        const Colour ink = bit(pressed, target) ? style::kActive : labelColour(target, pressed);
        textCentred(slot.x, up ? gateTop - 21 : gateBottom + 14, printed(target), ink);   // in the boot
        const std::string rig = sourceLabel(mapper_.buttonDevice[target], mapper_.buttonMap[target], false);
        if (!rig.empty()) {
            textCentred(slot.x, up ? bcy - kBoot - 13 : bcy + kBoot + 6, gateLabel(rig), labelColour(target, pressed));
        }
    }
    const ShapePoint knob = engaged ? slots[*engaged] : ShapePoint{(cols[1] + cols[2]) / 2, bcy};
    window_.fillEllipse(knob.x, knob.y, 11, 11, engaged ? style::kActive : style::kShadowEdge);
    window_.fillEllipse(knob.x, knob.y, 9, 9, style::kShadowKnob);
    if (engaged) {
        textCentred(knob.x, knob.y - 4, printed(slotTarget(*engaged)), style::kActive);   // the engaged gear on the knob
    } else {
        window_.fillEllipse(knob.x - 3, knob.y - 4, 4, 4, style::kShadowKnobTop);
    }
    textCentred(bcx, y + kDfsH + 8, "Driving Force Shifter", style::kDim);
}

// --- the TMX's accessories ------------------------------------------------------------------------------------------

void ShadowView::drawTh8a(const std::uint32_t pressed) {
    // The TH8A: a box on the pedals' baseline; the stick's round boot holds the 7+1 gate (1 3 5 7 up; 2 4 6 R down: R
    // below 7) and each gear's number by its slot; the rig's label for a mapped gear just outside the boot (above the
    // top row, below the bottom one); its - and + (the sequential plate's) right of the boot, their labels beside them;
    // its name under it.
    const float x = kTh8aX;
    const float y = Y(kPedalsY + kPedalsH - kTh8aH);
    roundedRect(x - 1, y - 1, kTh8aW + 2, kTh8aH + 2, 17, style::kShadowEdge);
    roundedRect(x, y, kTh8aW, kTh8aH, 16, style::kShadow);
    const float bcx = x + 78;
    const float bcy = y + kTh8aH / 2;
    constexpr float kBoot = 62;
    window_.fillEllipse(bcx, bcy, kBoot + 1, kBoot + 1, style::kShadowEdge);
    window_.fillEllipse(bcx, bcy, kBoot, kBoot, style::kShadowPanel);
    const std::array<float, 4> cols = {bcx - 36, bcx - 12, bcx + 12, bcx + 36};
    const float gateTop = bcy - 21;
    const float gateBottom = bcy + 21;
    window_.fill(cols[0] - 3, bcy - 3, cols[3] - cols[0] + 6, 6, style::kShadowDeep);
    for (const float col : cols) window_.fill(col - 3, gateTop - 3, 6, gateBottom - gateTop + 6, style::kShadowDeep);
    // Gears 1..7 and R (the TMX's target buttons kTmxTh8aFirst..+7): a dot at each slot's end, lit while pressed.
    std::array<ShapePoint, kGearCount> slots{};
    for (std::size_t g = 0; g < kGearCount; ++g) {
        slots[g] = {cols[g / 2], g % 2 == 0 ? gateTop : gateBottom};
    }
    std::optional<std::size_t> engaged;
    for (std::size_t g = 0; g < slots.size(); ++g) {
        const std::size_t target = kTmxTh8aFirst + g;
        const ShapePoint slot = slots[g];
        const bool up = g % 2 == 0;
        if (bit(pressed, target) && !engaged) engaged = g;
        window_.fillEllipse(slot.x, slot.y, 5, 5, controlColour(target, pressed, style::kShadowControl));
        const Colour ink = bit(pressed, target) ? style::kActive : labelColour(target, pressed);
        textCentred(slot.x, up ? gateTop - 21 : gateBottom + 14, printed(target), ink);   // in the boot
        const std::string rig = sourceLabel(mapper_.buttonDevice[target], mapper_.buttonMap[target], false);
        if (!rig.empty()) {
            textCentred(slot.x, up ? bcy - kBoot - 13 : bcy + kBoot + 6, gateLabel(rig), labelColour(target, pressed));
        }
    }
    const ShapePoint knob = engaged ? slots[*engaged] : ShapePoint{(cols[1] + cols[2]) / 2, bcy};
    window_.fillEllipse(knob.x, knob.y, 11, 11, engaged ? style::kActive : style::kShadowEdge);
    window_.fillEllipse(knob.x, knob.y, 9, 9, style::kShadowKnob);
    if (engaged) {
        textCentred(knob.x, knob.y - 4, printed(kTmxTh8aFirst + *engaged), style::kActive);
    } else {
        window_.fillEllipse(knob.x - 3, knob.y - 4, 4, 4, style::kShadowKnobTop);
    }
    // - and + (the TH8A's buttons 9 and 10): small caps right of the boot, level with the gate's rows, each label
    // beside its cap.
    const float mx = bcx + kBoot + 32;
    for (const auto& [target, my] : {std::pair{kTmxTh8aFirst + 8, gateTop}, std::pair{kTmxTh8aFirst + 9, gateBottom}}) {
        const Colour colour = controlColour(target, pressed, style::kShadowControl);
        window_.fillEllipse(mx, my, 9, 9, colour);
        textCentred(mx, my - 4, printed(target), inkOn(target, pressed));
        window_.text(mx + 14, my - 4, cut(label(target), 8), labelColour(target, pressed));
    }
    textCentred(x + kTh8aW / 2, y + kTh8aH + 8, "TH8A", style::kDim);
}

void ShadowView::drawTss(const WheelState& state, const std::uint32_t pressed) {
    // The TSS Handbrake: a wide, low base on the pedals' baseline; a lever from the base's middle, a thin shaft and a
    // long thin grip, leaning back by the handbrake's travel (upright at rest) and lit green from the pivot up by that
    // travel, shaft first, then grip, as the pedals light from the bottom; what drives it over the lever, ending under
    // the TH8A's top; inside the base its percent under the pivot (the pedals' on their base) and its - and + (the
    // sequential mode) at its ends, each label under its button; only its name under the base.
    const float x = kTssX;
    const float baseBottom = Y(kPedalsY + kPedalsH);
    const float baseTop = baseBottom - 56;
    const bool used = mapper_.handbrake.sourceAxis >= 0;
    const float v = std::clamp(state.handbrake, 0.0F, 1.0F);
    polygon({{x, baseBottom}, {x + kTssW, baseBottom}, {x + kTssW - 10, baseTop}, {x + 10, baseTop}}, style::kShadow);
    // The lever from its pivot: upright at rest, leaning back (left) by up to 20 degrees (clear of the TH8A).
    const float px = x + kTssW / 2;
    const float py = baseTop + 6;
    constexpr float kShaft = 60.0F;
    constexpr float kGrip = 66.0F;
    const float angle = (-90.0F - 20.0F * v) * kPi / 180.0F;
    const float dx = std::cos(angle);
    const float dy = std::sin(angle);
    const auto bar = [&](const float from, const float to, const float half, const Colour colour) {
        const float ax = px + dx * from;
        const float ay = py + dy * from;
        const float bx = px + dx * to;
        const float by = py + dy * to;
        polygon({{ax - dy * half, ay + dx * half}, {ax + dy * half, ay - dx * half}, {bx + dy * half, by - dx * half},
                 {bx - dy * half, by + dx * half}},
                colour);
        window_.fillEllipse(bx, by, half, half, colour);   // a rounded end
    };
    const Colour shaft = used ? style::kSteel : style::kShadowOff;
    const Colour grip = used ? style::kShadowKey : style::kShadowOff;
    constexpr float kGripFrom = kShaft - 6;
    bar(0.0F, kShaft, 2.5F, shaft);
    bar(kGripFrom, kShaft + kGrip, 6.0F, grip);
    window_.fillEllipse(px + dx * kGripFrom, py + dy * kGripFrom, 6, 6, grip);   // the grip's lower end
    // Lit from the pivot up to the travel's share of the whole lever: the shaft, then the grip.
    const float lit = v * (kShaft + kGrip);
    if (v > 0.0F) {
        bar(0.0F, std::min(lit, kShaft), 2.5F, style::kActive);
        if (lit > kGripFrom) {
            window_.fillEllipse(px + dx * kGripFrom, py + dy * kGripFrom, 6, 6, style::kActive);
            bar(kGripFrom, lit, 6.0F, style::kActive);
        }
    }
    window_.fillEllipse(px, py, 6, 6, style::kShadowEdge);   // the pivot
    // What drives it, over the lever's top at rest.
    const float leverTop = py - kShaft - kGrip - 6;
    const Colour active = v > 0.0F ? style::kActive : (used ? style::kText : style::kFaint);
    textCentred(px, leverTop - 16, cut(axisLabel(mapper_.handbrake, "Handbrake"), 14), active);
    // Its percent on the base, under the pivot between - and + (the pedals' on theirs).
    char percent[8];
    std::snprintf(percent, sizeof(percent), "%.0f%%", static_cast<double>(v * 100.0F));
    textCentred(px, baseTop + 14, percent, v > 0.0F ? style::kActive : style::kDim);
    // - and + (its buttons 1 and 2) at the base's ends, each label under its button, inside the base.
    for (const auto& [target, mx] : {std::pair{kTmxTssFirst, px - 52}, std::pair{kTmxTssFirst + 1, px + 52}}) {
        const float my = baseTop + 18;
        const Colour colour = controlColour(target, pressed, style::kShadowControl);
        window_.fillEllipse(mx, my, 8, 8, colour);
        textCentred(mx, my - 4, printed(target), inkOn(target, pressed));
        textCentred(mx, my + 14, cut(label(target), 7), labelColour(target, pressed));
    }
    textCentred(px, baseBottom + 8, "TSS Handbrake", style::kDim);
}

// --- the list -------------------------------------------------------------------------------------------------------

void ShadowView::drawList(const WheelState& state, const TargetReport& report, const float listX) {
    struct Row {
        std::string yours;
        std::string theirs;
    };
    std::vector<Row> rows;
    for (std::size_t b = 0; b < profile_.buttonCount() && b < 32; ++b) {
        if (!bit(report.buttons, b) || profile_.buttonName(b).empty()) continue;
        // Its main source; pressed by a secondary alone, the first secondary (a button box button, a lever).
        const int source = mapper_.buttonMap[b];
        const ButtonSource& other = mapper_.buttonSecondary[b][0];
        // An accessory's button by its device ("TH8A 1 Gear 1"): the game sees it there, numbered from 1.
        const std::optional<Accessory> accessory = accessoryOf(profile_, b);
        rows.push_back({source >= 0 ? sourceName(mapper_.buttonDevice[b], source, false)
                                    : sourceName(other.device, other.index, other.axis),
                        (accessory ? std::string(accessory->name) + " " : std::string()) + number(b) + " " +
                            std::string(profile_.buttonName(b))});
    }
    if (report.hat >= 0 && report.hat < 8) {
        static constexpr std::array<const char*, 8> kWays = {"up", "up right", "right", "down right",
                                                             "down", "down left", "left", "up left"};
        const auto way = static_cast<std::size_t>(report.hat);
        rows.push_back({way % 2 == 0 ? hatLabel(way / 2) : std::string("D-pad"), std::string("Hat ") + kWays[way]});
    }
    const std::array<std::tuple<const PedalConfig*, float, const char*, const char*>, 3> pedals = {{
        {&mapper_.throttle, state.throttle, "Gas pedal", "Throttle"},
        {&mapper_.brake, state.brake, "Brake pedal", "Brake"},
        {&mapper_.clutch, state.clutch, "Clutch pedal", "Clutch"}}};
    for (const auto& [config, value, fallback, name] : pedals) {
        if (value < 0.01F) continue;
        char percent[24];
        std::snprintf(percent, sizeof(percent), "%s %.0f%%", name, static_cast<double>(value * 100.0F));
        rows.push_back({axisLabel(*config, fallback), percent});
    }
    // The RGT's levers, as the pedals; not with the pedal set at Clutch (the game does not get them then).
    if (picture_ == Picture::RGT && !(rgtMode_ && rgtMode_->pedalSet == RgtPedalSet::Clutch)) {
        const std::array<std::tuple<const PedalConfig*, float, const char*>, 2> levers = {{
            {&mapper_.leftLever, state.leftLever, "Left lever"},
            {&mapper_.rightLever, state.rightLever, "Right lever"}}};
        for (const auto& [config, value, name] : levers) {
            if (value < 0.01F || config->sourceAxis < 0) continue;
            char percent[24];
            std::snprintf(percent, sizeof(percent), "%s %.0f%%", name, static_cast<double>(value * 100.0F));
            rows.push_back({axisLabel(*config, name), percent});
        }
    }
    // The TMX's TSS Handbrake lever, as the pedals.
    if (hasHandbrake(profile_) && state.handbrake >= 0.01F && mapper_.handbrake.sourceAxis >= 0) {
        char percent[24];
        std::snprintf(percent, sizeof(percent), "Handbrake %.0f%%", static_cast<double>(state.handbrake * 100.0F));
        rows.push_back({axisLabel(mapper_.handbrake, "Handbrake"), percent});
    }
    const float degrees = steeringDegrees(state);
    if (std::fabs(degrees) >= 0.5F) {
        char turned[32];
        std::snprintf(turned, sizeof(turned), "Steering %+.0f deg", static_cast<double>(degrees));
        rows.push_back({axisLabel(PedalConfig{mapper_.steering.sourceAxis, mapper_.steering.sourceDevice}, "Wheel"),
                        turned});
    }

    const float width = window_.width() - listX - 4;
    const auto chars = static_cast<std::size_t>(std::max(10.0F, (width - 12) / ui::kCharWidth));
    float y = Y(76);
    // Room down to the shifter's top, less the live view's block (setColumnReserve).
    const float bottom = reserveTop();
    if (rows.empty()) {
        window_.text(listX + 6, y + 5, "nothing (press a button, a pedal, turn)", style::kDim);
        y += 22;
    }
    for (std::size_t i = 0; i < rows.size(); ++i) {
        if (y + 18 > bottom - 22) {
            window_.text(listX + 6, y + 5, "and " + std::to_string(rows.size() - i) + " more", style::kDim);
            y += 22;
            break;
        }
        window_.fill(listX, y, width, 18, style::kPanel);
        // Yours, then "->" and the target's, in the legend's colours; the target's cut to what fits.
        window_.text(listX + 6, y + 5, cut(rows[i].yours, 12), style::kText);
        window_.text(listX + 6 + 13 * ui::kCharWidth, y + 5, "->", style::kDim);
        window_.text(listX + 6 + 16 * ui::kCharWidth, y + 5, cut(rows[i].theirs, chars > 16 ? chars - 16 : 0),
                     style::kActive);
        y += 22;
    }
    // What nothing drives: faint on the picture, named here.
    std::string idle;
    // An accessory nothing drives is not shown to games: its buttons are not listed.
    const auto accessoryUsed = [this](const Accessory& accessory) {
        for (std::size_t b = accessory.firstButton; b < accessory.firstButton + accessory.buttonCount; ++b) {
            if (driven(b)) return true;
        }
        return accessory.handbrake && mapper_.handbrake.sourceAxis >= 0;
    };
    for (std::size_t b = 0; b < profile_.buttonCount() && b < 32; ++b) {
        if (profile_.buttonName(b).empty() || driven(b)) continue;
        const std::optional<Accessory> accessory = accessoryOf(profile_, b);
        if (accessory && !accessoryUsed(*accessory)) continue;
        idle += (idle.empty() ? "" : ", ") + std::string(profile_.buttonName(b));
    }
    if (y + 34 <= bottom) {
        window_.text(listX, y + 6, "Nothing drives:", style::kDim);
        const std::string text = idle.empty() ? std::string("(every button is mapped)") : idle;
        // Wrapped at commas into the list's width, four lines at most.
        std::size_t start = 0;
        for (int line = 0; line < 4 && start < text.size(); ++line) {
            std::size_t end = std::min(text.size(), start + chars);
            if (end < text.size()) {
                const std::size_t comma = text.rfind(", ", end);
                if (comma != std::string::npos && comma > start) end = comma + 1;
            }
            window_.text(listX + 6, y + 22 + static_cast<float>(line) * 14, text.substr(start, end - start),
                         style::kFaint);
            start = end;
            while (start < text.size() && text[start] == ' ') ++start;
        }
    }
}

}  // namespace wheelbri::service
