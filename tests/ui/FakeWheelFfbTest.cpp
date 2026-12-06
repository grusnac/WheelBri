// SPDX-License-Identifier: GPL-3.0-or-later
// The fake system's wheel force feedback (UiFakes.hpp: FakeDevice::forceFeedback, FakeFfb): off by default, so a fake
// opens with no force feedback as before; on, what the app plays on the wheel is recorded for the test to read.
#include "RigFakes.hpp"
#include "UiFakes.hpp"

#include "emulators/rig/WheelBase.hpp"

#include <gtest/gtest.h>

namespace wheelbri::service::uitest {
namespace {

class FakeWheelFfb : public ::testing::Test {
protected:
    void TearDown() override { FakeDevices::shared().clear(); }
};

TEST_F(FakeWheelFfb, OffByDefault) {
    const emulators::EmulatedRigDevice r3(emulators::r3Alone());
    const std::shared_ptr<FakeDevice> fake = plugInto(FakeDevices::shared(), r3);
    const std::unique_ptr<WheelBackend> backend = startWheelBackend();
    ASSERT_NE(backend, nullptr);
    const std::unique_ptr<Wheel> wheel = backend->open(fake->info);
    ASSERT_NE(wheel, nullptr);
    EXPECT_EQ(wheel->openForceFeedback(false), nullptr);
    EXPECT_EQ(FakeDevices::shared().forceFeedback(fake), nullptr);
}

TEST_F(FakeWheelFfb, RecordsWhatIsPlayed) {
    const emulators::EmulatedRigDevice r3(emulators::r3Alone());
    const std::shared_ptr<FakeDevice> fake = plugInto(FakeDevices::shared(), r3);
    FakeDevices::shared().change(fake, [](FakeDevice& d) { d.forceFeedback = true; });
    const std::unique_ptr<WheelBackend> backend = startWheelBackend();
    ASSERT_NE(backend, nullptr);
    const std::unique_ptr<Wheel> wheel = backend->open(fake->info);
    ASSERT_NE(wheel, nullptr);
    const std::unique_ptr<IFfbSink> sink = wheel->openForceFeedback(false);
    ASSERT_NE(sink, nullptr);

    FfbEffect effect;
    effect.type = FfbEffectType::Constant;
    effect.constantLevel = 0.4F;
    EXPECT_TRUE(sink->play(0, effect));
    EXPECT_NEAR(fake->ffb->levelNow(0), 0.4F * effect.gain, 1e-6F);
    sink->stop(0);
    EXPECT_EQ(fake->ffb->levelNow(0), 0.0F);

    const std::vector<FakeFfb::Call> calls = fake->ffb->calls();
    ASSERT_EQ(calls.size(), 2U);
    EXPECT_EQ(calls[0].kind, FakeFfb::Call::Kind::Play);
    EXPECT_EQ(calls[1].kind, FakeFfb::Call::Kind::Stop);
    EXPECT_LE(calls[0].atNs, calls[1].atNs);
}

}  // namespace
}  // namespace wheelbri::service::uitest
