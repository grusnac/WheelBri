// SPDX-License-Identifier: GPL-3.0-or-later
#include "wheelbri/DrawList.hpp"

#include <gtest/gtest.h>

#include <algorithm>
#include <cmath>
#include <cstdint>
#include <string>
#include <vector>

namespace wheelbri {
namespace {

constexpr DrawList::Rgb kBlack{0, 0, 0};
constexpr DrawList::Rgb kWhite{255, 255, 255};

void frame(DrawList& list, const char* text, const float x = 10.0F) {
    list.begin(kBlack);
    list.fill(x, 20.0F, 30.0F, 40.0F, kWhite);
    list.text(5.0F, 6.0F, text, kWhite);
}

TEST(DrawList, TheSameFrameTwiceIsTheSame) {
    DrawList a;
    DrawList b;
    frame(a, "steer 0.50");
    frame(b, "steer 0.50");
    EXPECT_TRUE(a.sameAs(b));
}

TEST(DrawList, AnyDifferenceCounts) {
    DrawList a;
    DrawList b;
    frame(a, "steer 0.50");
    frame(b, "steer 0.51");
    EXPECT_FALSE(a.sameAs(b));
    frame(b, "steer 0.50", 11.0F);
    EXPECT_FALSE(a.sameAs(b));
    frame(b, "steer 0.50");
    b.begin(kWhite);
    b.fill(10.0F, 20.0F, 30.0F, 40.0F, kWhite);
    b.text(5.0F, 6.0F, "steer 0.50", kWhite);
    EXPECT_FALSE(a.sameAs(b));   // the background
}

TEST(DrawList, AShorterFrameIsDifferentEvenWithOldCommandsKept) {
    DrawList a;
    DrawList b;
    frame(a, "x");
    frame(b, "x");
    b.text(0.0F, 0.0F, "one more", kWhite);
    EXPECT_FALSE(a.sameAs(b));
    frame(b, "x");   // the extra command's memory is kept, but it is not part of this frame
    EXPECT_TRUE(a.sameAs(b));
    EXPECT_EQ(b.commands().size(), 2U);
}

TEST(DrawList, SwapKeepsWhatWasOnScreen) {
    DrawList drawing;
    DrawList shown;
    frame(drawing, "a");
    drawing.swap(shown);
    frame(drawing, "a");
    EXPECT_TRUE(drawing.sameAs(shown));
    frame(drawing, "b");
    EXPECT_FALSE(drawing.sameAs(shown));
    EXPECT_EQ(shown.commands()[1].text, "a");
}

// A heading (bold) is another picture than the same text in the regular font.
TEST(DrawList, BoldIsNotTheSameText) {
    DrawList regular;
    DrawList bold;
    regular.begin({0, 0, 0});
    bold.begin({0, 0, 0});
    regular.text(1, 2, "AXES", {9, 9, 9});
    bold.text(1, 2, "AXES", {9, 9, 9}, true);
    EXPECT_EQ(bold.commands()[0].kind, DrawList::Command::Kind::Strong);
    EXPECT_EQ(regular.commands()[0].kind, DrawList::Command::Kind::Text);
    EXPECT_FALSE(regular.sameAs(bold));
}

// changedArea: what present() draws again.
constexpr float kChar = 8.0F;

// The changed boxes joined into one (the tests below change one place, unless they say).
DrawList::Change change(const DrawList& now, const DrawList& shown, DrawList::Box& area) {
    std::vector<DrawList::Box> areas;
    const DrawList::Change result = now.changedAreas(shown, kChar, kChar, areas);
    EXPECT_EQ(result == DrawList::Change::Area, !areas.empty());
    for (std::size_t i = 0; i < areas.size(); ++i) {
        area = i == 0 ? areas[0]
                      : DrawList::Box{std::min(area.left, areas[i].left), std::min(area.top, areas[i].top),
                                      std::max(area.right, areas[i].right), std::max(area.bottom, areas[i].bottom)};
    }
    return result;
}

// A Live-tab-like frame: many fixed rows (a shape) and one number that changes.
void liveFrame(DrawList& list, const char* number, const int rows = 100) {
    list.begin(kBlack);
    for (int i = 0; i < rows; ++i) list.fill(100.0F, 50.0F + static_cast<float>(i), 80.0F, 1.0F, kWhite);
    list.text(300.0F, 400.0F, number, kWhite);
    list.fill(500.0F, 500.0F, 10.0F, 10.0F, kWhite);
}

TEST(DrawListChange, TheSameFrameIsNone) {
    DrawList a;
    DrawList b;
    liveFrame(a, "12");
    liveFrame(b, "12");
    DrawList::Box area;
    EXPECT_EQ(change(a, b, area), DrawList::Change::None);
}

TEST(DrawListChange, AChangedTextIsOnlyItsBox) {
    DrawList now;
    DrawList shown;
    liveFrame(shown, "12");
    liveFrame(now, "13");
    DrawList::Box area;
    ASSERT_EQ(change(now, shown, area), DrawList::Change::Area);
    EXPECT_FLOAT_EQ(area.left, 300.0F);
    EXPECT_FLOAT_EQ(area.right, 300.0F + 3 * kChar);
    EXPECT_FLOAT_EQ(area.top, 400.0F - kChar);
    EXPECT_FLOAT_EQ(area.bottom, 400.0F + 2 * kChar);
}

// A shape one row taller: the commands after it shift, but only the new row is drawn again.
TEST(DrawListChange, AnExtraRowIsOnlyThatRow) {
    DrawList now;
    DrawList shown;
    liveFrame(shown, "12", 100);
    liveFrame(now, "12", 101);
    DrawList::Box area;
    ASSERT_EQ(change(now, shown, area), DrawList::Change::Area);
    EXPECT_FLOAT_EQ(area.left, 100.0F);
    EXPECT_FLOAT_EQ(area.top, 150.0F);
    EXPECT_FLOAT_EQ(area.right, 180.0F);
    EXPECT_FLOAT_EQ(area.bottom, 151.0F);
    // And one row shorter: the row that went is drawn again (with the background).
    ASSERT_EQ(change(shown, now, area), DrawList::Change::Area);
    EXPECT_FLOAT_EQ(area.top, 150.0F);
    EXPECT_FLOAT_EQ(area.bottom, 151.0F);
}

TEST(DrawListChange, AMovedFillCoversBothPlaces) {
    DrawList now;
    DrawList shown;
    shown.begin(kBlack);
    shown.fill(10.0F, 10.0F, 5.0F, 5.0F, kWhite);
    now.begin(kBlack);
    now.fill(40.0F, 20.0F, 5.0F, 5.0F, kWhite);
    DrawList::Box area;
    ASSERT_EQ(change(now, shown, area), DrawList::Change::Area);
    EXPECT_FLOAT_EQ(area.left, 10.0F);
    EXPECT_FLOAT_EQ(area.top, 10.0F);
    EXPECT_FLOAT_EQ(area.right, 45.0F);
    EXPECT_FLOAT_EQ(area.bottom, 25.0F);
}

// Two commands both frames have, drawn in the other order: one counts as changed, so the overlap is drawn again.
TEST(DrawListChange, ASwappedOrderDrawsTheOverlapAgain) {
    DrawList now;
    DrawList shown;
    shown.begin(kBlack);
    shown.fill(0.0F, 0.0F, 10.0F, 10.0F, kWhite);
    shown.fill(5.0F, 5.0F, 10.0F, 10.0F, {9, 9, 9});
    now.begin(kBlack);
    now.fill(5.0F, 5.0F, 10.0F, 10.0F, {9, 9, 9});
    now.fill(0.0F, 0.0F, 10.0F, 10.0F, kWhite);
    DrawList::Box area;
    ASSERT_EQ(change(now, shown, area), DrawList::Change::Area);
    EXPECT_LE(area.left, 5.0F);
    EXPECT_GE(area.right, 10.0F);
}

// The steering arc at the top and the handbrake far right change together: two small boxes, not one round both.
TEST(DrawListChange, FarApartChangesAreSeparateAreas) {
    DrawList now;
    DrawList shown;
    liveFrame(shown, "12");
    shown.fill(900.0F, 700.0F, 10.0F, 10.0F, kWhite);
    liveFrame(now, "13");
    now.fill(900.0F, 690.0F, 10.0F, 20.0F, kWhite);
    std::vector<DrawList::Box> areas;
    ASSERT_EQ(now.changedAreas(shown, kChar, kChar, areas), DrawList::Change::Area);
    ASSERT_EQ(areas.size(), 2U);
    for (const DrawList::Box& box : areas) EXPECT_LT((box.right - box.left) * (box.bottom - box.top), 1000.0F);
}

TEST(DrawListChange, NeverMoreThanTheMostAreas) {
    DrawList now;
    DrawList shown;
    shown.begin(kBlack);
    now.begin(kBlack);
    for (int i = 0; i < 100; ++i) {
        const float at = static_cast<float>(i) * 50.0F;
        shown.fill(at, at, 2.0F, 2.0F, kWhite);
        now.fill(at, at, 2.0F, 2.0F, {1, 2, 3});
        for (DrawList* list : {&shown, &now}) {   // what stays between them
            list->fill(at + 10.0F, at, 2.0F, 2.0F, kWhite);
            list->fill(at + 20.0F, at, 2.0F, 2.0F, kWhite);
        }
    }
    std::vector<DrawList::Box> areas;
    ASSERT_EQ(now.changedAreas(shown, kChar, kChar, areas), DrawList::Change::Area);
    EXPECT_EQ(areas.size(), DrawList::kMaxAreas);
}

// Another tab: nothing in common; drawn whole rather than compared for long.
TEST(DrawListChange, AllDifferentIsCheapAndCorrect) {
    DrawList now;
    DrawList shown;
    shown.begin(kBlack);
    now.begin(kBlack);
    for (int i = 0; i < 5000; ++i) {
        shown.fill(static_cast<float>(i % 900), static_cast<float>(i / 900), 1.0F, 1.0F, kWhite);
        now.fill(static_cast<float>(i % 900), static_cast<float>(i / 900), 1.0F, 1.0F, {1, 2, 3});
    }
    std::vector<DrawList::Box> areas;
    EXPECT_EQ(now.changedAreas(shown, kChar, kChar, areas), DrawList::Change::Whole);
}

TEST(DrawListChange, AnotherBackgroundIsWhole) {
    DrawList now;
    DrawList shown;
    liveFrame(shown, "12");
    liveFrame(now, "12");
    now.begin(kWhite);
    DrawList::Box area;
    EXPECT_EQ(change(now, shown, area), DrawList::Change::Whole);
}

// The same command twice, one of them gone: the k-th matches the k-th, so the one left is not drawn again.
TEST(DrawListChange, RepeatedCommandsMatchInOrder) {
    DrawList now;
    DrawList shown;
    shown.begin(kBlack);
    shown.fill(1.0F, 1.0F, 2.0F, 2.0F, kWhite);
    shown.text(50.0F, 50.0F, "a", kWhite);
    shown.fill(1.0F, 1.0F, 2.0F, 2.0F, kWhite);
    now.begin(kBlack);
    now.fill(1.0F, 1.0F, 2.0F, 2.0F, kWhite);
    now.text(50.0F, 50.0F, "a", kWhite);
    DrawList::Box area;
    ASSERT_EQ(change(now, shown, area), DrawList::Change::Area);
    EXPECT_FLOAT_EQ(area.left, 1.0F);
    EXPECT_FLOAT_EQ(area.right, 3.0F);
}

TEST(DrawListChange, ATextAsLongAsAnotherStillCounts) {
    DrawList now;
    DrawList shown;
    liveFrame(shown, "12");
    liveFrame(now, "12");
    now.text(0.0F, 0.0F, "new", kWhite);
    DrawList::Box area;
    ASSERT_EQ(change(now, shown, area), DrawList::Change::Area);
    EXPECT_FLOAT_EQ(area.left, 0.0F);
    EXPECT_FLOAT_EQ(area.right, 4 * kChar);
}

// The promise present() relies on: drawing only the area over the shown picture gives the same pixels as drawing the
// whole frame. A small raster, random frames and random edits (a fixed generator: the same on every platform).
class Raster {
public:
    static constexpr int kSize = 64;
    void clear(const DrawList::Rgb c) { pixels_.assign(kSize * kSize, c); }
    // Every command as its box, clipped to [x0, x1) x [y0, y1).
    void draw(const DrawList& list, const int x0, const int y0, const int x1, const int y1) {
        for (int y = std::max(0, y0); y < std::min(kSize, y1); ++y) {
            for (int x = std::max(0, x0); x < std::min(kSize, x1); ++x) pixels_[y * kSize + x] = list.background();
        }
        for (const DrawList::Command& c : list.commands()) {
            const DrawList::Box b = DrawList::boxOf(c, 2.0F, 1.0F);
            // Texts paint less than their box (glyphs inside their cells).
            const bool fill = c.kind == DrawList::Command::Kind::Fill;
            const int left = static_cast<int>(b.left);
            const int top = static_cast<int>(fill ? b.top : c.y);
            const int right = static_cast<int>(fill ? b.right : c.x + 2.0F * static_cast<float>(c.text.size()));
            const int bottom = static_cast<int>(fill ? b.bottom : c.y + 1);
            for (int y = std::max({0, y0, top}); y < std::min({kSize, y1, bottom}); ++y) {
                for (int x = std::max({0, x0, left}); x < std::min({kSize, x1, right}); ++x) {
                    pixels_[y * kSize + x] = c.colour;
                }
            }
        }
    }
    [[nodiscard]] bool operator==(const Raster& other) const { return pixels_ == other.pixels_; }

private:
    std::vector<DrawList::Rgb> pixels_;
};

struct Lcg {
    std::uint32_t state = 12345;
    int next(const int below) {
        state = state * 1664525U + 1013904223U;
        return static_cast<int>((state >> 8) % static_cast<std::uint32_t>(below));
    }
};

struct Item {
    bool text = false;
    float x, y, w, h;
    DrawList::Rgb colour;
    std::string value;
};

void record(DrawList& list, const std::vector<Item>& items) {
    list.begin(kBlack);
    for (const Item& i : items) {
        if (i.text) {
            list.text(i.x, i.y, i.value, i.colour);
        } else {
            list.fill(i.x, i.y, i.w, i.h, i.colour);
        }
    }
}

Item randomItem(Lcg& r) {
    const DrawList::Rgb colour{static_cast<std::uint8_t>(r.next(4) * 60), 7, static_cast<std::uint8_t>(r.next(3))};
    const auto at = [&r](const int below) { return static_cast<float>(r.next(below)); };
    if (r.next(4) == 0) return {true, at(56), at(60), 0, 0, colour, std::string(1 + r.next(4), 'x')};
    return {false, at(60), at(60), 1 + at(12), 1 + at(12), colour, {}};
}

TEST(DrawListChange, DrawingTheAreaGivesTheWholeFramesPixels) {
    Lcg r;
    int areas = 0;
    for (int round = 0; round < 2000; ++round) {
        std::vector<Item> items;
        for (int n = r.next(30); n > 0; --n) items.push_back(randomItem(r));
        std::vector<Item> edited = items;
        for (int edits = 1 + r.next(3); edits > 0; --edits) {
            const int what = r.next(4);
            if (what == 0 || edited.empty()) {
                edited.insert(edited.begin() + r.next(static_cast<int>(edited.size()) + 1), randomItem(r));
            } else if (what == 1) {
                edited.erase(edited.begin() + r.next(static_cast<int>(edited.size())));
            } else if (what == 2) {
                edited[r.next(static_cast<int>(edited.size()))] = randomItem(r);
            } else {
                const int count = static_cast<int>(edited.size());
                std::swap(edited[r.next(count)], edited[r.next(count)]);
            }
        }
        DrawList shown;
        DrawList now;
        record(shown, items);
        record(now, edited);
        Raster screen;
        screen.clear(kWhite);
        screen.draw(shown, 0, 0, Raster::kSize, Raster::kSize);
        Raster whole;
        whole.clear(kWhite);
        whole.draw(now, 0, 0, Raster::kSize, Raster::kSize);
        std::vector<DrawList::Box> boxes;
        const DrawList::Change result = now.changedAreas(shown, 2.0F, 1.0F, boxes);
        if (result == DrawList::Change::Whole) {
            screen.draw(now, 0, 0, Raster::kSize, Raster::kSize);
        } else if (result == DrawList::Change::Area) {
            ++areas;
            for (const DrawList::Box& area : boxes) {
                screen.draw(now, static_cast<int>(std::floor(area.left)), static_cast<int>(std::floor(area.top)),
                            static_cast<int>(std::ceil(area.right)), static_cast<int>(std::ceil(area.bottom)));
            }
        }
        ASSERT_TRUE(screen == whole) << "round " << round;
    }
    EXPECT_GT(areas, 1000);   // most edits are drawn as an area, not the whole frame
}

}  // namespace
}  // namespace wheelbri
