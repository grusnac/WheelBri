// SPDX-License-Identifier: GPL-3.0-or-later
#include "UhidAccessory.hpp"

#include <algorithm>
#include <cerrno>
#include <cstring>
#include <utility>

namespace wheelbri::uhid {

UhidAccessory::UhidAccessory(Write write, Log log, const VirtualAccessory& accessory)
    : write_(std::move(write)), log_(std::move(log)), accessory_(accessory) {}

bool UhidAccessory::create() {
    uhid_event event{};
    event.type = UHID_CREATE2;
    auto& req = event.u.create2;
    const std::size_t nameSize = std::min(accessory_.product.size(), sizeof(req.name) - 1);
    std::memcpy(req.name, accessory_.product.data(), nameSize);
    std::strncpy(reinterpret_cast<char*>(req.phys), "wheelbri", sizeof(req.phys) - 1);
    const std::string uniq = "wheelbri-" + std::string(accessory_.name);
    std::strncpy(reinterpret_cast<char*>(req.uniq), uniq.c_str(), sizeof(req.uniq) - 1);
    const auto descriptor = accessoryReportDescriptor(accessory_);
    if (descriptor.size() > sizeof(req.rd_data)) {
        log_(LogLevel::Error, "uhid: " + label() + " descriptor too large");
        return false;
    }
    std::memcpy(req.rd_data, descriptor.data(), descriptor.size());
    req.rd_size = static_cast<std::uint16_t>(descriptor.size());
    req.bus = 0x06;   // BUS_VIRTUAL, as the TMX (UhidWheel::create)
    req.vendor = accessory_.vendorId;
    req.product = accessory_.productId;
    req.version = 0x0100;
    req.country = 0;
    if (!write_(event)) return false;
    haveLast_ = false;
    submit(neutralReport());
    return true;
}

void UhidAccessory::destroy() {
    uhid_event event{};
    event.type = UHID_DESTROY;
    write_(event);
}

bool UhidAccessory::submit(const TargetReport& report) {
    const auto packed = packAccessoryInput(accessory_, report);
    if (haveLast_ && packed == last_) return false;
    last_ = packed;
    haveLast_ = true;
    uhid_event event{};
    event.type = UHID_INPUT2;
    event.u.input2.size = static_cast<std::uint16_t>(packed.size());
    std::memcpy(event.u.input2.data, packed.data(), packed.size());
    write_(event);
    return true;
}

void UhidAccessory::handle(const uhid_event& event) {
    switch (event.type) {
        case UHID_OPEN: ++openCount_; break;
        case UHID_CLOSE: openCount_ = std::max(0, openCount_ - 1); break;
        case UHID_GET_REPORT: {
            // Its input report when asked for it; nothing else exists in its descriptor.
            const auto& get = event.u.get_report;
            uhid_event reply{};
            reply.type = UHID_GET_REPORT_REPLY;
            reply.u.get_report_reply.id = get.id;
            if (get.rtype == UHID_INPUT_REPORT && get.rnum == kAccessoryInputReportId && haveLast_) {
                reply.u.get_report_reply.size = static_cast<std::uint16_t>(last_.size());
                std::memcpy(reply.u.get_report_reply.data, last_.data(), last_.size());
            } else {
                reply.u.get_report_reply.err = EIO;
            }
            write_(reply);
            break;
        }
        case UHID_SET_REPORT: {
            uhid_event reply{};
            reply.type = UHID_SET_REPORT_REPLY;
            reply.u.set_report_reply.id = event.u.set_report.id;
            reply.u.set_report_reply.err = EIO;
            write_(reply);
            if (!unsupportedLogged_) {
                unsupportedLogged_ = true;
                log_(LogLevel::Debug, "uhid: " + label() + ": a set report refused (it has none)");
            }
            break;
        }
        default: break;   // START, STOP, OUTPUT (its descriptor has no output report)
    }
}

}  // namespace wheelbri::uhid
