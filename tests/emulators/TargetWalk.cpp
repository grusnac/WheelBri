// SPDX-License-Identifier: GPL-3.0-or-later
#include "TargetWalk.hpp"

#include "Catalogue.hpp"
#include "rig/ButtonBox.hpp"
#include "rig/HShifter.hpp"
#include "rig/Pedals.hpp"
#include "rig/WheelBase.hpp"

#include "wheelbri/DeviceProfile.hpp"
#include "wheelbri/GameRotation.hpp"
#include "wheelbri/MappingEdit.hpp"

#include <gtest/gtest.h>

#include <algorithm>
#include <array>
#include <bit>
#include <deque>
#include <optional>
#include <string>

namespace wheelbri::emulators {

namespace {

// Every axis is 16 bits: well within this of where it should be.
constexpr double kTol = 0.002;

constexpr std::size_t kBase = 0;      // walkRig's devices
constexpr std::size_t kShifter = 1;
constexpr std::size_t kBox = 2;

const TargetAxis* entryAxis(const TargetEntry& entry, const ProbeAxis axis) {
    for (const TargetAxis& a : entry.axes) {
        if (a.axis == axis) return &a;
    }
    return nullptr;
}

const TargetButton* entryButton(const TargetCase& c, const std::string_view name) {
    for (const TargetButton& b : c.entry->buttons) {
        if (b.name == name) return &b;
    }
    return nullptr;
}

std::uint16_t hidUsageOf(const TargetCase& c, const std::string_view name) {
    const TargetButton* const b = entryButton(c, name);
    return b != nullptr ? b->hidUsage(c.order) : 0;
}

// How near an axis field must be: the walk's tolerance, or one step of a coarser field (the maker's 8-bit pedals).
double tolOf(const HidField& f) {
    return std::max(kTol, 1.0 / (static_cast<double>(f.logicalMax) - static_cast<double>(f.logicalMin)));
}

std::vector<std::uint16_t> wheelButtons(const TargetProbe& probe) {
    return hidButtons(probe.hidFields(), probe.hid().view());
}

// The profile, the order when it is not the Driver one, "maker" as the maker's identity.
std::string traceOf(const TargetCase& c) {
    return std::string(c.entry->profile) + (c.order == ButtonOrder::Native ? " native" : "") +
           (c.maker() ? " maker" : "");
}

// The case's options: its button order, as runLoop sets it at Start, and its identity (the maker's when Start found
// the maker's driver).
TargetOptions optionsOf(const TargetCase& c) {
    TargetOptions options;
    options.buttonOrder = c.order;
    options.makerIdentity = c.maker();
    return options;
}

// Whether the entry lists one of the accessory's buttons: only then does a walk read that accessory's own report.
bool entryHasButtonOf(const TargetCase& c, const TargetProbe& probe, const Accessory& accessory) {
    return std::any_of(c.entry->buttons.begin(), c.entry->buttons.end(), [&](const TargetButton& b) {
        const std::optional<Accessory> on = accessoryOf(probe.profile(), *probe.buttonIndex(b.name));
        return on && on->name == accessory.name;
    });
}

// Exactly `name` pressed on the probe and, on the HID report that carries it, exactly its usage in the case's order;
// nothing on the others. An empty name: nothing anywhere. A button the identity's report has no field for (the RGT's
// Force, TargetButton::reported; the maker's RGT's Button 11, 12): pressed on the probe (the published state, which
// the Live view draws), nothing on the HID. A target button the entry does not list (the TMX's TH8A gears, an
// accessory's own entry): pressed on the probe, nothing on the wheel's HID report. An accessory's report is read only
// when the entry lists one of its buttons.
void expectOnly(const TargetCase& c, const TargetProbe& probe, const std::string_view name) {
    for (const TargetButton& b : c.entry->buttons) EXPECT_EQ(probe.pressed(b.name), b.name == name) << b.name;
    const TargetButton* const pressed = entryButton(c, name);
    if (pressed == nullptr && !name.empty()) {
        EXPECT_TRUE(probe.pressed(name)) << name << ", not in the entry";
    }
    std::optional<Accessory> on;
    if (pressed != nullptr) on = accessoryOf(probe.profile(), *probe.buttonIndex(name));
    const std::vector<std::uint16_t> none;
    const std::vector<std::uint16_t> mine = {hidUsageOf(c, name)};
    const bool onWheel = pressed != nullptr && !on && c.onHid(*pressed);
    EXPECT_EQ(wheelButtons(probe), onWheel ? mine : none) << "the wheel's HID report";
    for (const Accessory& a : probe.profile().accessories()) {
        if (!entryHasButtonOf(c, probe, a)) continue;
        const auto report = probe.accessoryHid(a.name);
        EXPECT_EQ(hidButtons(probe.accessoryFields(a.name), report), on && on->name == a.name ? mine : none) << a.name;
    }
}

Step onBase(std::function<void(EmulatedRigDevice&)> change) {
    return [change = std::move(change)](std::vector<EmulatedRigDevice>& d) { change(d[kBase]); };
}

}  // namespace

RigSetup walkRig() { return {"R3 + pedals, HGP, button box", {mozaPedalsThroughBase(), hgpOverUsb(), buttonBox()}}; }

WalkRun walkAll(const RigSetup& setup, const std::string_view profile, const MapperConfig& mapper,
               const TargetOptions& options, const std::vector<Step>& steps, const std::uint64_t stepNs) {
    VirtualClock clock;
    std::deque<EmulatedPushDevice> push;
    std::vector<EmulatedRigDevice> devices;
    for (const RigDeviceSpec& spec : setup.devices) {
        push.emplace_back(spec.name, clock);
        devices.emplace_back(spec);
    }
    for (std::size_t i = 0; i < steps.size(); ++i) {
        steps[i](devices);
        for (std::size_t d = 0; d < devices.size(); ++d) devices[d].toPushDevice(push[d], (i + 1) * stepNs);
    }
    PushLoopRig::Options loop;
    loop.targetProfile = std::string(profile);
    loop.mapper = mapper;
    loop.target = options;
    PushLoopRig rig(clock, push.front(), loop);
    // The loop's accessories in the mapping's order (device 1, 2, 3), as runLoop opens them.
    for (std::size_t a = 0; a < mapper.accessoryCount(); ++a) {
        for (std::size_t d = 1; d < setup.devices.size(); ++d) {
            if (setup.devices[d].id() == mapper.accessories[a]) rig.addAccessory(push[d]);
        }
    }
    rig.run((steps.size() + 1) * stepNs);
    return {rig.published(), rig.trueForceStates()};
}

std::vector<PushLoopRig::Published> walk(const RigSetup& setup, const std::string_view profile,
                                         const MapperConfig& mapper, const TargetOptions& options,
                                         const std::vector<Step>& steps) {
    const WalkRun run = walkAll(setup, profile, mapper, options, steps);
    std::vector<PushLoopRig::Published> got;
    for (std::size_t i = 0; i < steps.size(); ++i) {
        const std::uint64_t at = (i + 1) * 10 * kMs + 5 * kMs;
        const PushLoopRig::Published* found = nullptr;   // the last one at or before `at` (PushLoopRig::publishedAt)
        for (const PushLoopRig::Published& p : run.published) {
            if (p.atNs > at) break;
            found = &p;
        }
        EXPECT_NE(found, nullptr) << "step " << i;
        got.push_back(found != nullptr ? *found : PushLoopRig::Published{0, neutralReport(), 0});
    }
    return got;
}

std::vector<std::uint16_t> hidButtons(const std::vector<HidField>& fields, const std::span<const std::uint8_t> report) {
    std::vector<std::uint16_t> pressed;
    for (const HidField& f : fields) {
        if (f.usagePage == kPageButton && readField(f, report).value_or(0) != 0) pressed.push_back(f.usage);
    }
    return pressed;
}

void checkEntryMatchesTarget(const TargetCase& c) {
    const TargetEntry& entry = *c.entry;
    SCOPED_TRACE(traceOf(c));
    const TargetProbe probe(entry.profile, optionsOf(c));
    const IDeviceProfile& profile = probe.profile();
    // The wheel's own named buttons; an accessory's (the TMX's TH8A, TSS) only when the entry lists any of them.
    std::vector<std::string_view> named;
    for (std::size_t i = 0; i < profile.buttonCount(); ++i) {
        if (profile.buttonName(i).empty()) continue;
        const std::optional<Accessory> on = accessoryOf(profile, i);
        if (!on || entryHasButtonOf(c, probe, *on)) named.push_back(profile.buttonName(i));
    }
    std::vector<std::string_view> listed;
    for (const TargetButton& b : entry.buttons) {
        listed.push_back(b.name);
        if (b.reported) {
            EXPECT_EQ(probe.gameNumber(b.name), b.number(c.order)) << b.name;
        }
    }
    EXPECT_EQ(listed, named);
    // What the shim reports (reportedButtonCount): the wheel's numbers, a never reported button not among them.
    std::size_t wheelReported = entry.unused.size();
    for (const TargetButton& b : entry.buttons) {
        wheelReported += b.reported && !accessoryOf(profile, *probe.buttonIndex(b.name)) ? 1 : 0;
    }
    EXPECT_EQ(profile.reportedButtonCount(), wheelReported);
    for (const int u : entry.unused) {
        ASSERT_LT(static_cast<std::size_t>(u - 1), profile.buttonCount()) << u;
        EXPECT_TRUE(profile.buttonName(static_cast<std::size_t>(u - 1)).empty()) << u;
    }
    EXPECT_FLOAT_EQ(profile.identity().rotationDeg, entry.maxRotationDeg);
    EXPECT_FLOAT_EQ(maxRotationDeg(entry.profile), entry.maxRotationDeg);

    const std::vector<HidField>& fields = probe.hidFields();
    std::size_t buttons = 0;
    for (const HidField& f : fields) buttons += f.usagePage == kPageButton ? 1 : 0;
    EXPECT_EQ(buttons, c.hidButtons());
    for (const TargetButton& b : entry.buttons) {
        if (accessoryOf(profile, *probe.buttonIndex(b.name))) continue;   // on its accessory's report
        const HidField* const f = findField(fields, kPageButton, b.hidUsage(c.order));
        if (c.onHid(b)) {
            EXPECT_NE(f, nullptr) << b.name;
        } else {
            EXPECT_EQ(f, nullptr) << b.name << ": no field";
        }
    }
    for (const int u : entry.unused) {
        EXPECT_NE(findField(fields, kPageButton, static_cast<std::uint16_t>(u)), nullptr) << u;
    }
    for (const TargetAxis& a : c.axes()) {
        const HidField* const f = findField(fields, kPageGenericDesktop, a.usage, a.nth);
        ASSERT_NE(f, nullptr) << "usage " << a.usage;
        EXPECT_EQ(f->logicalMin, a.logicalMin) << "usage " << a.usage;
        EXPECT_EQ(f->logicalMax, a.logicalMax) << "usage " << a.usage;
    }
    EXPECT_EQ(findField(fields, kPageGenericDesktop, kUsageHat) != nullptr, entry.hat);
}

void checkEveryButton(const TargetCase& c) {
    const TargetEntry& entry = *c.entry;
    SCOPED_TRACE(traceOf(c));
    const RigSetup rig = walkRig();
    MapperConfig mapper = autoMapped(rig, entry.profile);
    TargetProbe probe(entry.profile, optionsOf(c));
    // Every target button mapped, as the user could; the box presses only those the entry lists.
    std::vector<BoxButton> mapped = mapEveryTargetButton(mapper, probe.profile(), rig.devices[kBox]);
    std::erase_if(mapped, [&](const BoxButton& b) { return entryButton(c, b.name) == nullptr; });
    ASSERT_EQ(mapped.size(), entry.buttons.size());
    const std::optional<int> box = deviceNumber(mapper, rig.devices[kBox].id());
    ASSERT_TRUE(box.has_value());
    for (const int u : entry.unused) {   // mapped as the user could: the box presses it, the game gets nothing
        const auto t = static_cast<std::size_t>(u - 1);
        mapper.buttonMap[t] = static_cast<int>(t);
        mapper.buttonDevice[t] = *box;
        mapper.buttonSecondary[t] = {};
    }
    std::vector<Step> steps;
    const auto pressBox = [](const int b) {
        return [b](std::vector<EmulatedRigDevice>& d) {
            d[kBox].rest();
            d[kBox].pressIndex(b);
        };
    };
    for (const BoxButton& b : mapped) steps.push_back(pressBox(b.boxButton));
    for (const int u : entry.unused) steps.push_back(pressBox(u - 1));
    const std::vector<PushLoopRig::Published> got = walk(rig, entry.profile, mapper, optionsOf(c), steps);
    for (std::size_t i = 0; i < mapped.size(); ++i) {
        SCOPED_TRACE(mapped[i].name);
        probe.take(got[i].report);
        expectOnly(c, probe, mapped[i].name);
    }
    for (std::size_t i = 0; i < entry.unused.size(); ++i) {
        SCOPED_TRACE("unused " + std::to_string(entry.unused[i]));
        probe.take(got[mapped.size() + i].report);
        EXPECT_EQ(got[mapped.size() + i].report.buttons, 0U);
        expectOnly(c, probe, "");
    }
}

void checkGears(const TargetCase& c) {
    const TargetEntry& entry = *c.entry;
    SCOPED_TRACE(traceOf(c));
    ASSERT_EQ(entry.gears.size(), kGearCount);
    const RigSetup rig = walkRig();
    std::vector<Step> steps;
    for (const TargetGear& g : entry.gears) {
        steps.push_back([kind = g.rigKind](std::vector<EmulatedRigDevice>& d) { shiftTo(d[kShifter], kind); });
    }
    steps.push_back([](std::vector<EmulatedRigDevice>& d) { neutral(d[kShifter]); });
    const std::vector<PushLoopRig::Published> got =
        walk(rig, entry.profile, autoMapped(rig, entry.profile), optionsOf(c), steps);
    TargetProbe probe(entry.profile, optionsOf(c));
    for (std::size_t i = 0; i < entry.gears.size(); ++i) {
        SCOPED_TRACE(std::string(entry.gears[i].rigKind));
        probe.take(got[i].report);
        expectOnly(c, probe, entry.gears[i].targetName);
        EXPECT_EQ(std::popcount(got[i].report.buttons), entry.gears[i].targetName.empty() ? 0 : 1);
    }
    SCOPED_TRACE("neutral");
    probe.take(got.back().report);
    expectOnly(c, probe, "");
}

void checkCoreButtons(const TargetCase& c) {
    const TargetEntry& entry = *c.entry;
    SCOPED_TRACE(traceOf(c));
    ASSERT_EQ(entry.core.size(), kCoreButtonCount);
    std::vector<Step> steps;
    for (std::size_t k = 0; k < kCoreButtonCount; ++k) {
        EXPECT_EQ(entry.core[k].rigKind, kCoreButtonKinds[k]);
        steps.push_back(onBase([kind = entry.core[k].rigKind](EmulatedRigDevice& base) {
            base.rest();
            base.press(kind);
        }));
    }
    steps.push_back(onBase([](EmulatedRigDevice& base) { base.rest(); }));
    const RigSetup rig = walkRig();
    const std::vector<PushLoopRig::Published> got =
        walk(rig, entry.profile, autoMapped(rig, entry.profile), optionsOf(c), steps);
    TargetProbe probe(entry.profile, optionsOf(c));
    for (std::size_t k = 0; k < kCoreButtonCount; ++k) {
        SCOPED_TRACE(std::string(entry.core[k].rigKind));
        probe.take(got[k].report);
        EXPECT_EQ(probe.coreName(static_cast<CoreButton>(k)), entry.core[k].targetName);
        expectOnly(c, probe, entry.core[k].targetName);
    }
    SCOPED_TRACE("released");
    probe.take(got.back().report);
    expectOnly(c, probe, "");
}

void checkAxes(const TargetCase& c) {
    const TargetEntry& entry = *c.entry;
    SCOPED_TRACE(traceOf(c));
    struct Pose {
        float steering;   // raw, -1..1
        std::array<float, 3> pedals;   // throttle, brake, clutch: 0..1
    };
    const std::vector<Pose> poses = {{-1, {0, 0, 0}},    {0, {0, 0, 0}},    {1, {0, 0, 0}},
                                     {0, {0.5F, 0, 0}}, {0, {1, 0, 0}},    {0, {0, 0.5F, 0}},
                                     {0, {0, 1, 0}},    {0, {0, 0, 0.5F}}, {0, {0, 0, 1}}};
    const RigSetup rig = walkRig();
    std::vector<Step> steps;
    for (const Pose& p : poses) {
        steps.push_back(onBase([p](EmulatedRigDevice& base) {
            turn(base, p.steering);
            pressAll(base, p.pedals[0], p.pedals[1], p.pedals[2]);
        }));
    }
    const std::vector<PushLoopRig::Published> got =
        walk(rig, entry.profile, autoMapped(rig, entry.profile), optionsOf(c), steps);
    TargetProbe probe(entry.profile, optionsOf(c));
    for (std::size_t i = 0; i < poses.size(); ++i) {
        SCOPED_TRACE("pose " + std::to_string(i));
        probe.take(got[i].report);
        const auto expected = [&](const ProbeAxis axis) -> std::optional<double> {
            switch (axis) {
                case ProbeAxis::Steering: return (poses[i].steering + 1.0) / 2.0;
                case ProbeAxis::Throttle: return poses[i].pedals[0];
                case ProbeAxis::Brake: return poses[i].pedals[1];
                case ProbeAxis::Clutch: return poses[i].pedals[2];
                // In the middle at rest, down with the throttle, up with the brake (combinedPedals).
                case ProbeAxis::Combined: return (1.0 - poses[i].pedals[0] + poses[i].pedals[1]) / 2.0;
                default: return std::nullopt;   // not moved by this walk (the RGT's levers, the TMX's handbrake)
            }
        };
        for (const TargetAxis& a : c.axes()) {
            const std::optional<double> want = expected(a.axis);
            if (!want) continue;
            SCOPED_TRACE("usage " + std::to_string(a.usage));
            EXPECT_NEAR(probe.axis(a.axis), *want, kTol);
            const HidField* const f = findField(probe.hidFields(), kPageGenericDesktop, a.usage, a.nth);
            ASSERT_NE(f, nullptr);
            const std::optional<std::int64_t> value = probe.hidValue(kPageGenericDesktop, a.usage, a.nth);
            ASSERT_TRUE(value.has_value());
            EXPECT_NEAR(fractionOf(*f, *value), a.restsAtMax ? 1.0 - *want : *want, tolOf(*f));
            if (a.axis == ProbeAxis::Steering && poses[i].steering == 0.0F) {
                EXPECT_EQ(*value, a.logicalMin + (std::int64_t{a.logicalMax} - a.logicalMin + 1) / 2) << "centre";
            }
        }
    }
}

void checkHat(const TargetCase& c) {
    const TargetEntry& entry = *c.entry;
    SCOPED_TRACE(traceOf(c));
    TargetProbe probe(entry.profile, optionsOf(c));
    const HidField* const hat = findField(probe.hidFields(), kPageGenericDesktop, kUsageHat);
    ASSERT_EQ(hat != nullptr, entry.hat);
    if (!entry.hat) return;
    // The R3's D-pad buttons for each direction, 0 up, clockwise; two at once for a diagonal.
    const std::array<std::vector<std::string_view>, 8> presses = {{{"D Up"},
                                                                    {"D Up", "D Right"},
                                                                    {"D Right"},
                                                                    {"D Down", "D Right"},
                                                                    {"D Down"},
                                                                    {"D Down", "D Left"},
                                                                    {"D Left"},
                                                                    {"D Up", "D Left"}}};
    std::vector<Step> steps;
    for (const auto& kinds : presses) {
        steps.push_back(onBase([kinds](EmulatedRigDevice& base) {
            base.rest();
            for (const std::string_view k : kinds) base.press(k);
        }));
    }
    steps.push_back(onBase([](EmulatedRigDevice& base) { base.rest(); }));
    const RigSetup rig = walkRig();
    const std::vector<PushLoopRig::Published> got =
        walk(rig, entry.profile, autoMapped(rig, entry.profile), optionsOf(c), steps);
    for (std::size_t i = 0; i < got.size(); ++i) {
        SCOPED_TRACE("step " + std::to_string(i));
        probe.take(got[i].report);
        const std::optional<std::int64_t> value = readField(*hat, probe.hid().view());
        ASSERT_TRUE(value.has_value());
        EXPECT_EQ(got[i].report.buttons, 0U);
        if (i < presses.size()) {
            EXPECT_EQ(probe.hat(), static_cast<std::int8_t>(i));
            EXPECT_EQ(*value, static_cast<std::int64_t>(i));
        } else {
            EXPECT_EQ(probe.hat(), kHatCentered);
            EXPECT_TRUE(*value < hat->logicalMin || *value > hat->logicalMax) << "centre: null, got " << *value;
        }
    }
}

void checkCombinedPedals(const TargetCase& c) {
    const TargetEntry& entry = *c.entry;
    SCOPED_TRACE(traceOf(c));
    if (!entry.combinedPedals) return;
    const std::vector<std::array<float, 3>> presses = {{0, 0, 0}, {0.5F, 0, 0}, {1, 0, 0},
                                                       {0, 1, 0}, {1, 1, 0},    {0, 0, 1}};
    const std::array<double, 6> combined = {0.5, 0.25, 0.0, 1.0, 0.5, 0.5};
    TargetOptions options = optionsOf(c);
    options.combinedPedals = true;
    const RigSetup rig = walkRig();
    std::vector<Step> steps;
    for (const auto& p : presses) {
        steps.push_back(onBase([p](EmulatedRigDevice& base) { pressAll(base, p[0], p[1], p[2]); }));
    }
    const std::vector<PushLoopRig::Published> got =
        walk(rig, entry.profile, autoMapped(rig, entry.profile), options, steps);
    TargetProbe probe(entry.profile, options);
    const TargetAxis* const throttle = entryAxis(entry, ProbeAxis::Throttle);
    const TargetAxis* const brake = entryAxis(entry, ProbeAxis::Brake);
    const TargetAxis* const clutch = entryAxis(entry, ProbeAxis::Clutch);
    const TargetAxis* const slider = entryAxis(entry, ProbeAxis::Combined);   // its own axis too: the G25, G27
    ASSERT_TRUE(throttle != nullptr && brake != nullptr);
    const auto fraction = [&](const TargetAxis& a) {
        const HidField* const f = findField(probe.hidFields(), kPageGenericDesktop, a.usage, a.nth);
        const std::optional<std::int64_t> v = probe.hidValue(kPageGenericDesktop, a.usage, a.nth);
        return f != nullptr && v ? fractionOf(*f, *v) : -1.0;
    };
    for (std::size_t i = 0; i < presses.size(); ++i) {
        SCOPED_TRACE("press " + std::to_string(i));
        probe.take(got[i].report);
        EXPECT_NEAR(probe.axis(ProbeAxis::Combined), combined[i], kTol);
        EXPECT_NEAR(fraction(*throttle), combined[i], kTol) << "the throttle's field";
        EXPECT_NEAR(fraction(*brake), 0.5, kTol) << "the brake's field";
        if (slider != nullptr) {
            EXPECT_NEAR(fraction(*slider), combined[i], kTol) << "the combined pedals' own field";
        }
        if (clutch != nullptr) {
            EXPECT_NEAR(fraction(*clutch), clutch->restsAtMax ? 1.0 - presses[i][2] : presses[i][2], kTol);
        }
    }
}

void checkRotation(const TargetCase& c) {
    const TargetEntry& entry = *c.entry;
    SCOPED_TRACE(traceOf(c));
    const RigSetup rig = walkRig();
    for (const float deg : {270.0F, entry.maxRotationDeg}) {
        MapperConfig mapper = autoMapped(rig, entry.profile);
        mapper.steering.targetRotationDeg = deg;
        const std::vector<PushLoopRig::Published> got = walk(
            rig, entry.profile, mapper, optionsOf(c), {onBase([](EmulatedRigDevice& base) { turn(base, 0.5F); })});
        EXPECT_EQ(got.front().rotationDeg, static_cast<std::uint16_t>(deg)) << deg;
    }
}

}  // namespace wheelbri::emulators
