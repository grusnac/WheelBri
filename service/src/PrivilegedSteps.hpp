// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

#include "Privileged.hpp"

#include "wheelbri/HidWheelDevice.hpp"
#include "wheelbri/LogLevel.hpp"

#include <functional>
#include <memory>
#include <string>
#include <vector>

namespace wheelbri::service {

// The steps of a session that need Administrator, as the session sees them: done directly when this process is
// elevated (as WheelBri always did; development builds), or asked of the WheelBri Helper (service/helper) when it
// runs as a standard user. One object per session; what it set up (the virtual wheel, the rig hidden) is undone when
// it goes, and, through the helper, also when this process dies (the helper sees the connection close).
class PrivilegedSteps {
public:
    using Cancelled = std::function<bool()>;

    enum class Problem {
        None,
        NoHelper,       // not elevated and no helper running (not installed, or its service stopped)
        HelperFailed,   // a helper is there but would not take this process (the message says why)
    };

    // Direct when elevated, else through the helper. Null with `problem` and `message` when neither is possible.
    [[nodiscard]] static std::unique_ptr<PrivilegedSteps> open(Problem& problem, std::string& message);

    // Whether a session could get its privileged steps now: elevated, or a WheelBri Helper is listening (checked
    // without connecting to it; cheap enough for once a second). For the app's status next to Start.
    [[nodiscard]] static bool available();

    virtual ~PrivilegedSteps() = default;

    // "as Administrator" or "through the WheelBri Helper" (the log).
    [[nodiscard]] virtual const char* how() const = 0;

    virtual bool installWheelDriver(const Cancelled& cancelled, std::string& message) = 0;
    [[nodiscard]] virtual privileged::HideSetup putHideFilter(const std::vector<std::string>& install,
                                                              const std::vector<std::string>& interfaces,
                                                              const Cancelled& cancelled, std::string& message) = 0;
    // wheelbri-hide out of the stacks of `interfaces` (privileged::takeHideFilterOff): Stop, so its host no longer
    // handles every report of the wheel. What putHideFilter put in and this did not take out goes at the end of this
    // object (through the helper: when the connection closes).
    [[nodiscard]] virtual privileged::HideSetup takeHideFilterOff(const std::vector<std::string>& interfaces,
                                                                  const Cancelled& cancelled,
                                                                  std::string& message) = 0;
    // The virtual wheel (`wheel`: the G920 or the G25), there until removeVirtualWheel or the end of this object.
    // `instanceId`: Windows' id for it.
    // `trueForceProbe`: also its TrueForce interface, when it has one (TrueForce.hpp).
    // `accessories`: also these of its accessories, each a device of its own ("TH8A", "TSS": mappedAccessories); one
    // that cannot be made is left out (the log says why), the wheel is made without it.
    virtual bool createVirtualWheel(const VirtualWheel& wheel, bool trueForceProbe,
                                    const std::vector<std::string>& accessories, const Cancelled& cancelled,
                                    std::string& instanceId, std::string& error) = 0;
    virtual void removeVirtualWheel() = 0;
    // Only this process may open the rig's filtered devices, until showRig or the end of this object.
    virtual bool hideRig(std::string& message) = 0;
    virtual void showRig() = 0;
    // The drivers may write into this user's log folder (nothing when that is not possible; the log says why).
    virtual void shareLogFolder() = 0;
    // The drivers log at `level` (the app's Level button): HKLM\SOFTWARE\wheelbri LogLevel. A failure is only logged.
    virtual void setDriverLogLevel(LogLevel level) = 0;
};

}  // namespace wheelbri::service
