// SPDX-License-Identifier: GPL-3.0-or-later
// A target's accessory as a uhid device (tools/uhid, UhidAccessory), without /dev/uhid: events in, events out.

#include "UhidAccessory.hpp"

#include "wheelbri/DeviceProfile.hpp"
#include "wheelbri/HidWheelDevice.hpp"

#include <gtest/gtest.h>

#include <cerrno>
#include <string>
#include <vector>

namespace wheelbri::uhid {
namespace {

const VirtualAccessory& th8a() { return *virtualAccessoriesOf("tm_tmx").at(0); }
const VirtualAccessory& tss() { return *virtualAccessoriesOf("tm_tmx").at(1); }

struct Kernel {
    std::vector<uhid_event> written;
    std::vector<std::string> logs;
    UhidAccessory device;

    explicit Kernel(const VirtualAccessory& accessory)
        : device{[this](const uhid_event& e) { written.push_back(e); return true; },
                 [this](LogLevel, const std::string& s) { logs.push_back(s); }, accessory} {}
};

// Made as a real one shows itself (captures/tmx): its ids, its product name, WheelBri's descriptor for it; on the
// virtual bus as the TMX; then its neutral report (the TSS's lever released at the top, Y 255).
TEST(UhidAccessory, CreatedWithItsIdsNameAndDescriptor) {
    Kernel k(tss());
    ASSERT_TRUE(k.device.create());
    ASSERT_EQ(k.written.size(), 2U);
    const auto& create = k.written[0].u.create2;
    EXPECT_EQ(k.written[0].type, UHID_CREATE2);
    EXPECT_STREQ(reinterpret_cast<const char*>(create.name), "TSS Handbrake");
    EXPECT_EQ(create.vendor, 0x044F);
    EXPECT_EQ(create.product, 0xB695);
    EXPECT_EQ(create.bus, 0x06);
    const auto descriptor = accessoryReportDescriptor(tss());
    ASSERT_EQ(create.rd_size, descriptor.size());
    EXPECT_TRUE(std::equal(descriptor.begin(), descriptor.end(), create.rd_data));
    EXPECT_EQ(k.written[1].type, UHID_INPUT2);
    ASSERT_EQ(k.written[1].u.input2.size, kAccessoryInputReportSize);
    EXPECT_EQ(k.written[1].u.input2.data[0], kAccessoryInputReportId);
    EXPECT_EQ(k.written[1].u.input2.data[4], 0xFF);

    Kernel shifter(th8a());
    ASSERT_TRUE(shifter.device.create());
    EXPECT_STREQ(reinterpret_cast<const char*>(shifter.written[0].u.create2.name), "T500 RS Gear Shift");
    EXPECT_EQ(shifter.written[0].u.create2.product, 0xB660);
}

// Its report goes out when its part of the state changes, not for the wheel's own inputs.
TEST(UhidAccessory, ReportsOnlyItsOwnChanges) {
    Kernel k(th8a());
    ASSERT_TRUE(k.device.create());
    k.written.clear();
    TargetReport report = neutralReport();
    report.steering = 1000;
    report.buttons = 1U << 3;   // the wheel's own button
    EXPECT_FALSE(k.device.submit(report));
    report.buttons |= 1U << (kTmxTh8aFirst + 2);   // gear 3
    EXPECT_TRUE(k.device.submit(report));
    ASSERT_EQ(k.written.size(), 1U);
    EXPECT_EQ(k.written[0].u.input2.data[1], 0x04);
    EXPECT_FALSE(k.device.submit(report));
}

// Nothing to set on it; a get of its input report answers with the last one, anything else an error. Opens counted.
TEST(UhidAccessory, AnswersReportsItHasAndRefusesTheRest) {
    Kernel k(tss());
    ASSERT_TRUE(k.device.create());
    k.written.clear();

    uhid_event open{};
    open.type = UHID_OPEN;
    k.device.handle(open);
    EXPECT_EQ(k.device.openCount(), 1);

    uhid_event get{};
    get.type = UHID_GET_REPORT;
    get.u.get_report.id = 7;
    get.u.get_report.rnum = kAccessoryInputReportId;
    get.u.get_report.rtype = UHID_INPUT_REPORT;
    k.device.handle(get);
    get.u.get_report.id = 8;
    get.u.get_report.rtype = UHID_FEATURE_REPORT;
    k.device.handle(get);
    uhid_event set{};
    set.type = UHID_SET_REPORT;
    set.u.set_report.id = 9;
    k.device.handle(set);

    ASSERT_EQ(k.written.size(), 3U);
    EXPECT_EQ(k.written[0].type, UHID_GET_REPORT_REPLY);
    EXPECT_EQ(k.written[0].u.get_report_reply.id, 7U);
    EXPECT_EQ(k.written[0].u.get_report_reply.err, 0);
    EXPECT_EQ(k.written[0].u.get_report_reply.size, kAccessoryInputReportSize);
    EXPECT_EQ(k.written[1].u.get_report_reply.id, 8U);
    EXPECT_EQ(k.written[1].u.get_report_reply.err, EIO);
    EXPECT_EQ(k.written[2].type, UHID_SET_REPORT_REPLY);
    EXPECT_EQ(k.written[2].u.set_report_reply.id, 9U);
    EXPECT_EQ(k.written[2].u.set_report_reply.err, EIO);

    uhid_event close{};
    close.type = UHID_CLOSE;
    k.device.handle(close);
    k.device.handle(close);
    EXPECT_EQ(k.device.openCount(), 0);
}

}  // namespace
}  // namespace wheelbri::uhid
