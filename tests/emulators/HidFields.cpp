// SPDX-License-Identifier: GPL-3.0-or-later
#include "HidFields.hpp"

#include <map>

namespace wheelbri::emulators {

namespace {

struct Globals {
    std::uint16_t usagePage = 0;
    std::int32_t logicalMin = 0;
    std::int32_t logicalMax = 0;
    std::uint32_t reportSize = 0;
    std::uint32_t reportCount = 0;
    std::uint8_t reportId = 0;
};

std::uint32_t unsignedOf(const std::span<const std::uint8_t> data) {
    std::uint32_t value = 0;
    for (std::size_t i = 0; i < data.size(); ++i) value |= static_cast<std::uint32_t>(data[i]) << (8 * i);
    return value;
}

std::int32_t signedOf(const std::span<const std::uint8_t> data) {
    const std::uint32_t value = unsignedOf(data);
    switch (data.size()) {
        case 1: return static_cast<std::int8_t>(value);
        case 2: return static_cast<std::int16_t>(value);
        case 4: return static_cast<std::int32_t>(value);
        default: return 0;
    }
}

}  // namespace

std::vector<HidField> inputFields(const std::span<const std::uint8_t> descriptor) {
    std::vector<HidField> fields;
    Globals globals;
    std::vector<Globals> stack;
    std::vector<std::uint32_t> usages;   // page << 16 | usage when an item gives its page, else usage alone
    std::optional<std::uint32_t> usageMin;
    std::optional<std::uint32_t> usageMax;
    std::map<std::uint8_t, std::uint32_t> offsets;   // per report ID: the next input bit
    bool reportIds = false;
    const auto clearLocals = [&] {
        usages.clear();
        usageMin.reset();
        usageMax.reset();
    };
    for (std::size_t at = 0; at < descriptor.size();) {
        const std::uint8_t prefix = descriptor[at];
        if (prefix == 0xFE) {   // a long item: its size, its tag, its data
            if (at + 1 >= descriptor.size()) break;
            at += 3 + descriptor[at + 1];
            continue;
        }
        const std::size_t size = (prefix & 3U) == 3U ? 4 : (prefix & 3U);
        if (at + 1 + size > descriptor.size()) break;
        const std::span<const std::uint8_t> data = descriptor.subspan(at + 1, size);
        const unsigned type = (prefix >> 2U) & 3U;
        const unsigned tag = (prefix >> 4U) & 0xFU;
        at += 1 + size;
        if (type == 0) {   // main
            if (tag == 0x8) {   // Input
                const bool constant = (unsignedOf(data) & 1U) != 0;
                std::uint32_t& offset = offsets.try_emplace(globals.reportId, reportIds ? 8U : 0U).first->second;
                for (std::uint32_t i = 0; i < globals.reportCount; ++i) {
                    if (!constant) {
                        std::uint32_t usage = 0;
                        if (i < usages.size()) {
                            usage = usages[i];
                        } else if (usageMin && usageMax && *usageMin + (i - usages.size()) <= *usageMax) {
                            usage = *usageMin + (i - static_cast<std::uint32_t>(usages.size()));
                        } else if (!usages.empty()) {
                            usage = usages.back();
                        }
                        HidField field;
                        field.usagePage = usage > 0xFFFFU ? static_cast<std::uint16_t>(usage >> 16U) : globals.usagePage;
                        field.usage = static_cast<std::uint16_t>(usage & 0xFFFFU);
                        field.reportId = globals.reportId;
                        field.bitOffset = offset;
                        field.bitSize = globals.reportSize;
                        field.logicalMin = globals.logicalMin;
                        field.logicalMax = globals.logicalMax;
                        fields.push_back(field);
                    }
                    offset += globals.reportSize;
                }
            }
            clearLocals();   // Input, Output, Feature, Collection, End Collection
        } else if (type == 1) {   // global
            switch (tag) {
                case 0x0: globals.usagePage = static_cast<std::uint16_t>(unsignedOf(data)); break;
                case 0x1: globals.logicalMin = signedOf(data); break;
                case 0x2: globals.logicalMax = signedOf(data); break;
                case 0x7: globals.reportSize = unsignedOf(data); break;
                case 0x8:
                    globals.reportId = static_cast<std::uint8_t>(unsignedOf(data));
                    if (!reportIds) {   // IDs from now on: earlier offsets move one byte (none in practice)
                        reportIds = true;
                        for (auto& [id, offset] : offsets) offset += 8;
                        for (HidField& f : fields) f.bitOffset += 8;
                    }
                    break;
                case 0x9: globals.reportCount = unsignedOf(data); break;
                case 0xA: stack.push_back(globals); break;
                case 0xB:
                    if (!stack.empty()) {
                        globals = stack.back();
                        stack.pop_back();
                    }
                    break;
                default: break;
            }
            // A maximum read as negative over a minimum that is not: the item meant it unsigned (0xFFFF in 2 bytes).
            if (tag == 0x2 && globals.logicalMax < globals.logicalMin && size > 0 && size < 4) {
                globals.logicalMax = static_cast<std::int32_t>(unsignedOf(data));
            }
        } else if (type == 2) {   // local
            const std::uint32_t value = size == 4 ? unsignedOf(data) : unsignedOf(data) & 0xFFFFU;
            if (tag == 0x0) usages.push_back(value);
            if (tag == 0x1) usageMin = value;
            if (tag == 0x2) usageMax = value;
        }
    }
    return fields;
}

std::optional<std::int64_t> readField(const HidField& field, const std::span<const std::uint8_t> report) {
    if (field.reportId != 0 && (report.empty() || report[0] != field.reportId)) return std::nullopt;
    if (field.bitSize == 0 || field.bitSize > 32 || field.bitOffset + field.bitSize > report.size() * 8) {
        return std::nullopt;
    }
    std::uint64_t value = 0;
    for (std::uint32_t i = 0; i < field.bitSize; ++i) {
        const std::uint32_t bit = field.bitOffset + i;
        if ((report[bit / 8] >> (bit % 8)) & 1U) value |= std::uint64_t{1} << i;
    }
    if (field.logicalMin < 0 && ((value >> (field.bitSize - 1)) & 1U)) {
        return static_cast<std::int64_t>(value) - (std::int64_t{1} << field.bitSize);
    }
    return static_cast<std::int64_t>(value);
}

const HidField* findField(const std::vector<HidField>& fields, const std::uint16_t usagePage, const std::uint16_t usage,
                          std::size_t nth) {
    for (const HidField& field : fields) {
        if (field.usagePage == usagePage && field.usage == usage && nth-- == 0) return &field;
    }
    return nullptr;
}

double fractionOf(const HidField& field, const std::int64_t value) {
    const double span = static_cast<double>(field.logicalMax) - static_cast<double>(field.logicalMin);
    return span > 0 ? (static_cast<double>(value) - field.logicalMin) / span : 0.0;
}

}  // namespace wheelbri::emulators
