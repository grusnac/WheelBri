// SPDX-License-Identifier: GPL-3.0-or-later
// The integration matrix's rigs (emulators/Catalogue.hpp: S1 .. S6, docs/plans/emulators/40-integration.md): each a rig
// the Rig tab would save, auto-mapped on every target as Start maps it.

#include "emulators/Catalogue.hpp"

#include "wheelbri/DeviceLabels.hpp"
#include "wheelbri/Rig.hpp"

#include <gtest/gtest.h>

#include <algorithm>
#include <cstdlib>
#include <filesystem>
#include <ostream>
#include <set>
#include <string>
#include <utility>
#include <vector>

namespace wheelbri::emulators {

// gtest prints the parameter by its name, not its bytes.
void PrintTo(const RigSetup& setup, std::ostream* const out) { *out << setup.name; }

namespace {

// Its name as a gtest case name: S1, S2 ...
std::string caseName(const RigSetup& setup) { return setup.name.substr(0, setup.name.find(' ')); }

class EmuSetup : public ::testing::TestWithParam<RigSetup> {};

// Each vid:pid once, the wheel first, at most Rig::kMaxDevices (S6 one past it, on purpose); the Rig file keeps the
// devices in order, S6's cut to the limit.
TEST_P(EmuSetup, IsARigTheRigTabWouldSave) {
    const RigSetup& setup = GetParam();
    std::set<std::pair<std::uint16_t, std::uint16_t>> ids;
    for (const RigDeviceSpec& device : setup.devices) {
        EXPECT_TRUE(ids.insert({device.vendorId, device.productId}).second) << device.name << " twice";
    }
    ASSERT_FALSE(setup.devices.empty());
    EXPECT_EQ(setup.devices.front().kind, DeviceKind::Wheel);
    EXPECT_EQ(setup.allowOverLimit, setup.devices.size() > Rig::kMaxDevices);

    const std::filesystem::path folder =
        std::filesystem::temp_directory_path() / ("wheelbri-emusetup-" + caseName(setup) + "-" +
                                                  std::to_string(std::rand()));
    std::filesystem::create_directories(folder);
    ASSERT_TRUE(setup.writeRigFile(folder));
    std::vector<std::string> errors;
    const auto rig = readRig(folder, setup.name, errors);
    std::filesystem::remove_all(folder);
    ASSERT_TRUE(rig.has_value());
    const std::size_t kept = std::min(setup.devices.size(), Rig::kMaxDevices);
    ASSERT_EQ(rig->devices.size(), kept);
    for (std::size_t d = 0; d < kept; ++d) {
        EXPECT_EQ(rig->devices[d].id, setup.devices[d].id()) << setup.devices[d].name;
    }
}

// On every target the steering comes from the wheel's Steering axis, and the accessories auto-map gives slots to are
// the setup's own, each once, in the setup's order (the loop reads them by slot; a test plugs them in that order).
TEST_P(EmuSetup, AutoMapsOnEveryTarget) {
    const RigSetup& setup = GetParam();
    const RigDeviceSpec& wheel = setup.devices.front();
    const auto steering = std::find_if(wheel.controls.begin(), wheel.controls.end(), [](const RigControlSpec& c) {
        return c.type == ControlType::Axis && c.kind == "Steering";
    });
    ASSERT_NE(steering, wheel.controls.end()) << wheel.name;
    for (const std::string_view target : kTargets) {
        SCOPED_TRACE(std::string(target));
        const MapperConfig mapper = autoMapped(setup, target);
        EXPECT_EQ(mapper.steering.sourceDevice, 0);
        EXPECT_EQ(mapper.steering.sourceAxis, steering->index);
        std::size_t next = 1;   // the setup's place the next slot must come at or after
        for (const DeviceId& id : mapper.accessories) {
            if (id.empty()) continue;
            std::size_t place = next;
            while (place < setup.devices.size() && setup.devices[place].id() != id) ++place;
            ASSERT_LT(place, setup.devices.size())
                << deviceId(id.vendorId, id.productId) << " out of order or not the setup's";
            next = place + 1;
        }
    }
}

INSTANTIATE_TEST_SUITE_P(Setups, EmuSetup, ::testing::ValuesIn(matrixSetups()),
                         [](const ::testing::TestParamInfo<RigSetup>& info) { return caseName(info.param); });

}  // namespace
}  // namespace wheelbri::emulators
