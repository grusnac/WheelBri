// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

#include <array>
#include <cstddef>
#include <cstdint>
#include <span>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

namespace wheelbri {

// One frame of a window as a list of drawing commands, recorded instead of drawn at once, so a frame that looks the
// same as the one on screen is not drawn again. Drawing the app's window with GDI 60 times a second kept its thread
// at 15-18 % of a core even while nothing changed (2026-10-06); recording and comparing costs a fraction of that.
// Commands and their text keep their memory from frame to frame: recording a frame like the last allocates nothing.
class DrawList {
public:
    using Rgb = std::array<std::uint8_t, 3>;

    struct Command {
        enum class Kind : std::uint8_t { Fill, Text, Strong };   // Strong: a text in bold (a heading)
        Kind kind = Kind::Fill;
        float x = 0.0F;
        float y = 0.0F;
        float w = 0.0F;   // fills only
        float h = 0.0F;
        Rgb colour{};
        std::string text;   // texts only, UTF-8

        friend bool operator==(const Command&, const Command&) = default;
    };

    // A new frame on `background`.
    void begin(const Rgb background) {
        background_ = background;
        used_ = 0;
    }
    void fill(const float x, const float y, const float w, const float h, const Rgb colour) {
        Command& c = next(Command::Kind::Fill, x, y, colour);
        c.w = w;
        c.h = h;
        c.text.clear();
    }
    void text(const float x, const float y, const std::string_view value, const Rgb colour, const bool strong = false) {
        Command& c = next(strong ? Command::Kind::Strong : Command::Kind::Text, x, y, colour);
        c.w = 0.0F;
        c.h = 0.0F;
        c.text.assign(value);
    }

    [[nodiscard]] std::span<const Command> commands() const { return {commands_.data(), used_}; }
    [[nodiscard]] Rgb background() const { return background_; }

    // The same picture: same background and the same commands in the same order.
    [[nodiscard]] bool sameAs(const DrawList& other) const {
        if (background_ != other.background_ || used_ != other.used_) return false;
        for (std::size_t i = 0; i < used_; ++i) {
            if (!(commands_[i] == other.commands_[i])) return false;
        }
        return true;
    }

    // A box on the canvas, in logical pixels.
    struct Box {
        float left = 0.0F;
        float top = 0.0F;
        float right = 0.0F;
        float bottom = 0.0F;
    };
    enum class Change : std::uint8_t { None, Area, Whole };

    // What has to be drawn again to turn `shown` into this frame. None: the same picture. Area: only `areas` (the
    // boxes of the commands one frame has and the other has not, joined where they are close, at most kMaxAreas);
    // every command both have is drawn in the same order in both, so outside them the pixels stay. Whole: another
    // background. A text's box: `charWidth` a byte, `charHeight` lines above and below its line (descenders, bold).
    // Recording the Live tab's numbers redrew the whole window with GDI 60 times a second: 30 % of a core (2026-12-04);
    // one box round everything that changed was still 40 % of the window (the steering arc and the handbrake).
    static constexpr std::size_t kMaxAreas = 16;
    [[nodiscard]] Change changedAreas(const DrawList& shown, float charWidth, float charHeight,
                                      std::vector<Box>& areas) const;
    [[nodiscard]] static Box boxOf(const Command& command, float charWidth, float charHeight);
    // Joins boxes that overlap or are within `gap` of each other, then the ones that grow least, down to `maxCount`.
    static void joinBoxes(std::vector<Box>& boxes, float gap, std::size_t maxCount);

    void swap(DrawList& other) noexcept {
        commands_.swap(other.commands_);
        std::swap(background_, other.background_);
        std::swap(used_, other.used_);
    }

private:
    Command& next(const Command::Kind kind, const float x, const float y, const Rgb colour) {
        if (used_ == commands_.size()) commands_.emplace_back();
        Command& c = commands_[used_++];
        c.kind = kind;
        c.x = x;
        c.y = y;
        c.colour = colour;
        return c;
    }

    std::vector<Command> commands_;   // the first used_ are this frame's
    std::size_t used_ = 0;
    Rgb background_{};
    // changedAreas' working memory, kept from frame to frame: the commands' hashes (this frame's, the shown one's) and
    // a small open-addressing table, hash -> how far ahead in the shown frame, cleared by bumping `stamp_`.
    struct Slot {
        std::uint64_t hash = 0;
        std::uint32_t ahead = 0;
        std::uint32_t stamp = 0;
    };
    mutable std::vector<std::uint64_t> mineHashes_;
    mutable std::vector<std::uint64_t> theirHashes_;
    mutable std::vector<Slot> table_;
    mutable std::uint32_t stamp_ = 0;
};

}  // namespace wheelbri
