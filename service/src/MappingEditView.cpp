// SPDX-License-Identifier: GPL-3.0-or-later
#include "MappingEditView.hpp"
#include "MappingEditViewParts.hpp"
#include "UiStyle.hpp"
#include "GameWatch.hpp"
#include "HoverText.hpp"

#include "Platform.hpp"
#include "ServiceLogging.hpp"
#include "Version.hpp"

#include "wheelbri/AutoMap.hpp"
#include "wheelbri/AxisTuning.hpp"
#include "wheelbri/AntiDeadZone.hpp"
#include "wheelbri/CentringSpring.hpp"
#include "wheelbri/ConfigLibrary.hpp"
#include "wheelbri/DeviceMatch.hpp"
#include "wheelbri/EmulatorConfig.hpp"
#include "wheelbri/FileText.hpp"
#include "wheelbri/GameProfiles.hpp"
#include "wheelbri/GameRotation.hpp"
#include "wheelbri/GameSettings.hpp"
#include "wheelbri/GameTab.hpp"
#include "wheelbri/GameTuning.hpp"
#include "wheelbri/IniDocument.hpp"
#include "wheelbri/Logging.hpp"

#include <algorithm>
#include <array>
#include <cctype>
#include <charconv>
#include <chrono>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <span>
#include <utility>
#include <vector>

namespace wheelbri::service {

using namespace editview;

namespace {

// The most the Target's wheel turns (maxRotationDeg), kept for the last Target asked: drawn every frame, so not
// worked out again each time. The window's thread only.
float targetMaxDeg(const std::string& target) {
    static std::string lastTarget;
    static float lastMax = 0.0F;
    if (lastMax == 0.0F || target != lastTarget) {
        lastTarget = target;
        lastMax = maxRotationDeg(target);
    }
    return lastMax;
}

// The steering rotation slider: 90 to the most the Target's wheel turns.
SliderRange rotationSlider(const std::string& target) {
    return {kSliderMinDeg, std::max(kSliderMinDeg, targetMaxDeg(target)), kSliderStepDeg};
}

}  // namespace

MappingEditView::MappingEditView(ui::UiWindow& window, std::filesystem::path rigsFolder, std::filesystem::path stateFile,
                                 ConfigPicker& picker)
    : window_(window), rigsFolder_(std::move(rigsFolder)), stateFile_(std::move(stateFile)), picker_(picker) {}

std::optional<std::filesystem::path> MappingEditView::pickFile(const std::string& title,
                                                              const std::filesystem::path& folder,
                                                              const std::string& fileName) const {
    return system_.pickFile ? system_.pickFile(title, folder, fileName) : platform::pickFile(title, folder, fileName);
}

bool MappingEditView::canPickFile() const { return system_.canPickFile ? system_.canPickFile() : platform::canPickFile(); }

std::filesystem::path MappingEditView::documentsFolder() const {
    return system_.documentsFolder ? system_.documentsFolder() : platform::documentsFolder();
}

std::optional<std::vector<RunningProgram>> MappingEditView::runningPrograms() const {
    return system_.runningPrograms ? system_.runningPrograms() : platform::runningPrograms();
}

std::uint64_t MappingEditView::nowMs() const { return system_.nowMs ? system_.nowMs() : platform::nowMs(); }

// --- state ----------------------------------------------------------------------------------------------------

void MappingEditView::update() {
    if (picker_.changes() != seenChanges_ || picker_.selected() != path_) {
        seenChanges_ = picker_.changes();
        load();
        return;
    }
    if (devicesReadMs_ == 0 || nowMs() - devicesReadMs_ >= kDevicesEveryMs) {
        refreshDevices();   // the names and the devices the sources are picked from
    }
}

void MappingEditView::refreshDevices() {
    // The active rig, read again now and then: the Wheel setup tab may just have saved it, or picked another.
    rigName_ = readAppSetting(stateFile_, "rig");
    std::vector<std::string> errors;
    rig_ = rigName_.empty() ? Rig{} : readRig(rigsFolder_, rigName_, errors).value_or(Rig{});
    devices_.clear();
    for (const RigDevice& device : rig_.devices) devices_.push_back(wheelbri::labelsOf(device));
    devicesReadMs_ = nowMs();
    // What the Rig maps by itself follows it: another "It is" shows at once (it is never a line of the file).
    if (loaded_ && profile_ != nullptr) {
        rigNotices_ = followRig(saved_, rig_, *profile_);
        (void)followRig(edit_, rig_, *profile_);
    }
}

void MappingEditView::load() {
    notSaved_.reset();
    mode_ = Mode::Idle;
    field_ = Field::None;
    dragging_ = false;
    thresholdDragging_ = false;
    path_ = picker_.selected();
    loaded_ = false;
    profile_.reset();
    builtIn_ = picker_.builtIn();
    refreshDevices();
    if (path_.empty()) {
        status_ = std::string("No config: config/") + picker_.builtInName() +
                  " is not next to the program.";
        statusError_ = true;
        return;
    }
    fileText_ = readFile(path_);
    if (fileText_.empty()) {
        status_ = "Cannot read " + path_;
        statusError_ = true;
        WE_LOG_WARN(log(), "mapping: cannot read {}", path_);
        return;
    }
    const auto parsed = IniDocument::parse(fileText_);
    reloadGames();
    const auto result = loadEmulatorConfig(parsed.document, userGames_);
    targetName_ = result.config.targetProfile.empty() ? std::string("g920") : result.config.targetProfile;
    profile_ = makeProfile(result.config.targetProfile);
    if (profile_ == nullptr) profile_ = makeProfile("g920");
    saved_ = mappingModel(result.config);
    // The order is the top row's (each has its own file; WheelBri's default serves both): saved with the mapping.
    if (profile_->hasNativeButtonOrder()) saved_.buttonOrder = picker_.buttonOrder();
    rigNotices_ = followRig(saved_, rig_, *profile_);
    edit_ = saved_;
    readRenumbered();
    loaded_ = true;
    if (!parsed.errors.empty() || !result.errors.empty()) {
        status_ = "The config has problems (Start lists them): " +
                  (parsed.errors.empty() ? result.errors.front() : parsed.errors.front());
        statusError_ = true;
    } else {
        status_.clear();   // which mapping it is: the hover text of the top row (custom, Default)
        statusError_ = false;
    }
    if (!statusError_ && !rigNotices_.empty()) {
        status_ = "From the Rig: " + rigNotices_.front() +
                   (rigNotices_.size() > 1 ? " (+" + std::to_string(rigNotices_.size() - 1) + " more)" : "") + ".";
    }
    WE_LOG_INFO(log(), "mapping: editing {}", path_);
}

void MappingEditView::save() {
    if (!loaded_) return;
    // A control is used once: as one input's role assignment or as one button's secondary.
    if (profile_ != nullptr) {
        if (const std::vector<std::string> twice = controlsUsedTwice(edit_, *profile_); !twice.empty()) {
            status_ = "Not saved: a control is used twice (red in its picker): " + twice.front() +
                      (twice.size() > 1 ? " (+" + std::to_string(twice.size() - 1) + " more)" : "") + ".";
            statusError_ = true;
            for (const std::string& line : twice) WE_LOG_INFO(log(), "mapping: used twice: {}", line);
            return;
        }
    }
    const MappingWriteResult written = writeMapping(fileText_, edit_);
    if (!written.error.empty()) {
        status_ = "Not saved: " + written.error + ".";
        statusError_ = true;
        return;
    }
    // The built-in default stays as it is: the user's mapping goes to their own file (made from it).
    const std::filesystem::path target = builtIn_ ? picker_.ownPath() : std::filesystem::path(path_);
    std::error_code ec;
    std::filesystem::create_directories(target.parent_path(), ec);
    std::string text;
    if (builtIn_) {
        text = std::string("; WheelBri: your own mapping for the ") +
               ConfigPicker::targetName(picker_.target()) +
               (picker_.buttonOrder() == ButtonOrder::Native ? " with Native button order" : "") +
               ", both modes (written by the Mapping tab; Default deletes it)\r\n";
    }
    text += written.text;
    // Written next to it and then swapped in, so a full disk or a crash never leaves half a mapping.
    if (!writeFileReplacing(target, text)) {
        status_ = "Could not write " + pathToUtf8(target);
        statusError_ = true;
        WE_LOG_ERROR(log(), "mapping: {}", status_);
        return;
    }
    WE_LOG_INFO(log(), "mapping: saved {}", pathToUtf8(target));
    if (builtIn_) {
        // Start uses the own file from now on; a session that started on the default follows it too (runLoop).
        const bool followed = inUseNow();
        picker_.refresh();
        update();
        if (followed) {
            sessionPath_ = path_;
            sessionBuiltIn_ = builtIn_;
        }
    } else {
        fileText_ = written.text;
        dropChangedRenumbered(saved_, edit_);
        saved_ = edit_;
    }
    status_ = "Saved. The next Start uses it.";
    statusError_ = false;
    toast_ = page_ == Page::Games ? std::string() : "Mapping saved";   // the Games page says its own
}

bool MappingEditView::isGearButton(const std::size_t b) const {
    if (profile_ == nullptr) return false;
    for (std::size_t g = 0; g < kGearCount; ++g) {
        if (profile_->gearButton(g) == static_cast<int>(b)) return true;
    }
    return false;
}

bool MappingEditView::sequentialShown() const {
    return profile_ != nullptr && profile_->sequentialButtons().has_value() && edit_.g25Sequential;
}

void MappingEditView::setShifterModeFromWheel(const bool sequential) {
    saveSwitchFromWheel([sequential](MappingModel& m) { m.g25Sequential = sequential; },
                        shifterModeSwitch(sequential), sequential ? "Shifter: sequential" : "Shifter: H-pattern");
}

void MappingEditView::setForceFromWheel(const bool on) {
    saveSwitchFromWheel([on](MappingModel& m) { m.rgtForceOn = on; }, forceSwitch(on),
                        on ? "Centring spring: on" : "Centring spring: off");
}

std::string MappingEditView::useTargetSettings(const TargetSettings& settings) {
    update();   // the picker's file
    if (!loaded_) return status_;
    if (settings.steeringRotationDeg) edit_.steeringRotationDeg = *settings.steeringRotationDeg;
    if (settings.combinedPedals) edit_.combinedPedals = *settings.combinedPedals;
    if (settings.centringSpringPercent) edit_.centringSpringPercent = *settings.centringSpringPercent;
    if (settings.g25Sequential) edit_.g25Sequential = *settings.g25Sequential;
    if (settings.tmxPedalsSwapped) edit_.tmxPedalsSwapped = *settings.tmxPedalsSwapped;
    if (settings.rgt) edit_.rgt = *settings.rgt;
    autoSave();   // nothing when they are so already
    return dirty() ? status_ : std::string();
}

std::string MappingEditView::settingsSummary() const {
    using Target = ConfigPicker::Target;
    const Target target = picker_.target();
    std::string text = std::string("Target ") + ConfigPicker::targetName(target) + ", Mode " +
                       ConfigPicker::wayName(picker_.way());
    if (!loaded_ || profile_ == nullptr) return text;
    text += ", Steering rotation " + tuning::formatNumber(saved_.steeringRotationDeg);
    if (target != Target::RGT) text += std::string(", Combined pedals ") + (saved_.combinedPedals ? "on" : "off");
    if (profile_->identity().centringSpring) {
        text += ", Centring spring " + tuning::formatNumber(saved_.centringSpringPercent) + "%";
    }
    if (ConfigPicker::hasButtonOrders(target)) {
        text += std::string(", Button order ") + (picker_.buttonOrder() == ButtonOrder::Native ? "Native" : "Logitech");
    }
    if (profile_->sequentialButtons()) {
        text += std::string(", Shifter mode ") + (saved_.g25Sequential ? "Sequential" : "H-pattern");
    }
    if (ConfigPicker::hasTrueForce(target)) {
        text += std::string(", TrueForce ") + (picker_.trueForceAtStart() ? "on" : "off");
    }
    if (target == Target::RGT) {
        text += saved_.rgt.pedalSet == RgtPedalSet::Clutch
                    ? std::string(", Pedals clutch")
                    : ", Pedals levers on " + std::to_string(static_cast<int>(saved_.rgt.axes)) + " axes";
    }
    if (target == Target::TMX) text += std::string(", Pedals ") + (saved_.tmxPedalsSwapped ? "swapped" : "normal");
    return text;
}

void MappingEditView::saveSwitchFromWheel(const std::function<void(MappingModel&)>& set, const WheelSwitch& line,
                                          const std::string& toast) {
    if (loaded_ && inUseNow()) {
        MappingModel wanted = saved_;
        set(wanted);
        MappingModel pending = edit_;
        set(pending);
        if (wanted == saved_ && pending == edit_) return;   // already so
        // As saveGameValues: only this one setting is saved, the page's other unsaved changes stay unsaved.
        edit_ = std::move(wanted);
        save();
        edit_ = std::move(pending);
        if (!statusError_) toast_ = toast;
        WE_LOG_INFO(log(), "wheel switch: [{}] {} = {}{}", line.section, line.key, line.value,
                    statusError_ ? " (not saved: " + status_ + ")" : std::string());
        return;
    }
    if (sessionPath_.empty() || sessionBuiltIn_) {
        WE_LOG_WARN(log(), "wheel switch: [{}] {} = {} not saved: the session runs WheelBri's default mapping",
                    line.section, line.key, line.value);
        return;
    }
    const std::filesystem::path path = pathFromUtf8(sessionPath_);
    const std::optional<std::string> text = readFileText(path);
    if (!text || !writeFileReplacing(path, withSwitch(*text, line))) {
        WE_LOG_WARN(log(), "wheel switch: cannot save [{}] {} = {} in {}", line.section, line.key, line.value,
                    sessionPath_);
        return;
    }
    WE_LOG_INFO(log(), "wheel switch: [{}] {} = {} saved in {}", line.section, line.key, line.value, sessionPath_);
}

void MappingEditView::autoSave() {
    if (!loaded_ || !dirty()) return;   // while a session runs too: it takes the mapping at once (LiveMapping.hpp)
    if (field_ != Field::None || dragging_ || thresholdDragging_ || mode_ != Mode::Idle) return;   // not done yet
    if (notSaved_ && *notSaved_ == edit_) return;                           // said why already: not again
    save();
    if (statusError_ || dirty()) {   // not saved (or read back differently): not tried again until the next change
        notSaved_ = edit_;
        return;
    }
    notSaved_.reset();
    toast_.clear();   // every change saves: no message for each
    status_ = inUseNow() ? "Saved: in use now." : locked_ ? "Saved. The next Start uses it." : "Saved. Start uses it.";
}

std::string MappingEditView::saveStateText(const std::string& target) const {
    if (dirty()) {
        // The status says why ("Not saved: a control is used twice ..."), when it has.
        return (statusError_ && !status_.empty() ? status_ : std::string("Not saved.")) +
               " Change it again, or press Default.";
    }
    return builtIn_ ? "WheelBri's default mapping for the " + target + ", saved."
                    : "Your own mapping for the " + target + ", saved. Default goes back to WheelBri's.";
}

bool MappingEditView::gameValuesChanged() const {
    return edit_.gameRotations != saved_.gameRotations || edit_.gameSettings != saved_.gameSettings ||
           edit_.gameTunings != saved_.gameTunings;
}

// The Games page has no Save: its values are saved as they change, and only they (the Mapping tab's unsaved
// changes stay unsaved, still there to Save or Revert).
void MappingEditView::saveGameValues() {
    MappingModel pending = edit_;
    edit_ = saved_;
    edit_.gameRotations = pending.gameRotations;
    edit_.gameSettings = pending.gameSettings;
    edit_.gameTunings = pending.gameTunings;
    save();   // saved_ is then this (or read again from the user's own file, made from the default)
    if (statusError_) {
        // Not saved: the value goes back to the saved one (not tried again every frame), and the page says why.
        pending.gameRotations = saved_.gameRotations;
        pending.gameSettings = saved_.gameSettings;
        pending.gameTunings = saved_.gameTunings;
    } else {
        status_ = inUseNow() ? "Saved: in use now." : "Saved. The next Start uses it.";
        toast_ = inUseNow() ? "Saved: in use now" : "Saved";
    }
    edit_ = std::move(pending);
}

void MappingEditView::readRenumbered() {
    renumbered_.clear();
    if (profile_ == nullptr || !profile_->hasNativeButtonOrder() || picker_.buttonOrder() != ButtonOrder::Native) {
        return;
    }
    const std::string key = ConfigPicker::renumberedKey(picker_.target());
    const std::string kept = readAppSetting(stateFile_, key);
    if (kept == "pending") {
        // Just copied: every button the copy maps, whose number the game sees changed with the order.
        for (std::size_t b = 0; b < profile_->buttonCount() && b < edit_.buttons.size(); ++b) {
            const bool mapped = edit_.buttons[b].mapped() || !edit_.secondaries[b].empty();
            if (mapped && gameButtonNumber(*profile_, ButtonOrder::Driver, b) !=
                              gameButtonNumber(*profile_, ButtonOrder::Native, b)) {
                renumbered_.push_back(b);
            }
        }
        writeRenumbered();
        return;
    }
    std::size_t at = 0;
    while (at < kept.size()) {
        const std::size_t end = std::min(kept.find(',', at), kept.size());
        std::size_t b = 0;
        const char* const first = kept.data() + at;
        const char* const last = kept.data() + end;
        const auto [stop, error] = std::from_chars(first, last, b);
        if (error == std::errc() && stop == last && b < profile_->buttonCount() && !renumbered(b)) {
            renumbered_.push_back(b);
        }
        at = end + 1;
    }
    std::sort(renumbered_.begin(), renumbered_.end());
}

void MappingEditView::writeRenumbered() {
    std::string list;
    for (const std::size_t b : renumbered_) list += (list.empty() ? "" : ",") + std::to_string(b);
    if (!writeAppSetting(stateFile_, ConfigPicker::renumberedKey(picker_.target()), list)) {
        WE_LOG_WARN(log(), "mapping: cannot save the marked buttons in {}", pathToUtf8(stateFile_));
    }
}

void MappingEditView::dropChangedRenumbered(const MappingModel& before, const MappingModel& after) {
    const auto changed = [&](const std::size_t b) {
        return before.buttons[b] != after.buttons[b] || before.secondaries[b] != after.secondaries[b];
    };
    const auto kept = std::remove_if(renumbered_.begin(), renumbered_.end(), changed);
    if (kept == renumbered_.end()) return;
    renumbered_.erase(kept, renumbered_.end());
    writeRenumbered();
}

bool MappingEditView::renumbered(const std::size_t b) const {
    return std::find(renumbered_.begin(), renumbered_.end(), b) != renumbered_.end();
}

void MappingEditView::dropOwnEdits() {
    std::string error;
    if (!picker_.dropOwnEdits(error)) {
        status_ = "Not dropped: " + error;
        statusError_ = true;
        return;
    }
    update();
    status_ = "Your own mapping is gone: WheelBri's default mapping again.";
    statusError_ = false;
    toast_ = "Back to WheelBri's mapping";
}

// --- devices and sources ---------------------------------------------------------------------------------------

bool MappingEditView::missing(const SourceRef& source, const bool axis) const {
    // The default mapping names controls of the rig it was made for; one this rig has not named stays mapped but
    // shows it (pick another, or name it in the Rig tab).
    if (!source.mapped() || rig_.devices.empty()) return false;
    const RigControl* const control = rigControl(source, axis);
    return control == nullptr || !control->defined();
}

const DeviceLabels* MappingEditView::wheelLabels() const {
    // No source_device (the built-in configs): the rig's wheel, as a session takes it.
    std::optional<DeviceId> exact = parseDeviceId(edit_.sourceDevice);
    if (edit_.sourceDevice.empty()) {
        const RigDevice* wheel = rig_.wheel();
        if (wheel == nullptr && !rig_.devices.empty()) wheel = &rig_.devices.front();
        if (wheel == nullptr) return nullptr;
        exact = wheel->id;
    }
    for (const DeviceLabels& labels : devices_) {
        if (exact ? idOf(labels) == *exact
                  : deviceMatches(labels.name, labels.vendorId, labels.productId, edit_.sourceDevice)) {
            return &labels;
        }
    }
    return nullptr;
}

const DeviceLabels* MappingEditView::labelsOf(const SourceRef& source) const {
    if (source.device.empty()) return wheelLabels();
    for (const DeviceLabels& labels : devices_) {
        if (idOf(labels) == source.device) return &labels;
    }
    return nullptr;
}

const RigControl* MappingEditView::rigControl(const SourceRef& source, const bool axis) const {
    const DeviceLabels* const labels = labelsOf(source);
    if (labels == nullptr || !source.mapped()) return nullptr;
    const RigDevice* const device = rig_.find(DeviceId{labels->vendorId, labels->productId});
    const auto index = static_cast<std::size_t>(source.index);
    if (device == nullptr || index >= (axis ? device->axes.size() : device->buttons.size())) return nullptr;
    return axis ? &device->axes[index] : &device->buttons[index];
}

std::string MappingEditView::deviceText(const SourceRef& source) const {
    const DeviceLabels* const labels = labelsOf(source);
    return labels != nullptr       ? deviceName(*labels)
           : source.device.empty() ? std::string("the wheel")
                                   : deviceId(source.device.vendorId, source.device.productId);
}

int MappingEditView::gameNumber(const std::size_t b) const {
    return gameButtonNumber(*profile_, edit_.buttonOrder, b);
}

std::string MappingEditView::describe(const SourceRef& source, const bool axis) const {
    if (!source.mapped()) return "(nothing)";
    const std::string number = (axis ? "axis " : "button ") + std::to_string(source.index);
    // "Pedals: Gas": the control's name; its number when it has none.
    const RigControl* const control = rigControl(source, axis);
    std::string name = control != nullptr ? controlName(*control) : std::string();
    if (name.empty()) name = number;
    if (missing(source, axis)) name += "  (not in the rig)";
    return fit(deviceText(source), 20) + ": " + name;
}

std::string MappingEditView::describeFull(const SourceRef& source, const bool axis) const {
    if (!source.mapped()) return {};
    // "Moza R3: 'A', button 0": the hover text, with what the short form leaves out.
    std::string text = deviceText(source) + ": ";
    const std::string number = (axis ? "axis " : "button ") + std::to_string(source.index);
    const RigControl* const control = rigControl(source, axis);
    text += control != nullptr && !control->label.empty() ? "'" + control->label + "', " + number : number;
    if (missing(source, axis)) text += ", not in the rig";
    return text;
}

SourceRef& MappingEditView::slot(const Slot kind, const std::size_t index) {
    switch (kind) {
        case Slot::Axis: return edit_.axes[index];
        case Slot::Hat: return edit_.hat[index];
        case Slot::Button:
        case Slot::GameButton: break;   // GameButton: pickedSource / setPicked
    }
    return edit_.buttons[index];
}

bool MappingEditView::followsRig(const Slot kind, const std::size_t index) const {
    if (!edit_.fromRig) return false;
    const AutoInputs& autos = edit_.autoInputs;
    switch (kind) {
        case Slot::Axis: return index < autos.axes.size() && autos.axes[index];
        case Slot::Hat: return index < autos.hat.size() && autos.hat[index];
        case Slot::Button: return index < autos.buttons.size() && autos.buttons[index];
        case Slot::GameButton: break;
    }
    return false;
}

// --- input -------------------------------------------------------------------------------------------------------

bool MappingEditView::inUseNow() const { return locked_ && path_ == sessionPath_; }

void MappingEditView::setLocked(const bool locked) {
    // Called every frame. A session that starts ends what the Mapping tab was editing; the Games page's values
    // stay editable while it runs (live tuning).
    if (locked && !locked_) {
        sessionPath_ = path_;   // the mapping the session reads its per-game values from
        sessionBuiltIn_ = builtIn_;
        if (page_ != Page::Games) field_ = Field::None;
        dragging_ = false;
        thresholdDragging_ = false;
        if (pickKind_ != Slot::GameButton && mode_ != Mode::AddButton) mode_ = Mode::Idle;
    }
    locked_ = locked;
}

void MappingEditView::onClick(const float x, const float y) {
    // A click anywhere ends the typing first (the value if it is usable; otherwise the status says why), then acts.
    if (field_ != Field::None) {
        commitTyping();
        field_ = Field::None;
    }
    clickX_ = x;
    // A press on the scroll bar: on the thumb it is taken where pressed; elsewhere on the track the thumb jumps there
    // (centred on the mouse). Either way the drag goes on while the button is held (onPointer).
    if (mode_ == Mode::Idle && page_ == Page::Mapping && bar_.shown && x >= bar_.x - 3 && x < bar_.x + bar_.w + 3 &&
        y >= bar_.y && y < bar_.y + bar_.h) {
        const float offset = y - (bar_.y + bar_.thumbStart);
        barGrab_ = offset >= 0 && offset < bar_.thumbSize ? offset : bar_.thumbSize / 2;
        barDragging_ = true;
        dragBarTo(y);
        return;
    }
    // The Target and Mode row at the top: the Mapping page's only (the Games page shows them, never changes
    // them), and never while a session runs.
    if (mode_ == Mode::Idle && page_ == Page::Mapping && !locked_ && picker_.onClick(x, y)) return;
    (void)hits_.dispatch(x, y);
}

void MappingEditView::onKey(const char key) {
    if (scrollKey(key)) {   // the Mapping page, while nothing is typed or picked
        if (mode_ != Mode::Idle || page_ != Page::Mapping || field_ != Field::None) return;
        const float page = (viewBottom_ - viewTop_) * 0.9F;
        if (key == ui::kPageDown) scrollBy(page);
        if (key == ui::kPageUp) scrollBy(-page);
        if (key == ui::kDown) scrollBy(kScrollStep);
        if (key == ui::kUp) scrollBy(-kScrollStep);
        if (key == ui::kHome) scrollBy(-scrollMost_ - 1);
        if (key == ui::kEnd) scrollBy(scrollMost_ + 1);
        return;
    }
    if (key != ui::kEscape) return;
    if (field_ != Field::None) {
        field_ = Field::None;   // Escape while typing: drop what was typed
        return;
    }
    if ((mode_ == Mode::PickAlt || mode_ == Mode::Pick) && !findText_.empty()) {
        findText_.clear();   // the find box first, then the popup
        listScroll_ = 0;
        return;
    }
    if (mode_ == Mode::PickAlt) {
        closeAltPicker();
        return;
    }
    mode_ = Mode::Idle;
}

void MappingEditView::onText(const std::string& text) {
    if (field_ == Field::None && (mode_ == Mode::PickAlt || mode_ == Mode::Pick)) {
        // The secondary popup's find box: printable characters, Backspace; Enter does nothing.
        for (const char c : text) {
            if (c == ui::kBackspace) {
                if (!findText_.empty()) findText_.pop_back();
            } else if (c >= ' ' && c <= '~' && findText_.size() < 24) {
                findText_ += c;
            }
        }
        listScroll_ = 0;
        return;
    }
    if (field_ == Field::None) return;
    for (const char c : text) {
        if (c == ui::kBackspace) {
            if (!typed_.empty()) typed_.pop_back();
        } else if (c == ui::kEnter) {
            if (commitTyping()) field_ = Field::None;   // not usable: keep typing, the status says why
            return;
        } else if (((c >= '0' && c <= '9') || c == '.' || c == '%' || c == ' ' ||
                    ((field_ == Field::PerGame || field_ == Field::GameSteering) &&
                     (c == '/' || c == 'o' || c == 'f' || c == 'O' || c == 'F'))) &&
                   typed_.size() < kMaxTyped) {
            typed_ += c;
        }
    }
}

void MappingEditView::onPointer(const float x, const float y, const bool leftDown) {
    if (barDragging_) {   // the Mapping page's scroll bar: the page follows it until it is let go
        if (!leftDown || mode_ != Mode::Idle || page_ != Page::Mapping) {
            barDragging_ = false;
            return;
        }
        dragBarTo(y);
        return;
    }
    if (listDragging_) {   // the Games list's bar: the list follows it, and keeps its width once it is let go
        if (leftDown && page_ == Page::Games) {
            const float width = std::clamp(x - listGrab_, kGameListMinW, maxGameListW());
            if (width != gameListW_) gripPressMs_ = 0;   // moved: a drag, not the first press of a double-click
            gameListW_ = width;
            return;
        }
        listDragging_ = false;
        keepListWidth();
        return;
    }
    if (thresholdDragging_) {
        if (!leftDown || mode_ != Mode::PickAlt) {
            thresholdDragging_ = false;
            return;
        }
        setThresholdFromX(x);
        return;
    }
    if (!dragging_) return;
    if (!leftDown || mode_ != Mode::Idle) {
        dragging_ = false;
        return;
    }
    setSliderFromX(x);
}

void MappingEditView::scrollBy(const float pixels) { scroll_ = std::clamp(scroll_ + pixels, 0.0F, scrollMost_); }

void MappingEditView::dragBarTo(const float y) {
    // The thumb's start follows the mouse (less where it was taken); its place along the free track is the scroll.
    if (!bar_.shown) return;
    const float free = std::max(1.0F, bar_.h - bar_.thumbSize);
    scroll_ = std::clamp((y - barGrab_ - bar_.y) / free, 0.0F, 1.0F) * scrollMost_;
}

void MappingEditView::setSliderFromX(const float x) {
    float* const value = dragSlider_ == Slider::Rotation         ? &edit_.steeringRotationDeg
                         : dragSlider_ == Slider::CentringSpring ? &edit_.centringSpringPercent
                         : dragSlider_ == Slider::AntiDeadZone   ? &edit_.antiDeadZonePercent
                                                                 : nullptr;
    if (value == nullptr) return;
    const SliderRange range = dragSlider_ == Slider::Rotation         ? rotationSlider(targetName_)
                              : dragSlider_ == Slider::CentringSpring ? kCentringSpringSlider
                                                                      : kAntiDeadZoneSlider;
    const float t = std::clamp((x - dragSliderX_) / dragSliderW_, 0.0F, 1.0F);
    const float raw = range.min + t * (range.max - range.min);
    *value = std::clamp(std::round(raw / range.step) * range.step, range.min, range.max);
}

void MappingEditView::drawSlider(const Slider which, const float x, const float y, const float w, const float value,
                                 const bool changed, const bool enabled) {
    const SliderRange range = which == Slider::Rotation         ? rotationSlider(targetName_)
                              : which == Slider::CentringSpring ? kCentringSpringSlider
                                                                : kAntiDeadZoneSlider;
    const float shown = std::clamp(value, range.min, range.max);
    const float filled = (shown - range.min) / (range.max - range.min) * w;
    window_.fill(x, y + 6, w, 4, kStripe);
    window_.fill(x, y + 6, filled, 4, kHeading);
    window_.fill(x + filled - 3, y + 1, 6, 14, enabled ? kText : kDim);
    window_.outline(x, y + 6, w, 4, changed ? kMine : kPanel);
    if (!enabled) return;
    hit(x - 4, y, w + 8, 16, [this, which, x, w] {
        dragSlider_ = which;
        dragSliderX_ = x;
        dragSliderW_ = std::max(1.0F, w);
        setSliderFromX(clickX_);   // the press sets it; holding the button drags it (onPointer)
        dragging_ = true;
    });
}

ButtonRef* MappingEditView::axisSecondary(const std::size_t index) {
    if (pickIndex_ >= edit_.secondaries.size()) return nullptr;
    std::vector<ButtonRef>& list = altList();
    return index < list.size() && list[index].axis ? &list[index] : nullptr;
}

void MappingEditView::setThresholdFromX(const float x) {
    ButtonRef* const focused = axisSecondary(altFocus_);
    if (focused == nullptr) return;
    const float t = std::clamp((x - thresholdSliderX_) / thresholdSliderW_, 0.0F, 1.0F);
    focused->threshold = std::round(t * 100.0F) / 100.0F;
}

std::string MappingEditView::fieldText(const Field field, const std::size_t index) const {
    switch (field) {
        case Field::PerGame:
        case Field::GameSteering: {
            // The rotation the game is played with: its own, else the Mapping tab's (one value, two places).
            const std::span<const GameProfile> games = games_;
            if (index >= games.size()) return {};
            return degrees(rotationWhileRunning(games[index], edit_.gameRotations,
                                                profileFitsTarget(games[index], targetName_))
                               .value_or(edit_.steeringRotationDeg));
        }
        case Field::GameSetting: {
            const std::span<const GameProfile> games = games_;
            const std::size_t g = index / kMaxGameSettings;
            const std::size_t s = index % kMaxGameSettings;
            if (g >= games.size() || s >= games[g].settings.size()) return {};
            const std::optional<float> value = gameSettingValue(games[g], games[g].settings[s], edit_.gameSettings);
            return value ? tuning::formatNumber(*value, 2) : std::string();
        }
        case Field::Rotation: return degrees(edit_.steeringRotationDeg);
        case Field::CentringSpring: return tuning::formatNumber(edit_.centringSpringPercent);
        case Field::AntiDeadZone: return tuning::formatNumber(edit_.antiDeadZonePercent);
        case Field::GameAntiDeadZone: {
            const std::span<const GameProfile> games = games_;
            if (index >= games.size()) return {};
            return tuning::formatNumber(antiDeadZoneWhileRunning(games[index]));
        }
        case Field::Threshold: {
            const ButtonRef* const focused = const_cast<MappingEditView*>(this)->axisSecondary(index);
            return focused != nullptr ? tuning::formatNumber(focused->threshold * 100.0F) : std::string();
        }
        case Field::None: break;
    }
    return {};
}

void MappingEditView::startTyping(const Field field, const std::size_t index) {
    if (!editable()) return;
    field_ = field;
    fieldIndex_ = index;
    typed_ = fieldText(field, index);
}

bool MappingEditView::commitTyping() {
    if (field_ == Field::None) return true;
    const std::optional<float> number = tuning::parseNumber(typed_);
    std::string problem;
    if (field_ == Field::PerGame || field_ == Field::GameSteering) {
        // "180" or "off" for one game: Mapping's and Game config's steering rotation are the same value.
        const std::span<const GameProfile> games = games_;
        const std::optional<GameRotationOverride> parsed = parseGameRotation(typed_);
        const float maxDeg = targetMaxDeg(targetName_);
        if (!parsed || (!parsed->off && parsed->deg > maxDeg)) {
            problem = "'" + typed_ + "': expected degrees (180) or off; from " +
                      tuning::formatNumber(tuning::kMinRotationDeg) + " to " + tuning::formatNumber(maxDeg);
        } else if (fieldIndex_ < games.size()) {
            edit_.gameRotations[games[fieldIndex_].id] = *parsed;
        }
    } else if (field_ == Field::GameSetting) {
        // A game's own setting: 0 to 1, as the game keeps it.
        const std::span<const GameProfile> games = games_;
        const std::size_t g = fieldIndex_ / kMaxGameSettings;
        const std::size_t s = fieldIndex_ % kMaxGameSettings;
        if (!number || *number < kGameSettingMin || *number > kGameSettingMax) {
            problem = "'" + typed_ + "': expected a number from " + tuning::formatNumber(kGameSettingMin) + " to " +
                      tuning::formatNumber(kGameSettingMax);
        } else if (g < games.size() && s < games[g].settings.size()) {
            edit_.gameSettings[games[g].id][games[g].settings[s].id] = *number;
        }
    } else if (!number) {
        problem = "'" + typed_ + "' is not a number";
    } else {
        const float value = *number;
        switch (field_) {
            case Field::Rotation:
                problem = tuning::rotationProblem(value, targetMaxDeg(targetName_));
                if (problem.empty()) edit_.steeringRotationDeg = value;
                break;
            case Field::CentringSpring:
                if (value < 0.0F || value > kCentringSpringMaxPercent) {
                    problem = "the centring spring goes from 0 (off) to " +
                              tuning::formatNumber(kCentringSpringMaxPercent) + "%";
                } else {
                    edit_.centringSpringPercent = std::round(value);   // whole percent, as Logitech's slider
                }
                break;
            case Field::AntiDeadZone:
            case Field::GameAntiDeadZone: {
                const std::span<const GameProfile> games = games_;
                if (!antiDeadZoneUsable(value)) {
                    problem = "the anti-dead zone goes from 0 (off) to " +
                              tuning::formatNumber(kAntiDeadZoneMaxPercent) + "%";
                } else if (field_ == Field::AntiDeadZone) {
                    edit_.antiDeadZonePercent = std::round(value * 10.0F) / 10.0F;
                } else if (fieldIndex_ < games.size()) {
                    tuningFor(games[fieldIndex_].id).antiDeadZonePercent = std::round(value * 10.0F) / 10.0F;
                }
                break;
            }
            case Field::Threshold:
                // The whole travel, in whole percent (as the slider sets it).
                if (!(value >= kMinButtonThreshold * 100.0F && value <= kMaxButtonThreshold * 100.0F)) {
                    problem = "an axis presses a button from 0% (as soon as it moves) to 100% (at its end)";
                } else if (ButtonRef* const focused = axisSecondary(fieldIndex_)) {
                    focused->threshold = std::round(value) / 100.0F;
                }
                break;
            case Field::PerGame:
            case Field::GameSteering:
            case Field::GameSetting:
            case Field::None: break;
        }
    }
    if (!problem.empty()) {
        status_ = "Not changed: " + problem + ".";
        statusError_ = true;
        return false;
    }
    if (statusError_) status_.clear();   // the last typing's complaint is answered
    statusError_ = false;
    return true;
}

// --- drawing ----------------------------------------------------------------------------------------------------

void MappingEditView::hit(const float x, const float y, const float w, const float h, std::function<void()> action) {
    hits_.add(x, y, w, h, std::move(action));
}

float MappingEditView::button(const float x, const float y, const std::string& label, std::function<void()> action,
                              const bool on, const bool enabled, const float width) {
    const float w = width > 0 ? width : static_cast<float>(label.size()) * ui::kCharWidth + 14;
    style::button(window_, x, y, w, 16, label, on, enabled);
    if (enabled) hit(x, y, w, 16, std::move(action));
    return w;
}

void MappingEditView::drawField(const float x, const float y, const float w, const Field field,
                                const std::string& value, const bool changed, const std::size_t index) {
    const bool typing = field_ == field && fieldIndex_ == index;
    window_.fill(x, y, w, 16, kStripe);
    window_.outline(x, y, w, 16, typing ? kHeading : changed ? kMine : style::kFieldEdge);
    const auto chars = static_cast<std::size_t>((w - 12) / ui::kCharWidth);
    if (typing) {
        const std::string shown = typed_ + "_";
        window_.text(x + 6, y + 4, shown.size() > chars ? shown.substr(shown.size() - chars) : shown, kText);
    } else {
        window_.text(x + 6, y + 4, fit(value, chars), !editable() ? kDim : kText);
    }
    if (editable()) hit(x, y, w, 16, [this, field, index] { startTyping(field, index); });
}

void MappingEditView::drawSource(const float x, const float y, const float w, const Slot kind,
                                 const std::size_t index, const bool enabled) {
    const SourceRef& source = slot(kind, index);
    const bool changed = kind == Slot::Axis     ? source != saved_.axes[index]
                         : kind == Slot::Hat    ? source != saved_.hat[index]
                                                : source != saved_.buttons[index];
    // Used twice (an older mapping): red, and where in a tooltip (Save refuses it).
    const EntryState state =
        source.mapped() ? entryState({source, kind == Slot::Axis},
                                     {kind == Slot::Axis  ? ControlUse::Kind::Axis
                                      : kind == Slot::Hat ? ControlUse::Kind::Hat
                                                          : ControlUse::Kind::Button,
                                      index})
                        : EntryState{};
    window_.fill(x, y, w, 16, kStripe);
    window_.outline(x, y, w, 16, state.twice ? kWarning : changed ? kMine : style::kFieldEdge);
    // From the Rig (what the control "is"): RIG at the right; picking a source makes it the user's.
    const bool rigs = source.mapped() && followsRig(kind, index);
    if (state.twice) {
        tip(x, y, w, 16, state.tip);
    } else if (source.mapped()) {
        tip(x, y, w, 16, describeFull(source, kind == Slot::Axis) + (rigs ? ". From the Rig: what it is there" : ""));
    }
    constexpr std::string_view kRigTag = "RIG";
    const float tagW = rigs ? static_cast<float>(kRigTag.size() + 1) * ui::kCharWidth : 0.0F;
    if (rigs) window_.text(x + w - 6 - tagW + ui::kCharWidth, y + 4, std::string(kRigTag), kHeading);
    const float room = std::max(0.0F, w - 12 - tagW);
    const std::string text = describe(source, kind == Slot::Axis);
    // A button's secondaries share the field: its own text first, the chips what is left (at least a "+N" chip).
    const float chipsW =
        kind == Slot::Button
            ? std::min(chipsWidth(edit_.secondaries[index]), std::max(room - textWidth(text) - 8, 5 * ui::kCharWidth))
            : 0.0F;
    const auto chars = static_cast<std::size_t>(std::max(0.0F, room - (chipsW > 0 ? chipsW + 8 : 0.0F)) /
                                                ui::kCharWidth);
    const std::string shown = fit(text, chars);
    window_.text(x + 6, y + 4, shown,
                 !enabled                                 ? kDim
                 : missing(source, kind == Slot::Axis)    ? kCaution
                 : source.mapped()                        ? kText
                                                          : kDim);
    if (enabled) hit(x, y, w, 16, [this, kind, index] { openPicker(kind, index); });
    if (kind == Slot::Button) {
        const bool changed = edit_.secondaries[index] != saved_.secondaries[index];
        if (changed && !state.twice) window_.outline(x, y, w, 16, kMine);
        drawChips(x + 6 + textWidth(shown) + 8, y, chipsW, edit_.secondaries[index], index, false,
                  [this, index] { openAltPicker(index); });
    }
}

float MappingEditView::textWidth(const std::string& text) {
    return static_cast<float>(text.size()) * ui::kCharWidth;
}

float MappingEditView::chipsWidth(const std::vector<ButtonRef>& list) const {
    float w = 0;
    for (const ButtonRef& ref : list) w += textWidth("or " + shortAlt(ref)) + 8 + kChipGap;
    return w > 0 ? w - kChipGap : 0.0F;
}

void MappingEditView::drawChips(const float x, const float y, const float w, const std::vector<ButtonRef>& list,
                                const std::optional<std::size_t> twiceFor, const bool dim,
                                const std::function<void()>& action) {
    if (list.empty() || w <= 0) return;
    std::string all;
    for (const ButtonRef& ref : list) all += (all.empty() ? "" : ", ") + describeAlt(ref);
    const std::string tipText = "Also pressed by: " + all + (action ? ". Click to change." : ".");
    const auto chip = [&](const float at, const float chipW, const std::string& text, const ui::Colour colour,
                          const bool twice) {
        window_.fill(at, y + 2, chipW, 12, kPanel);
        if (twice) window_.outline(at, y + 2, chipW, 12, kWarning);
        window_.text(at + 4, y + 4, text, colour);
        tip(at, y, chipW, 16, (twice ? "Used twice (red in the picker). " : "") + tipText);
        if (action) hit(at, y, chipW, 16, action);
    };
    float at = x;
    for (std::size_t i = 0; i < list.size(); ++i) {
        const ButtonRef& ref = list[i];
        std::string text = "or " + shortAlt(ref);
        // What is left after this one: a "+N" chip for the rest when they do not all fit.
        const std::string rest = "+" + std::to_string(list.size() - i - 1);
        const float restW = i + 1 < list.size() ? textWidth(rest) + 8 + kChipGap : 0.0F;
        float chipW = textWidth(text) + 8;
        if (at + chipW + restW > x + w) {
            // Not whole: shortened if a few letters fit, else "+N" for this one and the rest.
            const float left = x + w - at - restW - 8;
            if (left >= 6 * ui::kCharWidth) {
                text = fit(text, static_cast<std::size_t>(left / ui::kCharWidth));
                chipW = textWidth(text) + 8;
            } else {
                const std::string more = "+" + std::to_string(list.size() - i);
                chip(at, textWidth(more) + 8, more, dim ? kDim : kText, false);
                return;
            }
        }
        const bool twice =
            twiceFor && entryState({ref.source, ref.axis}, ControlUse{ControlUse::Kind::Secondary, *twiceFor}).twice;
        chip(at, chipW, text, missing(ref.source, ref.axis) ? kCaution : dim ? kDim : kText, twice);
        at += chipW + kChipGap;
    }
}

bool MappingEditView::hovered(const float x, float y, const float w, float h) const {
    if (!hoverInside_ || !view_.apply(y, h)) return false;
    return hoverX_ >= x && hoverX_ < x + w && hoverY_ >= y && hoverY_ < y + h;
}

void MappingEditView::drawPlus(const float x, const float y, const std::size_t index) {
    const bool on = hovered(x, y, kPlusW, 16);
    window_.fill(x, y, kPlusW, 16, on ? kHeading : style::kHeadingTint);
    window_.outline(x, y, kPlusW, 16, kHeading);
    window_.heading(x + (kPlusW - ui::kCharWidth) / 2, y + 4, "+", on ? kDark : kHeading);   // bold
    const std::size_t count = edit_.secondaries[index].size();
    tip(x, y, kPlusW, 16,
        count == 0 ? std::string("Add a second control that activates it too")
                   : "Add another control that activates it too (" + std::to_string(count) + " of " +
                         std::to_string(MapperConfig::kMaxSecondaries) + ")");
    hit(x, y, kPlusW, 16, [this, index] { openAltPicker(index); });
}

void MappingEditView::draw() {
    hits_.clear();
    tips_.clear();
    picker_.clearLower();
    bar_.shown = false;
    if (page_ == Page::Mapping) autoSave();
    const std::string target = profile_ != nullptr ? profile_->identity().shortName
                                                   : std::string(ConfigPicker::targetName(picker_.target()));
    // The scrolled part first: the top rows below are drawn over what is scrolled up under them.
    if (page_ == Page::Mapping && loaded_) drawScrolled(28 + picker_.rowsHeight(), target);
    // The top row: the title left; the save state and Default right, Default next to the version (Version.hpp). The
    // second row: Target and Mode left.
    const float versionX = canvasW() - kVersionReserve;
    const float defaultX = versionX - 104;
    const float stateX = defaultX - 8 - style::kStateBoxWidth;
    // The Games page has neither: its subtitle reaches the version.
    const float titleEnd = page_ == Page::Games ? versionX : stateX;
    const auto subtitle = [&](const float x, const std::string& text, const ui::Colour colour = kDim) {
        window_.text(x, 4, fit(text, static_cast<std::size_t>(std::max(0.0F, (titleEnd - 12 - x) / ui::kCharWidth))),
                     colour);
    };
    if (page_ == Page::Games) {
        window_.text(4, 4, "GAMES", kHeading);
        subtitle(52, "every game: your own values for it and, for Mode Shim, its folder and the shim there");
    } else {
        window_.text(4, 4, "MAPPING", kHeading);
        // EDIT: this page changes the mapping, also while a session runs (each change in use at once,
        // LiveMapping.hpp); the Live tab shows it at work.
        window_.fill(66, 2, 40, 12, kPanel);
        window_.text(70, 4, "EDIT", kText);
        // No status line: whether it is saved is "saved" / "not saved" in the top row. Why a change was not taken
        // (red), or what the Rig could not map (amber), takes the subtitle's place; all of it in its hover text.
        std::string said;
        if (loaded_ && statusError_ && !status_.empty()) {
            said = status_;
        } else if (loaded_ && !rigNotices_.empty()) {
            said = "From the Rig: " + rigNotices_.front() +
                   (rigNotices_.size() > 1 ? " (+" + std::to_string(rigNotices_.size() - 1) + " more)" : "") + ".";
        }
        if (!said.empty()) {
            subtitle(114, said, statusError_ ? kWarning : kCaution);
            tip(110, 2, std::max(0.0F, titleEnd - 12 - 110), 12, said);
        } else {
            subtitle(114, !locked_     ? "what your controls do on the " + target
                          : inUseNow() ? "running: each change is in use at once (see it on Live, S)"
                                       : "running: changes are kept for the next Start");
        }
    }

    // The target (fixed inputs, picked with < >) and how it runs, the save state and Default: the Mapping tab's
    // alone. The Games page saves its own values as they change (saveGameValues).
    if (page_ == Page::Games) {
        // Which Target and Mode the values below are for (each target keeps its own): shown here, changed on the
        // Mapping tab only, and never from Start to Stop.
        const std::string target = ConfigPicker::targetName(picker_.target());
        const std::string way = ConfigPicker::wayName(picker_.way());
        window_.text(4, 22, "Target", kDim);
        window_.text(4 + 7 * ui::kCharWidth, 22, target, kHeading);
        const float modeX = 4 + static_cast<float>(8 + target.size()) * ui::kCharWidth + 16;
        window_.text(modeX, 22, "Mode", kDim);
        window_.text(modeX + 5 * ui::kCharWidth, 22, way, kHeading);
        const float noteX = modeX + static_cast<float>(6 + way.size()) * ui::kCharWidth + 16;
        // Hot swap (Mode Shim): the shims in the games' folders follow the Target as soon as it changes.
        const float swapW = 132;
        const float swapX = canvasW() - 4 - swapW;
        // What Stop does with the shims once the user said "Don't ask again" (App: the question at Stop), and the way
        // back to the question; left of Hot swap.
        float noteEnd = swapX;
        if (shims_ != nullptr && shims_->atStop() != ShimGamesView::AtStop::Ask) {
            const float askW = 96;
            const float askX = swapX - 8 - askW;
            const std::string said = shims_->atStop() == ShimGamesView::AtStop::Keep ? "At Stop: the shims stay"
                                                                                     : "At Stop: shims deleted";
            const float saidX = askX - 8 - static_cast<float>(said.size()) * ui::kCharWidth;
            window_.text(saidX, 22, said, kDim);
            button(askX, 18, "Ask again", [this] { shims_->setAtStop(ShimGamesView::AtStop::Ask); }, false, true, askW);
            tip(askX, 18, askW, 16, "Stop asks again what to do with the shims in the games' folders.");
            noteEnd = saidX;
        }
        window_.text(noteX, 22,
                     fit(locked_ ? "fixed while running" : "change them on the Mapping tab (M)",
                         static_cast<std::size_t>(std::max(0.0F, noteEnd - noteX - 12) / ui::kCharWidth)),
                     locked_ ? kActive : kDim);
        if (shims_ != nullptr) {
            const bool on = shims_->hotSwap();
            style::checkbox(window_, swapX, 18, swapW, "Hot swap", on, !locked_);
            if (!locked_) hit(swapX, 18, swapW, 16, [this, on] { shims_->setHotSwap(!on); });
            tip(swapX, 18, swapW, 16,
                "On: when the Target changes (Mode Shim), every game folder with the shim in it gets the new Target at "
                "once. Off: they get it at Start.");
        }
        if (!loaded_) {
            window_.text(4, 60, fit(status_, 118 + extraChars()), kWarning);
            window_.text(4, 80, "Pick another Target on the Mapping tab (M).", kDim);
            return;
        }
        if (editable() && gameValuesChanged()) saveGameValues();
        drawGames();
        popupTips_ = tips_.size();
        if (mode_ == Mode::Pick) drawPicker();
        if (mode_ == Mode::PickAlt && altForGame()) drawAltPicker();
        if (mode_ == Mode::AddButton) drawAddButton();
        return;
    }
    picker_.draw(4, 18, !locked_, [this](const float x, const float y, const float w, const float h, std::string text) {
        tip(x, y, w, h, std::move(text));
    });
    // Default: not while a session runs (it deletes the file the session reads).
    button(defaultX, 2, "Default", [this] { dropOwnEdits(); }, false, !builtIn_ && !locked_, 104);
    // Saved as you change it; the state left of Default: green WheelBri's default, violet the user's own mapping, red
    // and blinking a change that could not be saved. Its hover text says it in words.
    if (loaded_) {
        const bool unsaved = dirty();
        const bool lit = !unsaved || (nowMs() / kBlinkMs) % 2 == 0;
        style::stateBox(window_, stateX, 2, unsaved ? kWarning : builtIn_ ? kActive : kMine, lit);
        tip(stateX, 2, style::kStateBoxWidth, 16, saveStateText(target));
    }
    tip(defaultX, 2, 104, 16,
        locked_ ? "Deletes your own mapping for this Target: once stopped (the running session reads it)."
                : "Deletes your own mapping for this Target: WheelBri's default mapping again.");
    if (!loaded_) {
        window_.text(4, 60, fit(status_, 118 + extraChars()), kWarning);
        // A way out: another target above, or straight back to the G920 (the one every build has).
        window_.text(4, 80, "Pick another Target above, or:", kDim);
        if (picker_.target() != ConfigPicker::Target::G920) {
            button(4 + 32 * ui::kCharWidth, 76, "Back to the G920",
                   [this] { picker_.useTarget(ConfigPicker::Target::G920); }, false, !locked_, 152);
        }
        return;
    }

    popupTips_ = tips_.size();   // a popup's own tips come after the tab's (which it covers)
    if (mode_ == Mode::Pick) drawPicker();
    if (mode_ == Mode::PickAlt) drawAltPicker();
}

void MappingEditView::drawScrolled(const float top, const std::string& target) {
    // Seen from just under the top rows down to the tab bar; drawn moved up by scroll_ (the window's origin), its
    // hits and tips moved and cut the same way (HitView), the picker's lower rows too.
    viewTop_ = top - 4;
    viewBottom_ = std::max(viewTop_ + 1, contentH());
    scroll_ = std::clamp(scroll_, 0.0F, scrollMost_);
    const float originX = window_.originX();
    const float originY = window_.originY();
    view_ = HitView{-scroll_, viewTop_, viewBottom_, true};
    hits_.setView(view_);
    picker_.setLowerView(view_);
    window_.setOrigin(originX, originY - scroll_);
    const float end = drawMappingBody(top, target);
    window_.setOrigin(originX, originY);
    view_ = HitView{};
    hits_.setView(view_);
    picker_.setLowerView(view_);
    // What the scrolling can reach: the end (and a margin) just above the tab bar.
    scrollMost_ = std::max(0.0F, std::ceil(end + kScrollMargin - viewBottom_));
    scroll_ = std::clamp(scroll_, 0.0F, scrollMost_);
    // What is scrolled out of view, under the top rows and the tab bar (drawn after this, over it).
    window_.fill(0, 0, canvasW(), viewTop_, style::kBackground);
    window_.fill(0, viewBottom_, canvasW(), std::max(0.0F, canvasH() - viewBottom_), style::kBackground);
    if (scrollMost_ <= 0) return;
    // Where the view is in the page: dragged or clicked (onClick, onPointer), the mouse wheel, PageUp / PageDown,
    // Up / Down, Home / End. At the right edge, over the fields' last pixels.
    const float room = viewBottom_ - viewTop_;
    bar_ = {canvasW() - kScrollBarW, viewTop_, kScrollBarW, room, 0, 0, true};
    bar_.thumbSize = std::max(16.0F, room * room / (room + scrollMost_));
    bar_.thumbStart = (room - bar_.thumbSize) * (scroll_ / scrollMost_);
    window_.fill(bar_.x, bar_.y, bar_.w, bar_.h, kStripe);
    window_.fill(bar_.x, bar_.y + bar_.thumbStart, bar_.w, bar_.thumbSize, barDragging_ ? kText : kHeading);
}

float MappingEditView::drawMappingBody(const float top, const std::string& target) {
    // No wheel line: there is one rig, and its wheel is device 0 (Rig::wheel, or the config's source_device).
    float y = top;   // under the top row (Target and Mode)
    if (rig_.devices.empty()) {
        window_.text(4, y,
                     rigName_.empty() ? "No rig yet: define your devices and their controls in the Rig tab first."
                                      : "The rig has no devices yet: name their controls in the Rig tab.",
                     kCaution);
        y += 22;
    }

    // Axes, left; D-pad, right.
    style::headingBand(window_, 0, y, canvasW());
    style::heading(window_, 8, y, "AXES");
    window_.text(48, y, "click a source to pick another", kDim);
    tip(4, y - 2, 290, 12, "Sources are the rig's controls, named in the Rig tab: click one to pick what drives it.");
    // The axes' and the D-pad's source fields share what a wider window adds.
    const float half = extraW() / 2;
    window_.text(620 + half, y, "D-PAD", kHeading);
    // The RGT has its levers too, under the clutch: the rows its pedal set does not report greyed (the clutch's with
    // the levers, the levers' with the clutch); the TMX its TSS Handbrake's lever. Their names are longer: the sources
    // start further right.
    const bool rgt = picker_.target() == ConfigPicker::Target::RGT;
    const bool tmx = picker_.target() == ConfigPicker::Target::TMX;
    std::vector<std::size_t> axisList = {MappingModel::kSteering, MappingModel::kThrottle, MappingModel::kBrake,
                                         MappingModel::kClutch};
    if (tmx) axisList.push_back(MappingModel::kHandbrake);
    if (rgt) {
        axisList.push_back(MappingModel::kLeftLever);
        axisList.push_back(MappingModel::kRightLever);
    }
    const std::size_t axisRows = std::max(axisList.size(), kHatNames.size());
    // "Right lever", "Handbrake", "Steering"
    const float labelW = static_cast<float>(rgt ? 11 : tmx ? 9 : 8) * ui::kCharWidth;
    const bool levers = edit_.rgt.pedalSet == RgtPedalSet::Levers;
    for (std::size_t r = 0; r < axisRows; ++r) {
        const float row = y + 16 + static_cast<float>(r) * 20;
        if (r < kHatNames.size()) {
            window_.text(620 + half, row + 4, kHatNames[r], kText);
            drawSource(620 + half + 5 * ui::kCharWidth + kLabelGap, row, 284 + half, Slot::Hat, r);   // "Right"
        }
        if (r >= axisList.size()) continue;
        const std::size_t i = axisList[r];
        const bool lever = i >= MappingModel::kLeftLever;
        const bool off = rgt && (i == MappingModel::kClutch ? levers : lever && !levers);
        const bool wanted = rgt && lever && levers && !edit_.axes[i].mapped();   // Start waits for it
        window_.text(4, row + 4, kAxisNames[i], off ? kDim : wanted ? kCaution : kText);
        if (off) {
            tip(4, row, labelW, 16,
                std::string("Not reported with the pedal set ") + (levers ? "Levers" : "Clutch") + " (below).");
        } else if (wanted) {
            tip(4, row, labelW, 16, "The pedal set is Levers: map both levers, or Start waits.");
        }
        drawSource(4 + labelW + kLabelGap, row, 420 + half - (labelW - 8 * ui::kCharWidth), Slot::Axis, i, !off);
        button(508 + half, row, "Invert", [this, i] { edit_.invert[i] = !edit_.invert[i]; }, edit_.invert[i], !off, 70);
        tip(508 + half, row, 70, 16, "The axis the other way round: for a pedal that reads pressed at rest.");
    }

    // The target's buttons (the ones its profile names; the others are not seen by games).
    y += 16 + static_cast<float>(axisRows) * 20 + 12;
    style::headingBand(window_, 0, y, canvasW());
    style::heading(window_, 8, y, "BUTTONS");
    window_.text(76, y, target + " button <- your control", kDim);
    tip(4, y - 2, 340, 12,
        "Each " + target + " button and the control that presses it; \"or\": a second one (a button, or an axis past a "
        "point, such as a handbrake lever).");
    if (!renumbered_.empty()) {
        // Copied from the Logitech driver mapping: the game numbers the amber rows by another number now.
        const float gotItW = 72;
        const float gotItX = canvasW() - 4 - gotItW;
        const float noteX = 76 + static_cast<float>(target.size() + 24) * ui::kCharWidth;
        window_.text(noteX, y,
                     fit("copied from Logitech: amber numbers are new, check them",
                         static_cast<std::size_t>(std::max(0.0F, gotItX - 8 - noteX) / ui::kCharWidth)),
                     kCaution);
        button(gotItX, y - 4, "Got it", [this] {
            renumbered_.clear();
            writeRenumbered();
        }, false, !locked_, gotItW);
        tip(gotItX, y - 4, gotItW, 16, "The numbers are checked: the amber marks go.");
    }
    // Related buttons together (the profile's groups, by where they sit on the wheel; the SHIFTER below both columns).
    // The groups with nothing mapped are left out, named on one line under the grid with Unhide (a G920 without a
    // shifter: no Gear rows).
    const ButtonLayout layout = layoutButtons(*profile_, [this](const ButtonGroup& group) {
        if (std::find(shownGroups_.begin(), shownGroups_.end(), group.name) != shownGroups_.end()) return false;
        return std::none_of(group.buttons.begin(), group.buttons.end(), [this](const std::size_t b) {
            return b < edit_.buttons.size() && (edit_.buttons[b].mapped() || !edit_.secondaries[b].empty());
        });
    });
    const float gridTop = y + 16;
    for (const ButtonCell& cell : layout.cells) {
        const float x = 4 + static_cast<float>(cell.column) * (478 + half);   // two columns across the canvas
        const float row = gridTop + cell.y;
        if (cell.heading) {
            window_.text(x, row + 3, cell.text, kDim);
            continue;
        }
        const std::size_t index = cell.button;
        char label[32];
        // The Force button (the RGT's) and the G25's Mode switch have no number: the game never sees them. The G25's
        // Shifter + and Shifter - show Gear 1's and Gear 2's, what the game gets from them in Sequential.
        const std::optional<SequentialButtons> seq = profile_->sequentialButtons();
        if (profile_->forceButton() == index) {
            std::snprintf(label, sizeof(label), "   %.10s", std::string(profile_->buttonName(index)).c_str());
        } else if (seq && index == seq->modeSwitch) {
            // "Mode switch" is 11 characters: one past kButtonLabelChars, into the gap before the field.
            std::snprintf(label, sizeof(label), "   %.11s", std::string(profile_->buttonName(index)).c_str());
        } else if (seq && (index == seq->shiftUp || index == seq->shiftDown)) {
            const int gear = profile_->gearButton(index == seq->shiftUp ? 0 : 1);
            std::snprintf(label, sizeof(label), "%2d %.10s", gameNumber(static_cast<std::size_t>(gear)),
                          std::string(profile_->buttonName(index)).c_str());
        } else {
            std::snprintf(label, sizeof(label), "%2d %.10s", gameNumber(index),
                          std::string(profile_->buttonName(index)).c_str());
        }
        const bool marked = renumbered(index);
        // In Sequential the gates other than Gear 1 and Gear 2 send nothing: dimmed.
        const bool idleGate = sequentialShown() && index != static_cast<std::size_t>(profile_->gearButton(0)) &&
                              index != static_cast<std::size_t>(profile_->gearButton(1)) && isGearButton(index);
        window_.text(x + 8, row + 4, label, marked ? kCaution : idleGate ? kDim : kText);
        if (marked) {
            tip(x + 8, row, static_cast<float>(kButtonLabelChars) * ui::kCharWidth, 16,
                "Button " + std::to_string(gameButtonNumber(*profile_, ButtonOrder::Driver, index)) +
                    " with Logitech, " + std::to_string(gameNumber(index)) +
                    " with Native: check the game's control for it. Changing this row takes the mark off.");
        }
        const float fieldX = x + 8 + static_cast<float>(kButtonLabelChars) * ui::kCharWidth + kLabelGap;
        // The source (a button), its secondaries as "or ..." chips inside the same field, and a "+" button at the row's
        // end that opens the secondary popup: on every row, tinted blue so a newcomer sees a button can have more.
        const float end = x + 468 + half;   // the row's right end
        drawSource(fieldX, row, end - kPlusW - 4 - fieldX, Slot::Button, index);
        drawPlus(end - kPlusW, row, index);
    }
    float gridEnd = gridTop + layout.height - 4;
    if (!layout.hidden.empty()) {
        // One line for every group left out: their names, and Unhide shows them all (until the app closes).
        const float row = gridEnd + 6;
        const float w = canvasW() - 8;
        window_.outline(4, row, w, 18, kPanel);
        std::string names;
        for (const std::string& name : layout.hidden) names += (names.empty() ? "" : ", ") + name;
        const std::string text = "Hidden, nothing mapped: " + names;
        window_.text(10, row + 5, fit(text, static_cast<std::size_t>(std::max(0.0F, w - 84) / ui::kCharWidth)), kDim);
        const std::vector<std::string> hidden = layout.hidden;
        button(4 + w - 66, row + 1, "Unhide", [this, hidden] {
            shownGroups_.insert(shownGroups_.end(), hidden.begin(), hidden.end());
        }, false, true, 62);
        gridEnd = row + 18;
    }

    return drawRotation(gridEnd + 14);
}

void MappingEditView::tip(const float x, float y, const float w, float h, std::string text) {
    if (!view_.apply(y, h)) return;   // in the scrolled part: where it is seen, nothing when it is not
    tips_.push_back({x, y, w, h, std::move(text)});
}

void MappingEditView::drawTooltip() {
    if (!hoverInside_) return;
    // The last one drawn wins; with a popup open only its own (it covers the tab below it).
    const std::size_t first = mode_ != Mode::Idle ? popupTips_ : 0;
    for (auto it = tips_.rbegin(); it != tips_.rend() - static_cast<std::ptrdiff_t>(first); ++it) {
        if (hoverX_ < it->x || hoverX_ >= it->x + it->w || hoverY_ < it->y || hoverY_ >= it->y + it->h) continue;
        HoverText::drawBox(window_, hoverX_, hoverY_, it->text, canvasW(), contentH());   // wrapped, a few lines
        return;
    }
}

MappingEditView::EntryState MappingEditView::entryState(const ControlRef& control, const ControlUse& self) const {
    EntryState state;
    if (profile_ == nullptr) return state;
    const std::vector<ControlUse> uses = usesOf(edit_, *profile_, control);
    std::vector<std::string> others;
    for (const ControlUse& use : uses) {
        if (use == self) {
            state.mine = true;
        } else {
            others.push_back(describeUse(use, *profile_));
        }
    }
    state.taken = !others.empty();
    state.twice = uses.size() > 1;
    for (std::size_t i = 0; i < others.size(); ++i) state.tip += (i > 0 ? "; " : "") + others[i];
    if (state.twice) state.tip = "Used twice: " + (state.mine ? "here; " : std::string()) + state.tip;
    return state;
}

void MappingEditView::drawEntry(const float x, const float y, const float w, const std::string& text,
                                const EntryState& state, std::function<void()> action, const bool takenClicks) {
    const bool greyed = state.taken && !state.mine;
    window_.fill(x, y, w, 16, state.mine ? kHeading : greyed ? kDark : kPanel);
    if (state.twice) window_.outline(x, y, w, 16, kWarning);
    const auto chars = static_cast<std::size_t>((w - 8) / ui::kCharWidth);
    window_.text(x + 4, y + 4, fit(text, chars), state.mine ? kDark : greyed ? kDim : kText);
    if (!state.tip.empty()) tip(x, y, w, 16, state.tip);
    if ((!greyed || takenClicks) && action) hit(x, y, w, 16, std::move(action));
}

float MappingEditView::section(const float y, const std::string_view title, const std::string& about) {
    style::headingBand(window_, 0, y, canvasW());
    style::heading(window_, 8, y, title);
    const float aboutX = 8 + static_cast<float>(title.size()) * ui::kCharWidth + 16;
    window_.text(aboutX, y, fit(about, static_cast<std::size_t>(std::max(0.0F, canvasW() - aboutX) / ui::kCharWidth)),
                 kDim);
    return y + 16;
}

float MappingEditView::drawRotation(const float top) {
    // The steering rotation: the slider and the typed number (90 to the most the Target's wheel turns) and the usual
    // values up to that most.
    float y = section(top, "STEERING ROTATION", "full lock to full lock, in degrees");
    window_.text(4, y + 4, "Rotation", kText);
    drawSlider(Slider::Rotation, kSliderX, y, sliderW(), edit_.steeringRotationDeg,
               edit_.steeringRotationDeg != saved_.steeringRotationDeg, true);
    drawField(kSliderX + sliderW() + 12, y, 64, Field::Rotation, degrees(edit_.steeringRotationDeg),
              edit_.steeringRotationDeg != saved_.steeringRotationDeg);
    window_.text(kSliderX + sliderW() + 80, y + 4, "deg", kDim);
    float x = kSliderX + sliderW() + 112;
    const float maxDeg = targetMaxDeg(targetName_);
    for (const float preset : kPresetsDeg) {
        if (preset > maxDeg) continue;
        x += button(x, y, degrees(preset), [this, preset] { edit_.steeringRotationDeg = preset; },
                    std::fabs(edit_.steeringRotationDeg - preset) < 0.5F, true, 40) + 4;   // 7 fit in 960
    }
    window_.text(kSliderX, y + 20, "90", kDim);
    const std::string maxLabel = degrees(rotationSlider(targetName_).max);
    window_.text(kSliderX + sliderW() - static_cast<float>(maxLabel.size()) * ui::kCharWidth, y + 20, maxLabel, kDim);

    // WheelBri passes the wheel through 1:1: the wheel's own software sets where its end stop is. One line; why, and
    // that a game can have its own rotation (the Games tab), in its hover text.
    y += 34;
    const std::string reminder = "Set " + degrees(edit_.steeringRotationDeg) +
                                 " deg in your wheel's own software too.";
    window_.text(4, y, fit(reminder, 118 + extraChars()), kCaution);
    tip(0, y - 2, static_cast<float>(reminder.size()) * ui::kCharWidth + 8, 12,
        "WheelBri passes the wheel through 1:1 and never changes that setting, so the wheel's end stop is the game's "
        "full lock. A game can steer with its own rotation (NFS Payback: 180): the Games tab (G) sets it.");

    y += 30;
    // The centring spring is a target's own (Logitech's software had one for the G25 and G27 only).
    if (profile_ != nullptr && profile_->identity().centringSpring) y = drawCentringSpring(y) + 14;
    return drawLowerGrid(y);
}

float MappingEditView::cellSection(const float x, const float y, const float w, const std::string_view title) {
    style::headingBand(window_, x, y, w);
    style::heading(window_, x + 8, y, title);
    return y + 16;
}

float MappingEditView::drawLowerGrid(const float top) {
    // Boxes in order, two a row: anti-dead zone, pedals, then the target's own options only where its software had
    // them: Button order for the G25 and G27, TrueForce for the G923 (never both; ConfigPicker keeps them).
    const bool order = ConfigPicker::hasButtonOrders(picker_.target());
    const bool trueForce = ConfigPicker::hasTrueForce(picker_.target());
    // The RGT: AXES and PEDAL SET instead of PEDALS (its combining follows its mode, as on the real wheel).
    const bool rgt = picker_.target() == ConfigPicker::Target::RGT;
    // The TMX: PEDAL MODE (its MODE button) after PEDALS.
    const bool tmx = picker_.target() == ConfigPicker::Target::TMX;
    // The G25: SHIFTER (its shifter's dial) after BUTTON ORDER.
    const bool shifter = profile_ != nullptr && profile_->sequentialButtons().has_value();
    const std::size_t count = (order || trueForce || rgt || tmx ? 3 : 2) + (shifter ? 1 : 0);
    const bool twoColumns = canvasW() >= kTwoColumnsMinW;
    const float w = twoColumns ? (canvasW() - kGridGap) / 2 : canvasW();
    const auto tipSink = [this](const float x, const float y, const float w, const float h, std::string text) {
        tip(x, y, w, h, std::move(text));
    };
    const auto drawCell = [&](const std::size_t i, const float x, const float y) -> float {
        if (i == 0) return drawAntiDeadZone(x, y, w);
        if (i == 1) return rgt ? drawRgtAxes(x, y, w) : drawCombinedPedals(x, y, w);
        if (i == 3) return drawShifterMode(x, y, w);
        if (rgt) return drawRgtPedalSet(x, y, w);
        if (tmx) return drawTmxPedalMode(x, y, w);
        if (order) return picker_.drawOrder(x + 4, x + kSliderX, cellSection(x, y, w, "BUTTON ORDER"), !locked_, tipSink);
        return picker_.drawTrueForce(x + 4, x + kSliderX, cellSection(x, y, w, "TRUEFORCE"), !locked_, tipSink);
    };
    float y = top;
    for (std::size_t i = 0; i < count; i += twoColumns ? 2 : 1) {
        float bottom = drawCell(i, 0, y);
        if (twoColumns && i + 1 < count) bottom = std::max(bottom, drawCell(i + 1, w + kGridGap, y));
        y = bottom + 14;
    }
    return y;
}

float MappingEditView::drawCombinedPedals(const float left, const float top, const float w) {
    // Logitech's "Report Combined Pedals" (every target's software had it): for old games that read throttle and brake
    // from one axis. A game's own value (the Games tab, or its profile) wins while it runs.
    tip(left + 4, top - 2, w - 8, 12,
        "Throttle and brake on one axis (the throttle's), in the middle when both are released; the brake's axis rests "
        "in the middle. For old games that read them so (NFS Underground, Most Wanted: their menus scroll by themselves "
        "otherwise). Off for newer games: pressing both cancels out. A game can have its own (the Games tab). In use "
        "at once, while running too.");
    const float y = cellSection(left, top, w, "PEDALS");
    window_.text(left + 4, y + 4, "Reported as", kText);
    // Two halves of one switch, as Button order and TrueForce (their edges shared).
    const float x = left + kSliderX;
    button(x, y, "Separate", [this] { edit_.combinedPedals = false; }, !edit_.combinedPedals, true, kSwitchWidth);
    button(x + kSwitchWidth - 1, y, "Combined", [this] { edit_.combinedPedals = true; }, edit_.combinedPedals, true,
           kSwitchWidth);
    tip(x, y, kSwitchWidth, 16, "Separate: throttle, brake and clutch each on its own axis. For most games.");
    tip(x + kSwitchWidth - 1, y, kSwitchWidth, 16,
        "Combined: throttle and brake on one axis, for old games that read them so (NFS Underground, Most Wanted).");
    return y + 16;
}

bool MappingEditView::leverMissing() const {
    return edit_.rgt.pedalSet == RgtPedalSet::Levers &&
           (!edit_.axes[MappingModel::kLeftLever].mapped() || !edit_.axes[MappingModel::kRightLever].mapped());
}

float MappingEditView::drawRgtAxes(const float left, const float top, const float w) {
    // Thrustmaster's Control Panel's "Axis selection": 2, 3 or 5 axes. The clutch always means 5 (as the real wheel in
    // its pedal base's 3 P): 2 and 3 greyed. In use at once, while running too (LiveMapping.hpp).
    tip(left + 4, top - 2, w - 8, 12,
        "What the RGT's pedal axes report, as Thrustmaster's Control Panel set it: 5 for most games; 3 or 2 for "
        "games that take fewer axes. With the pedal set Clutch it is always 5, as on the real wheel. In use at once, "
        "while running too.");
    const float y = cellSection(left, top, w, "AXES");
    window_.text(left + 4, y + 4, "Reported as", kText);
    const bool levers = edit_.rgt.pedalSet == RgtPedalSet::Levers;
    const RgtAxes shown = edit_.rgt.effectiveAxes();
    constexpr float kThirdW = 86;
    float x = left + kSliderX;
    struct Choice {
        RgtAxes axes;
        const char* label;
        const char* tip;
    };
    static constexpr std::array<Choice, 3> kChoices = {{
        {RgtAxes::Two, "2 axes", "2 axes (levers only): gas, brake and both levers on one axis, Y."},
        {RgtAxes::Three, "3 axes", "3 axes (levers only): brake and left lever on Y, gas and right lever on Rz."},
        {RgtAxes::Five, "5 axes", "5 axes: brake Y, gas Rz, clutch or left lever Slider 0, right lever Slider 1."},
    }};
    for (const Choice& choice : kChoices) {
        const bool can = levers || choice.axes == RgtAxes::Five;
        const RgtAxes axes = choice.axes;
        button(x, y, choice.label, [this, axes] { edit_.rgt.axes = axes; }, shown == axes, can, kThirdW);
        tip(x, y, kThirdW, 16, choice.tip);
        x += kThirdW - 1;   // the edges shared, as the other switches
    }
    // At most 41 characters: what a box at the narrowest two-column width has room for after kSliderX.
    const char* what = "Y brake, Rz gas, Slider 0 clutch";
    if (levers && shown == RgtAxes::Five) what = "Y brake, Rz gas, Sliders: L and R lever";
    if (shown == RgtAxes::Three) what = "Y: brake + left lever; Rz: gas + right";
    if (shown == RgtAxes::Two) what = "Y: gas, brake and both levers";
    window_.text(left + kSliderX, y + 20,
                 fit(what, static_cast<std::size_t>(std::max(0.0F, w - kSliderX - 8) / ui::kCharWidth)), kDim);
    return y + 32;
}

float MappingEditView::drawRgtPedalSet(const float left, const float top, const float w) {
    // The RGT pedal base's switch: 2 L (the two progressive levers) or 3 P (the clutch pedal). With the levers both
    // must be mapped (the rows above), or Start waits (leversProblem); while running, the running set stays.
    tip(left + 4, top - 2, w - 8, 12,
        "As the RGT's pedal base switch: Clutch (3 P) reports the clutch pedal, Levers (2 L) the two progressive "
        "levers behind the rim instead. Levers: map Left lever and Right lever above, or Start waits (while running, "
        "the running set stays until both are mapped). In use at once, while running too.");
    const float y = cellSection(left, top, w, "PEDAL SET");
    window_.text(left + 4, y + 4, "Uses", kText);
    const float x = left + kSliderX;
    const bool levers = edit_.rgt.pedalSet == RgtPedalSet::Levers;
    button(x, y, "Levers", [this] { edit_.rgt.pedalSet = RgtPedalSet::Levers; }, levers, true, kSwitchWidth);
    button(x + kSwitchWidth - 1, y, "Clutch", [this] { edit_.rgt.pedalSet = RgtPedalSet::Clutch; }, !levers, true,
           kSwitchWidth);
    tip(x, y, kSwitchWidth, 16, "Levers (2 L): the two progressive levers, the clutch not reported.");
    tip(x + kSwitchWidth - 1, y, kSwitchWidth, 16, "Clutch (3 P): the clutch pedal, the levers not reported; 5 axes.");
    if (leverMissing()) {
        window_.text(x, y + 20,
                     fit(locked_ ? "map both levers: running set stays" : "map both levers above: Start waits",
                         static_cast<std::size_t>(std::max(0.0F, w - kSliderX - 8) / ui::kCharWidth)),
                     kCaution);
    }
    return y + 32;
}

float MappingEditView::drawTmxPedalMode(const float left, const float top, const float w) {
    // As the real TMX's MODE button (held 2 s; its LED red when normal, green when swapped): throttle and clutch swap
    // places. In use at once, while running too (LiveMapping.hpp).
    tip(left + 4, top - 2, w - 8, 12,
        "As the TMX's MODE button (held 2 seconds on the real wheel: its light red when normal, green when swapped): "
        "the throttle and clutch swap places. Normal for most games. In use at once, while running too.");
    const float y = cellSection(left, top, w, "PEDAL MODE");
    window_.text(left + 4, y + 4, "Throttle", kText);
    const float x = left + kSliderX;
    const bool swapped = edit_.tmxPedalsSwapped;
    button(x, y, "Normal", [this] { edit_.tmxPedalsSwapped = false; }, !swapped, true, kSwitchWidth);
    button(x + kSwitchWidth - 1, y, "Swapped", [this] { edit_.tmxPedalsSwapped = true; }, swapped, true,
           kSwitchWidth);
    tip(x, y, kSwitchWidth, 16, "Normal: throttle and clutch as they are (the real wheel's red light).");
    tip(x + kSwitchWidth - 1, y, kSwitchWidth, 16,
        "Swapped: the game gets the clutch as the throttle and the throttle as the clutch (green light).");
    return y + 16;
}

float MappingEditView::drawShifterMode(const float left, const float top, const float w) {
    // As the real G25's shifter dial (push the knob down and turn it; its Sequential light on in sequential): the
    // rim button mapped to Mode switch flips it too, and it is saved either way. In use at once, while running too.
    tip(left + 4, top - 2, w - 8, 12,
        "As the G25 shifter's dial: H-pattern, or Sequential (Shifter + and Shifter - press Gear 1 and Gear 2, the "
        "game's 9 and 10; the H-pattern's gears press nothing). The button mapped to Mode switch flips it while "
        "running; it stays as it was left. In use at once, while running too.");
    const float y = cellSection(left, top, w, "SHIFTER");
    window_.text(left + 4, y + 4, "Mode", kText);
    const float x = left + kSliderX;
    const bool sequential = edit_.g25Sequential;
    button(x, y, "H-pattern", [this] { edit_.g25Sequential = false; }, !sequential, true, kSwitchWidth);
    button(x + kSwitchWidth - 1, y, "Sequential", [this] { edit_.g25Sequential = true; }, sequential, true,
           kSwitchWidth);
    tip(x, y, kSwitchWidth, 16, "H-pattern: the shifter's gears 1-6 and R, as mapped.");
    tip(x + kSwitchWidth - 1, y, kSwitchWidth, 16,
        "Sequential: Shifter + presses Gear 1 and Shifter - Gear 2 (the real G25's stick, pushed and pulled).");
    return y + 16;
}

float MappingEditView::drawAntiDeadZone(const float left, const float top, const float w) {
    // For games with a steering dead zone of their own (AntiDeadZone.hpp). A game's own value (the Games tab, or its
    // profile) wins while it runs. Changes reach a running session at once, so it stays editable while running.
    tip(left + 4, top - 2, w - 8, 12,
        "For games that ignore the first part of the turn each way (NFS Underground, Most Wanted): as soon as the "
        "wheel leaves the centre, the game gets this much steering (0 to 50%), and the rest of the turn is scaled to "
        "fit. Set it at or just under the game's dead zone. 0 = off, for most games. A game can have its own (the "
        "Games tab).");
    const float y = cellSection(left, top, w, "ANTI-DEAD ZONE");
    window_.text(left + 4, y + 4, "Starts at", kText);
    const bool changed = edit_.antiDeadZonePercent != saved_.antiDeadZonePercent;
    // Slider, then the typed value and %, at the box's right edge; the ends under the slider, the presets under them.
    const float sliderX = left + kSliderX;
    const float sliderW = std::max(64.0F, w - kSliderX - 12 - 64 - 24);
    drawSlider(Slider::AntiDeadZone, sliderX, y, sliderW, edit_.antiDeadZonePercent, changed, true);
    drawField(sliderX + sliderW + 12, y, 64, Field::AntiDeadZone, tuning::formatNumber(edit_.antiDeadZonePercent),
              changed);
    window_.text(sliderX + sliderW + 80, y + 4, "%", kDim);
    window_.text(sliderX, y + 20, "0", kDim);
    window_.text(sliderX + sliderW - 16, y + 20, "50", kDim);
    float x = sliderX;
    for (const float preset : kAntiDeadZonePresets) {
        const std::string label = preset == 0.0F ? "Off" : tuning::formatNumber(preset);
        x += button(x, y + 34, label, [this, preset] { edit_.antiDeadZonePercent = preset; },
                    std::fabs(edit_.antiDeadZonePercent - preset) < 0.05F, true, 40) + 4;
    }
    return y + 50;
}

float MappingEditView::drawCentringSpring(const float top) {
    // The target's own (Logitech's software for the G25 and G27): a spring to the centre in every game, on top of the
    // game's forces. 0 is off (the checkbox unticked). Laid out as the rotation: slider, typed value, presets.
    const std::string target(profile_->identity().shortName);
    const bool force = profile_->forceButton().has_value();   // the RGT's Force button switches it
    const bool thrustmaster = profile_->identity().vendorId == 0x044F;   // the RGT's and TMX's Control Panel
    tip(4, top - 2, 600, 12,
        (thrustmaster ? "As Thrustmaster's Control Panel for the " + target + " had it (auto-centre \"By the wheel\", "
                      : "As Logitech's software for the " + target + " had it (\"Enable Centering Spring in Force "
                        "Feedback Games\", ") +
            "0 to 100%): a spring around the centre on top of the game's forces, whatever the game sends (Race Driver: "
            "GRID sends none, so the wheel stays where it was left). 0 = off. In use at once, while running too." +
            (force ? " While running, the Force button (Buttons, FORCE) switches it off and on (a new strength "
                     "keeps it as it is); the next Start keeps it as it was left."
                   : ""));
    const float y = section(top, "CENTRING SPRING",
                            "the " + target + "'s own, in every game: pulls the wheel to the centre" +
                                (force ? "; the Force button switches it" : ""));
    window_.text(4, y + 4, "Strength", kText);
    const bool changed = edit_.centringSpringPercent != saved_.centringSpringPercent;
    drawSlider(Slider::CentringSpring, kSliderX, y, sliderW(), edit_.centringSpringPercent, changed, true);
    drawField(kSliderX + sliderW() + 12, y, 64, Field::CentringSpring,
              tuning::formatNumber(edit_.centringSpringPercent), changed);
    window_.text(kSliderX + sliderW() + 80, y + 4, "%", kDim);
    float x = kSliderX + sliderW() + 112;
    for (const float preset : kSpringPresets) {
        const std::string label = preset == 0.0F ? "Off" : percent(preset);
        x += button(x, y, label, [this, preset] { edit_.centringSpringPercent = preset; },
                    std::fabs(edit_.centringSpringPercent - preset) < 0.5F, true, 40) + 4;
    }
    window_.text(kSliderX, y + 20, "0", kDim);
    window_.text(kSliderX + sliderW() - 24, y + 20, "100", kDim);
    return y + 34;
}

}  // namespace wheelbri::service
