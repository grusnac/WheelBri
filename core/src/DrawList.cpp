// SPDX-License-Identifier: GPL-3.0-or-later
#include "wheelbri/DrawList.hpp"

#include <algorithm>
#include <bit>
#include <limits>

namespace wheelbri {
namespace {

// How far ahead (in commands) the two frames are searched for where they meet again (the handbrake's bar is a few
// hundred rows at 200 %), and how many steps a frame may take before it is simply drawn whole (another tab).
constexpr std::size_t kLookAhead = 2048;
constexpr std::size_t kTableSize = 4096;   // a power of two, twice kLookAhead
constexpr std::size_t kMaxSteps = 200'000;
constexpr float kJoinGap = 4.0F;   // logical pixels: boxes closer than this are drawn as one

std::uint64_t mix(std::uint64_t hash, const std::uint64_t value) {
    hash ^= value;
    hash *= 0x100000001B3ULL;
    return hash ^ (hash >> 29);
}

std::uint64_t hashOf(const DrawList::Command& c) {
    std::uint64_t hash = 0xCBF29CE484222325ULL;
    hash = mix(hash, static_cast<std::uint64_t>(c.kind) | (static_cast<std::uint64_t>(c.colour[0]) << 8) |
                         (static_cast<std::uint64_t>(c.colour[1]) << 16) |
                         (static_cast<std::uint64_t>(c.colour[2]) << 24));
    hash = mix(hash, (static_cast<std::uint64_t>(std::bit_cast<std::uint32_t>(c.x)) << 32) |
                         std::bit_cast<std::uint32_t>(c.y));
    hash = mix(hash, (static_cast<std::uint64_t>(std::bit_cast<std::uint32_t>(c.w)) << 32) |
                         std::bit_cast<std::uint32_t>(c.h));
    for (const char ch : c.text) hash = mix(hash, static_cast<unsigned char>(ch));
    return hash;
}

DrawList::Box joined(const DrawList::Box& a, const DrawList::Box& b) {
    return {std::min(a.left, b.left), std::min(a.top, b.top), std::max(a.right, b.right),
            std::max(a.bottom, b.bottom)};
}

float areaOf(const DrawList::Box& b) { return (b.right - b.left) * (b.bottom - b.top); }

bool near(const DrawList::Box& a, const DrawList::Box& b, const float gap) {
    return a.left <= b.right + gap && b.left <= a.right + gap && a.top <= b.bottom + gap && b.top <= a.bottom + gap;
}

// A changed command's box, joined to the last one when they touch (a shape's rows come one after another).
void add(std::vector<DrawList::Box>& areas, const DrawList::Box& box) {
    if (!areas.empty() && near(areas.back(), box, kJoinGap)) {
        areas.back() = joined(areas.back(), box);
    } else {
        areas.push_back(box);
    }
}

}  // namespace

DrawList::Box DrawList::boxOf(const Command& command, const float charWidth, const float charHeight) {
    if (command.kind == Command::Kind::Fill) {
        return {command.x, command.y, command.x + command.w, command.y + command.h};
    }
    const float width = static_cast<float>(command.text.size() + 1) * charWidth;   // +1: bold is a little wider
    return {command.x, command.y - charHeight, command.x + width, command.y + 2.0F * charHeight};
}

void DrawList::joinBoxes(std::vector<Box>& boxes, const float gap, const std::size_t maxCount) {
    for (bool again = true; again;) {
        again = false;
        for (std::size_t i = 0; i < boxes.size(); ++i) {
            for (std::size_t j = i + 1; j < boxes.size();) {
                if (near(boxes[i], boxes[j], gap)) {
                    boxes[i] = joined(boxes[i], boxes[j]);
                    boxes[j] = boxes.back();
                    boxes.pop_back();
                    again = true;
                } else {
                    ++j;
                }
            }
        }
    }
    // Too many: first neighbours top to bottom in pairs (cheap), then always the pair that grows least.
    while (boxes.size() > 4 * std::max<std::size_t>(maxCount, 1)) {
        std::sort(boxes.begin(), boxes.end(), [](const Box& a, const Box& b) { return a.top < b.top; });
        std::size_t kept = 0;
        for (std::size_t i = 0; i < boxes.size(); i += 2) {
            boxes[kept++] = i + 1 < boxes.size() ? joined(boxes[i], boxes[i + 1]) : boxes[i];
        }
        boxes.resize(kept);
    }
    while (boxes.size() > std::max<std::size_t>(maxCount, 1)) {
        std::size_t bestI = 0;
        std::size_t bestJ = 1;
        float bestGrowth = std::numeric_limits<float>::max();
        for (std::size_t i = 0; i < boxes.size(); ++i) {
            for (std::size_t j = i + 1; j < boxes.size(); ++j) {
                const float growth = areaOf(joined(boxes[i], boxes[j])) - areaOf(boxes[i]) - areaOf(boxes[j]);
                if (growth < bestGrowth) {
                    bestGrowth = growth;
                    bestI = i;
                    bestJ = j;
                }
            }
        }
        boxes[bestI] = joined(boxes[bestI], boxes[bestJ]);
        boxes[bestJ] = boxes.back();
        boxes.pop_back();
    }
}

DrawList::Change DrawList::changedAreas(const DrawList& shown, const float charWidth, const float charHeight,
                                        std::vector<Box>& areas) const {
    areas.clear();
    if (background_ != shown.background_) return Change::Whole;
    // One pass over both frames. Equal commands at the same step are kept; at the first that differ, the nearest
    // place ahead where they meet again (two equal in a row, the fewest skipped) is found, and what was skipped on
    // either side is drawn again. What both keep is therefore in the same order in both (a common subsequence), so
    // outside the changed boxes nothing is drawn over differently.
    const std::size_t mine = used_;
    const std::size_t theirs = shown.used_;
    const auto same = [&](const std::size_t i, const std::size_t j) { return commands_[i] == shown.commands_[j]; };
    if (table_.size() != kTableSize) table_.assign(kTableSize, Slot{});
    bool hashed = false;
    std::size_t steps = 0;
    std::size_t i = 0;
    std::size_t j = 0;
    while (i < mine && j < theirs) {
        if (same(i, j)) {
            ++i;
            ++j;
            continue;
        }
        if (!hashed) {   // only frames that differ pay for the hashes
            mineHashes_.resize(mine);
            theirHashes_.resize(theirs);
            for (std::size_t k = 0; k < mine; ++k) mineHashes_[k] = hashOf(commands_[k]);
            for (std::size_t k = 0; k < theirs; ++k) theirHashes_[k] = hashOf(shown.commands_[k]);
            hashed = true;
        }
        // The shown frame's next kLookAhead commands by hash (the nearest of equal ones), then this frame's looked up
        // in it, nearest first, until nothing closer can be found.
        if (++stamp_ == 0) {
            for (Slot& slot : table_) slot.stamp = 0;
            stamp_ = 1;
        }
        const std::size_t theirsEnd = std::min(theirs, j + kLookAhead);
        for (std::size_t k = j; k < theirsEnd; ++k) {
            for (std::size_t at = theirHashes_[k] & (kTableSize - 1);; at = (at + 1) & (kTableSize - 1)) {
                Slot& slot = table_[at];
                if (slot.stamp != stamp_) {
                    slot = {theirHashes_[k], static_cast<std::uint32_t>(k - j), stamp_};
                    break;
                }
                if (slot.hash == theirHashes_[k]) break;   // a nearer one is there already
            }
        }
        steps += theirsEnd - j;
        std::size_t skipMine = 1;   // nothing found: this one on each side changed
        std::size_t skipTheirs = 1;
        std::size_t best = std::numeric_limits<std::size_t>::max();
        const std::size_t mineEnd = std::min(mine, i + kLookAhead);
        for (std::size_t a = 0; a < mineEnd - i && a < best; ++a) {
            ++steps;
            const std::uint64_t hash = mineHashes_[i + a];
            for (std::size_t at = hash & (kTableSize - 1);; at = (at + 1) & (kTableSize - 1)) {
                const Slot& slot = table_[at];
                if (slot.stamp != stamp_) break;
                if (slot.hash != hash) continue;
                const std::size_t b = slot.ahead;
                const bool pair = i + a + 1 >= mine || j + b + 1 >= theirs || same(i + a + 1, j + b + 1);
                if ((a != 0 || b != 0) && a + b < best && pair && same(i + a, j + b)) {
                    best = a + b;
                    skipMine = a;
                    skipTheirs = b;
                }
                break;
            }
        }
        if (steps > kMaxSteps) return Change::Whole;
        for (std::size_t k = 0; k < skipMine; ++k) add(areas, boxOf(commands_[i + k], charWidth, charHeight));
        for (std::size_t k = 0; k < skipTheirs; ++k) add(areas, boxOf(shown.commands_[j + k], charWidth, charHeight));
        i += skipMine;
        j += skipTheirs;
    }
    for (; i < mine; ++i) add(areas, boxOf(commands_[i], charWidth, charHeight));
    for (; j < theirs; ++j) add(areas, boxOf(shown.commands_[j], charWidth, charHeight));
    if (areas.empty()) return Change::None;
    joinBoxes(areas, kJoinGap, kMaxAreas);
    return Change::Area;
}

}  // namespace wheelbri
