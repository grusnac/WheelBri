// SPDX-License-Identifier: GPL-3.0-or-later
#include "wheelbri/MappingEdit.hpp"

#include "wheelbri/AxisTuning.hpp"
#include "wheelbri/AntiDeadZone.hpp"
#include "wheelbri/CentringSpring.hpp"
#include "wheelbri/IniDocument.hpp"
#include "wheelbri/IniEditor.hpp"

#include <algorithm>
#include <cctype>
#include <charconv>
#include <cmath>
#include <cstdio>
#include <map>
#include <set>
#include <vector>

namespace wheelbri {

namespace {

std::optional<std::uint16_t> parseHex(const std::string_view text) {
    if (text.empty() || text.size() > 4) return std::nullopt;
    unsigned value = 0;
    const auto [end, ec] = std::from_chars(text.data(), text.data() + text.size(), value, 16);
    if (ec != std::errc{} || end != text.data() + text.size()) return std::nullopt;
    return static_cast<std::uint16_t>(value);
}

std::optional<int> parseIndex(const std::string_view text) {
    int value = 0;
    const auto [end, ec] = std::from_chars(text.data(), text.data() + text.size(), value);
    if (text.empty() || ec != std::errc{} || end != text.data() + text.size()) return std::nullopt;
    return value;
}

constexpr std::array<const char*, MappingModel::kAxisCount> kAxisSections = {
    "steering", "throttle", "brake", "clutch", "handbrake", "left_lever", "right_lever"};

bool same(const float a, const float b) { return std::fabs(a - b) < 1e-5F; }

std::string idText(const DeviceId& device) {
    char text[16];
    std::snprintf(text, sizeof(text), "%04x:%04x", device.vendorId, device.productId);
    return text;
}

}  // namespace

std::optional<DeviceId> parseDeviceId(const std::string_view text) {
    const std::size_t colon = text.find(':');
    if (colon == std::string_view::npos) return std::nullopt;
    const auto vendor = parseHex(text.substr(0, colon));
    const auto product = parseHex(text.substr(colon + 1));
    if (!vendor || !product) return std::nullopt;
    const DeviceId id{*vendor, *product};
    if (id.empty()) return std::nullopt;
    return id;
}

std::optional<SourceRef> parseSource(const std::string_view text) {
    const std::size_t slash = text.find('/');
    if (slash == std::string_view::npos) {
        const auto index = parseIndex(text);
        if (!index || *index < kUnmapped) return std::nullopt;
        return SourceRef{{}, *index};
    }
    const auto device = parseDeviceId(text.substr(0, slash));
    const auto index = parseIndex(text.substr(slash + 1));
    if (!device || !index || *index < 0) return std::nullopt;
    return SourceRef{*device, *index};
}

std::optional<ButtonRef> parseButtonRef(const std::string_view text) {
    std::string_view rest = text;
    while (!rest.empty() && rest.front() == ' ') rest.remove_prefix(1);
    while (!rest.empty() && rest.back() == ' ') rest.remove_suffix(1);
    const std::size_t axisAt = rest.find("axis");
    if (axisAt == std::string_view::npos) {
        const auto source = parseSource(rest);
        if (!source) return std::nullopt;
        return ButtonRef{*source, false, false, 0.5F};
    }
    // "[vvvv:pppp/]axis N[ inverted][ > P%]"
    ButtonRef ref;
    ref.axis = true;
    if (axisAt > 0) {
        const std::string_view prefix = rest.substr(0, axisAt);
        if (prefix.back() != '/') return std::nullopt;
        const auto device = parseDeviceId(prefix.substr(0, prefix.size() - 1));
        if (!device) return std::nullopt;
        ref.source.device = *device;
    }
    std::string_view tail = rest.substr(axisAt + 4);
    if (const std::size_t gt = tail.find('>'); gt != std::string_view::npos) {
        const auto percent = tuning::parseNumber(tail.substr(gt + 1));
        if (!percent) return std::nullopt;
        ref.threshold = *percent / 100.0F;
        if (!(ref.threshold >= kMinButtonThreshold - 1e-4F && ref.threshold <= kMaxButtonThreshold + 1e-4F)) {
            return std::nullopt;
        }
        ref.threshold = std::clamp(ref.threshold, kMinButtonThreshold, kMaxButtonThreshold);
        tail = tail.substr(0, gt);
    }
    if (const std::size_t inv = tail.find("inverted"); inv != std::string_view::npos) {
        ref.invert = true;
        tail = tail.substr(0, inv);
    }
    while (!tail.empty() && tail.front() == ' ') tail.remove_prefix(1);
    while (!tail.empty() && tail.back() == ' ') tail.remove_suffix(1);
    const auto index = parseIndex(tail);
    if (!index || *index < 0 || static_cast<std::size_t>(*index) >= RawInputState::kMaxAxes) return std::nullopt;
    ref.source.index = *index;
    return ref;
}

std::string formatButtonRef(const ButtonRef& ref) {
    if (!ref.mapped()) return std::to_string(kUnmapped);
    if (!ref.axis) return formatSource(ref.source);
    std::string text = (ref.source.device.empty() ? std::string() : idText(ref.source.device) + "/") + "axis " +
                       std::to_string(ref.source.index);
    if (ref.invert) text += " inverted";
    return text + " > " + tuning::formatPercent(ref.threshold);
}

std::optional<std::vector<ButtonRef>> parseButtonRefs(const std::string_view text) {
    std::vector<ButtonRef> refs;
    std::string_view rest = text;
    bool none = false;
    while (true) {
        const std::size_t comma = rest.find(',');
        std::string_view item = rest.substr(0, comma);
        while (!item.empty() && (item.front() == ' ' || item.front() == '\t')) item.remove_prefix(1);
        while (!item.empty() && (item.back() == ' ' || item.back() == '\t')) item.remove_suffix(1);
        if (item.empty()) {
            if (comma != std::string_view::npos || !refs.empty()) return std::nullopt;   // "1,,2", "1,"
        } else {
            const std::optional<ButtonRef> ref = parseButtonRef(item);
            if (!ref) return std::nullopt;
            if (ref->mapped()) {
                refs.push_back(*ref);
            } else {
                none = true;
            }
        }
        if (comma == std::string_view::npos) break;
        rest = rest.substr(comma + 1);
    }
    if (none && !refs.empty()) return std::nullopt;   // "-1, 4": one or the other
    return refs;
}

std::string formatButtonRefs(const std::vector<ButtonRef>& refs) {
    std::string text;
    for (const ButtonRef& ref : refs) {
        if (!ref.mapped()) continue;
        if (!text.empty()) text += ", ";
        text += formatButtonRef(ref);
    }
    return text.empty() ? std::to_string(kUnmapped) : text;
}

std::string formatSource(const SourceRef& source) {
    if (!source.mapped()) return std::to_string(kUnmapped);
    if (source.device.empty()) return std::to_string(source.index);
    return idText(source.device) + "/" + std::to_string(source.index);
}

std::optional<int> deviceNumber(MapperConfig& mapper, const DeviceId& device) {
    if (device.empty()) return 0;
    for (std::size_t i = 0; i < mapper.accessories.size(); ++i) {
        if (mapper.accessories[i] == device) return static_cast<int>(i + 1);
        if (mapper.accessories[i].empty()) {
            mapper.accessories[i] = device;
            return static_cast<int>(i + 1);
        }
    }
    return std::nullopt;
}

SourceRef sourceOf(const MapperConfig& mapper, const int device, const int index) {
    if (index < 0) return {};
    if (device == 0) return {{}, index};
    if (device < 0 || static_cast<std::size_t>(device) > mapper.accessories.size()) return {};
    const DeviceId& id = mapper.accessories[static_cast<std::size_t>(device - 1)];
    if (id.empty()) return {};
    return {id, index};
}

MappingModel mappingModel(const EmulatorConfig& config) {
    const MapperConfig& mapper = config.mapper;
    MappingModel model;
    model.sourceDevice = config.sourceDeviceMatch;
    model.fromRig = config.fromRig;
    model.autoInputs = config.autoInputs;
    model.axes = {sourceOf(mapper, mapper.steering.sourceDevice, mapper.steering.sourceAxis),
                  sourceOf(mapper, mapper.throttle.sourceDevice, mapper.throttle.sourceAxis),
                  sourceOf(mapper, mapper.brake.sourceDevice, mapper.brake.sourceAxis),
                  sourceOf(mapper, mapper.clutch.sourceDevice, mapper.clutch.sourceAxis),
                  sourceOf(mapper, mapper.handbrake.sourceDevice, mapper.handbrake.sourceAxis),
                  sourceOf(mapper, mapper.leftLever.sourceDevice, mapper.leftLever.sourceAxis),
                  sourceOf(mapper, mapper.rightLever.sourceDevice, mapper.rightLever.sourceAxis)};
    model.invert = {mapper.steering.invert,  mapper.throttle.invert,  mapper.brake.invert,     mapper.clutch.invert,
                    mapper.handbrake.invert, mapper.leftLever.invert, mapper.rightLever.invert};
    model.rgt = config.rgt;
    model.rgtForceOn = config.rgtForceOn;
    model.tmxPedalsSwapped = config.tmxPedalsSwapped;
    model.g25Sequential = config.g25Sequential;
    for (std::size_t target = 0; target < model.buttons.size(); ++target) {
        model.buttons[target] = sourceOf(mapper, mapper.buttonDevice[target], mapper.buttonMap[target]);
        for (const ButtonSource& alt : mapper.buttonSecondary[target]) {
            const ButtonRef ref{sourceOf(mapper, alt.device, alt.index), alt.axis, alt.invert, alt.threshold};
            if (ref.mapped()) model.secondaries[target].push_back(ref);
        }
    }
    const HatButtons& hat = mapper.hatButtons;
    model.hat = {sourceOf(mapper, hat.devices[0], hat.up), sourceOf(mapper, hat.devices[1], hat.right),
                 sourceOf(mapper, hat.devices[2], hat.down), sourceOf(mapper, hat.devices[3], hat.left)};
    model.steeringRotationDeg = mapper.steering.targetRotationDeg;
    model.centringSpringPercent = config.centringSpringPercent;
    model.buttonOrder = config.buttonOrder;
    model.combinedPedals = config.combinedPedals;
    model.antiDeadZonePercent = config.antiDeadZonePercent;
    model.gameRotations = config.gameRotations;
    model.gameSettings = config.gameSettings;
    model.gameTunings = config.gameTunings;
    return model;
}

namespace {

constexpr std::array<const char*, MappingModel::kAxisCount> kAxisUseNames = {
    "steering", "throttle", "brake", "clutch", "handbrake", "left lever", "right lever"};
constexpr std::array<const char*, 4> kHatUseNames = {"D-pad Up", "D-pad Right", "D-pad Down", "D-pad Left"};

// A source as the mapping compares them: on the wheel's own id it is the wheel's.
SourceRef normalSource(const MappingModel& model, SourceRef source) {
    const std::optional<DeviceId> wheel = parseDeviceId(model.sourceDevice);
    if (wheel && source.device == *wheel) source.device = {};
    return source;
}

// Calls use(control, how) for every source the mapping uses (the target's named buttons only).
template <typename Use>
void forEachUse(const MappingModel& model, const IDeviceProfile& profile, const Use& use) {
    for (std::size_t i = 0; i < model.axes.size(); ++i) {
        if (model.axes[i].mapped()) use(ControlRef{model.axes[i], true}, ControlUse{ControlUse::Kind::Axis, i});
    }
    for (std::size_t i = 0; i < model.hat.size(); ++i) {
        if (model.hat[i].mapped()) use(ControlRef{model.hat[i], false}, ControlUse{ControlUse::Kind::Hat, i});
    }
    for (std::size_t i = 0; i < model.buttons.size(); ++i) {
        if (model.buttons[i].mapped() && !profile.buttonName(i).empty()) {
            use(ControlRef{model.buttons[i], false}, ControlUse{ControlUse::Kind::Button, i});
        }
    }
    for (std::size_t i = 0; i < model.secondaries.size(); ++i) {
        if (profile.buttonName(i).empty()) continue;
        for (const ButtonRef& ref : model.secondaries[i]) {
            if (ref.mapped()) use(ControlRef{ref.source, ref.axis}, ControlUse{ControlUse::Kind::Secondary, i});
        }
    }
}

std::string controlText(const ControlRef& control) {
    return std::string(control.axis ? "axis " : "button ") + std::to_string(control.source.index) + " of " +
           (control.source.device.empty() ? std::string("the wheel") : idText(control.source.device));
}

}  // namespace

std::vector<ControlUse> usesOf(const MappingModel& model, const IDeviceProfile& profile, const ControlRef& control) {
    std::vector<ControlUse> uses;
    const ControlRef wanted{normalSource(model, control.source), control.axis};
    forEachUse(model, profile, [&](const ControlRef& used, const ControlUse& use) {
        if (ControlRef{normalSource(model, used.source), used.axis} == wanted) uses.push_back(use);
    });
    return uses;
}

std::string describeUse(const ControlUse& use, const IDeviceProfile& profile) {
    const std::string target = profile.identity().shortName;
    switch (use.kind) {
        case ControlUse::Kind::Axis:
            return "Role: " + target + " " + (use.index < kAxisUseNames.size() ? kAxisUseNames[use.index] : "axis");
        case ControlUse::Kind::Hat:
            return "Role: " + target + " " + (use.index < kHatUseNames.size() ? kHatUseNames[use.index] : "D-pad");
        case ControlUse::Kind::Button: return "Role: " + target + " " + std::string(profile.buttonName(use.index));
        case ControlUse::Kind::Secondary:
            return "Secondary of " + target + " " + std::string(profile.buttonName(use.index));
    }
    return {};
}

std::vector<std::string> controlsUsedTwice(const MappingModel& model, const IDeviceProfile& profile) {
    std::vector<std::pair<ControlRef, std::vector<ControlUse>>> all;
    forEachUse(model, profile, [&](const ControlRef& used, const ControlUse& use) {
        const ControlRef key{normalSource(model, used.source), used.axis};
        const auto it = std::find_if(all.begin(), all.end(), [&key](const auto& entry) { return entry.first == key; });
        if (it == all.end()) {
            all.push_back({key, {use}});
        } else {
            it->second.push_back(use);
        }
    });
    std::vector<std::string> lines;
    for (const auto& [control, uses] : all) {
        if (uses.size() < 2) continue;
        std::string line = controlText(control) + ": ";
        for (std::size_t i = 0; i < uses.size(); ++i) {
            std::string what = describeUse(uses[i], profile);
            what[0] = static_cast<char>(std::tolower(static_cast<unsigned char>(what[0])));
            line += (i > 0 ? ", " : "") + what;
        }
        lines.push_back(line);
    }
    return lines;
}

std::string tuningProblem(const MappingModel& model) {
    if (std::string problem = tuning::rotationProblem(model.steeringRotationDeg); !problem.empty()) {
        return "steering rotation: " + problem;
    }
    // Written as "in range" so that NaN is refused too.
    if (!(model.centringSpringPercent >= 0.0F && model.centringSpringPercent <= kCentringSpringMaxPercent)) {
        return "centring spring: from 0 (off) to " + tuning::formatNumber(kCentringSpringMaxPercent) + "%";
    }
    if (!antiDeadZoneUsable(model.antiDeadZonePercent)) {
        return "anti-dead zone: from 0 (off) to " + tuning::formatNumber(kAntiDeadZoneMaxPercent) + "%";
    }
    for (std::size_t t = 0; t < model.secondaries.size(); ++t) {
        if (model.secondaries[t].size() > MapperConfig::kMaxSecondaries) {
            return "button " + std::to_string(t) + ": at most " + std::to_string(MapperConfig::kMaxSecondaries) +
                   " secondary sources";
        }
        for (const ButtonRef& alt : model.secondaries[t]) {
            // Written as "in range" so that NaN (every comparison false) is refused too, as for the gains below.
            if (alt.mapped() && alt.axis &&
                !(alt.threshold >= kMinButtonThreshold - 1e-4F && alt.threshold <= kMaxButtonThreshold + 1e-4F)) {
                return "button " + std::to_string(t) + ": an axis presses it between " +
                       tuning::formatPercent(kMinButtonThreshold) + " and " +
                       tuning::formatPercent(kMaxButtonThreshold);
            }
        }
    }
    for (const auto& [game, value] : model.gameRotations) {
        if (value.off) continue;
        if (std::string problem = tuning::rotationProblem(value.deg); !problem.empty()) return game + ": " + problem;
    }
    for (const auto& [game, tuning] : model.gameTunings) {
        // Every value as the config reader would take it back: written out and read again, it must come back the same.
        GameTuning back;
        for (const auto& [key, value] : tuningLines(tuning)) {
            if (std::string problem = applyTuningKey(back, key, value, MapperConfig::kMaxTargetButtons);
                !problem.empty()) {
                return game + " " + key + ": " + problem;
            }
        }
    }
    for (const auto& [game, values] : model.gameSettings) {
        for (const auto& [setting, value] : values) {
            if (!(value >= kGameSettingMin && value <= kGameSettingMax)) {
                return game + "." + setting + ": from " + tuning::formatNumber(kGameSettingMin) + " to " +
                       tuning::formatNumber(kGameSettingMax);
            }
        }
    }
    return {};
}

MappingWriteResult writeMapping(const std::string_view base, const MappingModel& model) {
    MappingWriteResult result;
    result.error = tuningProblem(model);
    if (!result.error.empty()) return result;
    const std::optional<DeviceId> wheel = parseDeviceId(model.sourceDevice);
    // On the wheel's own id: the wheel's (device 0), so the same device is not opened twice.
    const auto normal = [&wheel](SourceRef source) {
        if (wheel && source.device == *wheel) source.device = {};
        return source;
    };

    std::set<std::pair<std::uint16_t, std::uint16_t>> accessories;
    const auto count = [&](const SourceRef& source) {
        const SourceRef s = normal(source);
        if (s.mapped() && !s.device.empty()) accessories.insert({s.device.vendorId, s.device.productId});
    };
    for (const SourceRef& s : model.axes) count(s);
    for (const SourceRef& s : model.buttons) count(s);
    for (const SourceRef& s : model.hat) count(s);
    for (const auto& list : model.secondaries) {
        for (const ButtonRef& b : list) count(b.source);
    }
    if (accessories.size() > MapperConfig::kMaxAccessories) {
        result.error = "the mapping uses " + std::to_string(accessories.size()) + " accessories besides the wheel; at most " +
                       std::to_string(MapperConfig::kMaxAccessories) + " can be read at once";
        return result;
    }

    const IniDocument before = IniDocument::parse(base).document;
    IniEditor ini(base);
    ini.set("emulator", "source_device", model.sourceDevice);
    if (model.fromRig) {
        ini.set("emulator", "from_rig", "true");
    } else if (before.get("emulator", "from_rig")) {
        ini.set("emulator", "from_rig", "false");
    }
    // Dead zones are gone (since 2026-10-13: the devices' own software sets them): an older file's lines go.
    ini.remove("steering", "deadzone");
    // So is the wheel's separate rotation (since 2026-10-13: the axis goes through 1:1).
    ini.remove("steering", "source_rotation_deg");
    for (const char* const pedal : {"throttle", "brake", "clutch"}) {
        ini.remove(pedal, "deadzone_low");
        ini.remove(pedal, "saturation_high");
    }
    // A number: left alone when the file already says it (or, with no line, when it is the default).
    const auto number = [&](const char* section, const char* key, const float value, const float defaultValue) {
        const std::optional<std::string> line = before.get(section, key);
        const std::optional<float> current = line ? tuning::parseNumber(*line) : std::optional<float>(defaultValue);
        if (current && same(*current, value)) return;
        ini.set(section, key, tuning::formatNumber(value));
    };
    // The defaults as the config reader has them (MapperConfig.hpp).
    number("steering", "target_rotation_deg", model.steeringRotationDeg, SteeringConfig{}.targetRotationDeg);
    number("steering", "anti_deadzone", model.antiDeadZonePercent, EmulatorConfig{}.antiDeadZonePercent);
    number("ffb", "centring_spring", model.centringSpringPercent, EmulatorConfig{}.centringSpringPercent);
    // [buttons] order: left alone when the file already says it (or, with no line, when it is the default).
    {
        const std::optional<std::string> line = before.get("buttons", "order");
        const std::optional<ButtonOrder> current = line ? parseButtonOrder(*line) : EmulatorConfig{}.buttonOrder;
        if (current != model.buttonOrder) ini.set("buttons", "order", std::string(toString(model.buttonOrder)));
    }
    // [tm_rgt] axes and pedal_set: the same way (a target other than the RGT keeps the defaults: no lines).
    {
        const std::optional<std::string> axesLine = before.get("tm_rgt", "axes");
        const std::optional<std::string> setLine = before.get("tm_rgt", "pedal_set");
        const RgtMode defaults;
        const std::string axes = std::to_string(static_cast<int>(model.rgt.axes));
        const std::string set = model.rgt.pedalSet == RgtPedalSet::Clutch ? "clutch" : "levers";
        if (axesLine ? *axesLine != axes : model.rgt.axes != defaults.axes) ini.set("tm_rgt", "axes", axes);
        if (setLine ? *setLine != set : model.rgt.pedalSet != defaults.pedalSet) ini.set("tm_rgt", "pedal_set", set);
        const std::optional<std::string> forceLine = before.get("tm_rgt", "force");
        const std::string force = model.rgtForceOn ? "on" : "off";
        if (forceLine ? *forceLine != force : model.rgtForceOn != EmulatorConfig{}.rgtForceOn) {
            ini.set("tm_rgt", "force", force);
        }
    }
    // [tm_tmx] pedals: the same way.
    {
        const std::optional<std::string> line = before.get("tm_tmx", "pedals");
        const std::string pedals = model.tmxPedalsSwapped ? "swapped" : "normal";
        if (line ? *line != pedals : model.tmxPedalsSwapped != EmulatorConfig{}.tmxPedalsSwapped) {
            ini.set("tm_tmx", "pedals", pedals);
        }
    }
    // [g25] shifter: the same way.
    {
        const std::optional<std::string> line = before.get("g25", "shifter");
        const std::string shifter = model.g25Sequential ? "sequential" : "h_pattern";
        if (line ? *line != shifter : model.g25Sequential != EmulatorConfig{}.g25Sequential) {
            ini.set("g25", "shifter", shifter);
        }
    }
    // [pedals] combined: the same way.
    {
        const std::optional<std::string> line = before.get("pedals", "combined");
        const bool current =
            line ? (*line == "true" || *line == "yes" || *line == "1") : EmulatorConfig{}.combinedPedals;
        if (current != model.combinedPedals) ini.set("pedals", "combined", model.combinedPedals ? "true" : "false");
    }
    // [game_rotation]: one line per game the user set; a line for a game no longer set goes.
    const auto& sections = before.sections();
    if (const auto old = sections.find("game_rotation"); old != sections.end()) {
        for (const auto& [game, value] : old->second) {
            if (model.gameRotations.count(game) == 0) ini.remove("game_rotation", game);
        }
    }
    for (const auto& [game, value] : model.gameRotations) {
        const std::optional<std::string> line = before.get("game_rotation", game);
        const std::optional<GameRotationOverride> current = line ? parseGameRotation(*line) : std::nullopt;
        // An older "360/180" is written again as the one number it now means.
        const bool olderPair = line && line->find('/') != std::string::npos;
        if (!current || !(*current == value) || olderPair) ini.set("game_rotation", game, formatGameRotation(value));
    }
    // [game_settings]: one line per setting the user set; a line no longer set goes.
    const auto settingSet = [&model](const std::string& key) {
        const std::size_t dot = key.find('.');
        if (dot == std::string::npos) return false;
        const auto game = model.gameSettings.find(key.substr(0, dot));
        return game != model.gameSettings.end() && game->second.count(key.substr(dot + 1)) != 0;
    };
    if (const auto old = sections.find("game_settings"); old != sections.end()) {
        for (const auto& [key, value] : old->second) {
            if (!settingSet(key)) ini.remove("game_settings", key);
        }
    }
    for (const auto& [game, values] : model.gameSettings) {
        for (const auto& [setting, value] : values) {
            const std::string key = game + "." + setting;
            const std::optional<std::string> line = before.get("game_settings", key);
            const std::optional<float> current = line ? tuning::parseNumber(*line) : std::nullopt;
            if (!current || !same(*current, value)) ini.set("game_settings", key, tuning::formatNumber(value));
        }
    }
    // [game_ffb_gain] (retired, EmulatorConfig): its lines go when the mapping is saved.
    if (const auto old = sections.find("game_ffb_gain"); old != sections.end()) {
        for (const auto& [game, value] : old->second) ini.remove("game_ffb_gain", game);
    }
    // [game_tuning]: one line per value the user set; a line no longer set goes.
    {
        std::map<std::string, std::string> lines;
        for (const auto& [game, tuning] : model.gameTunings) {
            for (auto& [key, value] : tuningLines(tuning)) lines[game + "." + key] = std::move(value);
        }
        if (const auto old = sections.find("game_tuning"); old != sections.end()) {
            for (const auto& [key, value] : old->second) {
                if (lines.count(key) == 0) ini.remove("game_tuning", key);
            }
        }
        // A line that already says the same value (as "0.80" for 0.8) keeps its text.
        const auto sameValue = [](const std::string& key, const std::string& line, const std::string& value) {
            const std::size_t dot = key.find('.');
            GameTuning read;
            if (!applyTuningKey(read, key.substr(dot + 1), line, MapperConfig::kMaxTargetButtons).empty()) return false;
            const auto back = tuningLines(read);
            return back.size() == 1 && back.front().second == value;
        };
        for (const auto& [key, value] : lines) {
            const std::optional<std::string> line = before.get("game_tuning", key);
            if (!line || !sameValue(key, *line, value)) ini.set("game_tuning", key, value);
        }
    }
    const AutoInputs& autos = model.autoInputs;
    for (std::size_t i = 0; i < kAxisSections.size(); ++i) {
        const bool mayFollow = i < autos.axes.size();
        // The handbrake and the levers: only some targets have them (the TMX, the RGT).
        const bool optional = i >= MappingModel::kHandbrake;
        if (mayFollow && model.fromRig && autos.axes[i]) {
            ini.remove(kAxisSections[i], "axis");   // follows the Rig
        } else if (optional && !model.axes[i].mapped() && !before.get(kAxisSections[i], "axis")) {
            // Nothing drives it, in a file without its line: no line.
        } else {
            ini.set(kAxisSections[i], "axis", formatSource(normal(model.axes[i])));
        }
        // false is the default: written only over a line that is there already.
        if (model.invert[i] || before.get(kAxisSections[i], "invert")) {
            ini.set(kAxisSections[i], "invert", model.invert[i] ? "true" : "false");
        }
    }
    for (std::size_t target = 0; target < model.buttons.size(); ++target) {
        const SourceRef source = normal(model.buttons[target]);
        const std::string key = "target_" + std::to_string(target);
        if (model.fromRig ? autos.buttons[target] : source == SourceRef{{}, static_cast<int>(target)}) {
            ini.remove("buttons", key);   // the default: follows the Rig, or (an older mapping) the same number
        } else {
            ini.set("buttons", key, formatSource(source));
        }
        std::vector<ButtonRef> secondaries;
        for (ButtonRef alt : model.secondaries[target]) {
            alt.source = normal(alt.source);
            if (alt.mapped()) secondaries.push_back(alt);
        }
        if (secondaries.empty()) {
            ini.remove("buttons", key + "_or");
        } else if (const std::optional<std::string> line = before.get("buttons", key + "_or");
                   !line || parseButtonRefs(*line) != secondaries) {
            ini.set("buttons", key + "_or", formatButtonRefs(secondaries));   // unchanged: its text stays
        }
    }
    static constexpr std::array<const char*, 4> kHatKeys = {"up", "right", "down", "left"};
    for (std::size_t i = 0; i < kHatKeys.size(); ++i) {
        const SourceRef source = normal(model.hat[i]);
        if (model.fromRig && autos.hat[i]) {
            ini.remove("hat", kHatKeys[i]);   // follows the Rig
        } else if (source.mapped() || model.fromRig) {
            ini.set("hat", kHatKeys[i], formatSource(source));
        } else {
            ini.remove("hat", kHatKeys[i]);
        }
    }
    result.text = ini.text();
    return result;
}

WheelSwitch shifterModeSwitch(const bool sequential) {
    return {"g25", "shifter", sequential ? "sequential" : "h_pattern"};
}

WheelSwitch forceSwitch(const bool on) { return {"tm_rgt", "force", on ? "on" : "off"}; }

std::string withSwitch(const std::string_view base, const WheelSwitch& set) {
    IniEditor ini(base);
    ini.set(set.section, set.key, set.value);
    return ini.text();
}

}  // namespace wheelbri
