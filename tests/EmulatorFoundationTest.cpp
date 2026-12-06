// SPDX-License-Identifier: GPL-3.0-or-later
// The emulators' foundation (tests/emulators): a rig device driven by what its controls are, auto-mapped from its
// Rig, through the service's own loop for every target, read back by the target probe at the report and HID levels.
#include "emulators/Catalogue.hpp"
#include "emulators/HidFields.hpp"
#include "emulators/PushEmulators.hpp"
#include "emulators/RigDevice.hpp"
#include "emulators/RigSetup.hpp"
#include "emulators/TargetProbe.hpp"
#include "emulators/rig/Handbrake.hpp"
#include "emulators/rig/WheelBase.hpp"

#include <gtest/gtest-spi.h>
#include <gtest/gtest.h>

#include <stdexcept>
#include <string>

namespace wheelbri::emulators {
namespace {

// The generic wheel, auto-mapped from its Rig, through PushLoopRig on each target: the steering full left, centre,
// full right; A pressed is the target's core A; the D-pad up is the hat.
TEST(EmulatorFoundation, GenericWheelReachesEveryTarget) {
    const RigSetup setup{"Generic", {genericWheel()}};
    for (const std::string_view target : kTargets) {
        SCOPED_TRACE(std::string(target));
        VirtualClock clock;
        EmulatedPushDevice push("Generic wheel", clock);
        EmulatedRigDevice wheel(genericWheel());
        wheel.move("Steering", -1.0F);
        wheel.toPushDevice(push, 10 * kMs);
        wheel.move("Steering", 0.0F);
        wheel.toPushDevice(push, 20 * kMs);
        wheel.move("Steering", 1.0F);
        wheel.press("A");
        wheel.hat(0);
        wheel.toPushDevice(push, 30 * kMs);

        PushLoopRig::Options options;
        options.targetProfile = std::string(target);
        options.mapper = autoMapped(setup, target);
        PushLoopRig rig(clock, push, options);
        rig.run(40 * kMs);

        TargetProbe probe(target);
        const std::string_view a = probe.coreName(CoreButton::A);
        ASSERT_FALSE(a.empty());
        const auto at = [&](const std::uint64_t ns) {
            const PushLoopRig::Published* const published = rig.publishedAt(ns);
            EXPECT_NE(published, nullptr);
            if (published != nullptr) probe.take(published->report);
        };
        at(15 * kMs);
        EXPECT_NEAR(probe.axis(ProbeAxis::Steering), 0.0F, 0.001F);
        EXPECT_FALSE(probe.pressed(a));
        EXPECT_EQ(probe.hat(), kHatCentered);
        at(25 * kMs);
        EXPECT_NEAR(probe.axis(ProbeAxis::Steering), 0.5F, 0.001F);
        at(35 * kMs);
        EXPECT_NEAR(probe.axis(ProbeAxis::Steering), 1.0F, 0.001F);
        EXPECT_TRUE(probe.pressed(a));
        EXPECT_EQ(probe.hat(), 0);
        // The pedals at rest: released on every target, whichever end its range rests at.
        EXPECT_NEAR(probe.axis(ProbeAxis::Throttle), 0.0F, 0.001F);
        EXPECT_NEAR(probe.axis(ProbeAxis::Brake), 0.0F, 0.001F);
    }
}

// What a game's HID parser reads from the virtual wheel's input report (through the target's own descriptor) agrees
// with the TargetReport: the steering, the core A pressed and B not, the hat.
TEST(EmulatorFoundation, HidReportAgreesWithTheTargetReport) {
    for (const std::string_view target : kTargets) {
        SCOPED_TRACE(std::string(target));
        TargetProbe probe(target);
        const int a = probe.profile().coreButton(CoreButton::A);
        const int b = probe.profile().coreButton(CoreButton::B);
        ASSERT_GE(a, 0);
        ASSERT_GE(b, 0);
        WheelState state;
        state.steering = 0.5F;
        state.buttons = 1U << static_cast<unsigned>(a);
        state.hat = 2;
        probe.take(probe.profile().encode(state));

        const HidField* const x = findField(probe.hidFields(), kPageGenericDesktop, kUsageX);
        ASSERT_NE(x, nullptr);
        const std::optional<std::int64_t> steering = probe.hidValue(kPageGenericDesktop, kUsageX);
        ASSERT_TRUE(steering.has_value());
        EXPECT_NEAR(fractionOf(*x, *steering), probe.axis(ProbeAxis::Steering), 0.001);
        EXPECT_NEAR(probe.axis(ProbeAxis::Steering), 0.75F, 0.001F);

        // HID buttons count from 1, in the order the wheel reports them (as named: no native order here).
        EXPECT_EQ(probe.hidValue(kPageButton, static_cast<std::uint16_t>(a + 1)), 1);
        EXPECT_EQ(probe.hidValue(kPageButton, static_cast<std::uint16_t>(b + 1)), 0);
        EXPECT_EQ(probe.hidValue(kPageGenericDesktop, kUsageHat), 2);
    }
}

// The HID reader on a small descriptor: report IDs, a Usage Minimum..Maximum, padding, a signed axis.
TEST(EmulatorFoundation, HidFieldsReadADescriptor) {
    const std::uint8_t descriptor[] = {
        0x05, 0x01, 0x09, 0x04, 0xA1, 0x01,   // Generic Desktop, Joystick, Collection (Application)
        0x85, 0x01,                           // Report ID 1
        0x05, 0x09, 0x19, 0x01, 0x29, 0x03,   // Buttons 1..3
        0x15, 0x00, 0x25, 0x01, 0x75, 0x01, 0x95, 0x03, 0x81, 0x02,
        0x75, 0x05, 0x95, 0x01, 0x81, 0x03,   // 5 bits of padding
        0x05, 0x01, 0x09, 0x30,               // X, -32768..32767, 16 bits
        0x16, 0x00, 0x80, 0x26, 0xFF, 0x7F, 0x75, 0x10, 0x95, 0x01, 0x81, 0x02,
        0xC0};
    const std::vector<HidField> fields = inputFields(descriptor);
    ASSERT_EQ(fields.size(), 4U);
    const HidField* const b3 = findField(fields, kPageButton, 3);
    ASSERT_NE(b3, nullptr);
    EXPECT_EQ(b3->reportId, 1);
    EXPECT_EQ(b3->bitOffset, 8U + 2U);
    const HidField* const x = findField(fields, kPageGenericDesktop, kUsageX);
    ASSERT_NE(x, nullptr);
    EXPECT_EQ(x->bitOffset, 16U);
    EXPECT_EQ(x->logicalMin, -32768);
    const std::uint8_t report[] = {0x01, 0x04, 0x00, 0x80};
    EXPECT_EQ(readField(*b3, report), 1);
    EXPECT_EQ(readField(*x, report), -32768);
    EXPECT_NEAR(fractionOf(*x, -32768), 0.0, 1e-9);
    const std::uint8_t other[] = {0x02, 0x04, 0x00, 0x80};
    EXPECT_FALSE(readField(*b3, other).has_value());   // another report ID's
}

// A device by what its controls are: an unknown kind, or a kind on two controls, is refused; Handbrake is an axis
// kind and a button kind, each found by its type.
TEST(EmulatorFoundation, RigDeviceByKind) {
    EmulatedRigDevice wheel(genericWheel());
    EXPECT_THROW(wheel.press("Gear 3"), std::invalid_argument);
    EXPECT_THROW(wheel.move("A", 1.0F), std::invalid_argument);
    wheel.move("Throttle", 1.0F);
    wheel.press("R Paddle");
    EXPECT_FLOAT_EQ(wheel.state().axes[1], 1.0F);
    EXPECT_TRUE(wheel.state().buttons.test(5));
    wheel.rest();
    EXPECT_FLOAT_EQ(wheel.state().axes[1], -1.0F);
    EXPECT_FALSE(wheel.state().buttons.test(5));

    RigDeviceSpec twice = genericWheel();
    twice.controls.push_back({ControlType::Button, 6, "A", "", 0.0F});
    EXPECT_THROW(EmulatedRigDevice{twice}, std::invalid_argument);

    RigDeviceSpec handbrake = genericWheel();
    handbrake.controls.push_back({ControlType::Axis, 4, "Handbrake", "", -1.0F});
    handbrake.controls.push_back({ControlType::Button, 6, "Handbrake", "", 0.0F});
    EmulatedRigDevice both(handbrake);
    both.move("Handbrake", 1.0F);
    both.press("Handbrake");
    EXPECT_FLOAT_EQ(both.state().axes[4], 1.0F);
    EXPECT_TRUE(both.state().buttons.test(6));

    const RigDevice saved = toRigDevice(genericWheel());
    EXPECT_EQ(saved.kind, DeviceKind::Wheel);
    EXPECT_EQ(saved.axes[1].kind, "Throttle");
    EXPECT_EQ(saved.axes[1].label, "Gas");
    EXPECT_EQ(saved.buttons[4].kind, "L Paddle");
}

// One device past Rig::kMaxDevices fails the test unless the test asks for it.
TEST(EmulatorFoundation, RigSetupHoldsUpToTheLimit) {
    RigSetup setup{"Too many", std::vector<RigDeviceSpec>(Rig::kMaxDevices + 1, genericWheel())};
    EXPECT_NONFATAL_FAILURE((void)setup.rig(), "at most " + std::to_string(Rig::kMaxDevices));
    setup.allowOverLimit = true;
    EXPECT_EQ(setup.rig().devices.size(), Rig::kMaxDevices + 1);
    EXPECT_EQ(setup.device(DeviceKind::Wheel), &setup.devices[0]);
    EXPECT_EQ(setup.device(DeviceKind::Pedals), nullptr);
}

// An axis mapped by hand (mapRigAxis), as the Mapping tab maps the RGT's levers: the base's on device 0, an
// accessory's on its slot (set to its id); a device or axis it has not, or a slot that is not its place, throws.
TEST(EmulatorFoundation, MapRigAxisMapsOnTheDevicesSlot) {
    const RigSetup rig{"R3 + HBP", {r3ThroughBase(), hbpOverUsb()}};
    MapperConfig mapper;
    const PedalConfig base = mapRigAxis(mapper, rig, 0, "Clutch");
    EXPECT_EQ(base.sourceDevice, 0);
    EXPECT_EQ(base.sourceAxis, 6);
    EXPECT_FALSE(base.invert);
    const PedalConfig hbp = mapRigAxis(mapper, rig, 1, "Handbrake");
    EXPECT_EQ(hbp.sourceDevice, 1);
    EXPECT_EQ(hbp.sourceAxis, 2);
    EXPECT_EQ(mapper.accessories[0], hbpOverUsb().id());
    EXPECT_THROW((void)mapRigAxis(mapper, rig, 1, "Clutch"), std::invalid_argument);
    EXPECT_THROW((void)mapRigAxis(mapper, rig, 2, "Handbrake"), std::invalid_argument);
    MapperConfig taken;
    taken.accessories[0] = r3Alone().id();   // another device holds the HBP's place
    taken.accessories[1] = r3Alone().id();
    taken.accessories[2] = r3Alone().id();
    EXPECT_THROW((void)mapRigAxis(taken, rig, 1, "Handbrake"), std::invalid_argument);
}

}  // namespace
}  // namespace wheelbri::emulators
