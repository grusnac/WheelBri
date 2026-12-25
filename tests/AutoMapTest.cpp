// SPDX-License-Identifier: GPL-3.0-or-later
#include "wheelbri/AutoMap.hpp"
#include "wheelbri/StartNeeds.hpp"

#include <gtest/gtest.h>

#include <algorithm>

using namespace wheelbri;

namespace {

constexpr DeviceId kWheelId{0x346E, 0x0005};
constexpr DeviceId kPedalsId{0x30B7, 0x1001};

// A rim with an Xbox-style face, a D-pad as four buttons, paddles and a Menu button; pedals on their own device.
Rig sampleRig() {
    Rig rig;
    RigDevice wheel;
    wheel.name = "Moza R3";
    wheel.id = kWheelId;
    wheel.kind = DeviceKind::Wheel;
    wheel.axes[0] = {"Wheel", "Steering"};
    wheel.buttons[0] = {"", "A"};
    wheel.buttons[1] = {"", "B"};
    wheel.buttons[2] = {"", "X"};
    wheel.buttons[3] = {"Cross", "Y"};
    wheel.buttons[4] = {"", "D Up"};
    wheel.buttons[5] = {"", "D Right"};
    wheel.buttons[6] = {"", "D Down"};
    wheel.buttons[7] = {"", "D Left"};
    wheel.buttons[12] = {"", "L Paddle"};
    wheel.buttons[13] = {"", "R Paddle"};
    wheel.buttons[35] = {"Start", "Menu"};   // not a core button: never maps itself
    wheel.buttons[20] = {"Horn", "Button"};
    RigDevice pedals;
    pedals.name = "Pedals";
    pedals.id = kPedalsId;
    pedals.kind = DeviceKind::Pedals;
    pedals.axes[1] = {"Gas", "Throttle"};
    pedals.axes[2] = {"", "Brake"};
    pedals.axes[3] = {"", "Clutch"};
    rig.devices = {wheel, pedals};
    return rig;
}

EmulatorConfig loadConfig(const std::string& text) {
    const auto parsed = IniDocument::parse(text);
    EXPECT_TRUE(parsed.errors.empty());
    auto result = loadEmulatorConfig(parsed.document);
    EXPECT_TRUE(result.errors.empty()) << (result.errors.empty() ? "" : result.errors.front());
    return result.config;
}

}  // namespace

TEST(AutoMap, G920TakesTheCoreInputsByWhatTheyAre) {
    const auto profile = makeProfile("g920");
    const AutoMapping found = autoMapping(sampleRig(), *profile, kWheelId);
    EXPECT_EQ(found.axes[MappingModel::kSteering], (SourceRef{{}, 0}));
    EXPECT_EQ(found.axes[MappingModel::kThrottle], (SourceRef{kPedalsId, 1}));
    EXPECT_EQ(found.axes[MappingModel::kBrake], (SourceRef{kPedalsId, 2}));
    EXPECT_EQ(found.axes[MappingModel::kClutch], (SourceRef{kPedalsId, 3}));
    EXPECT_EQ(found.hat, (std::array<SourceRef, 4>{SourceRef{{}, 4}, {{}, 5}, {{}, 6}, {{}, 7}}));
    EXPECT_EQ(found.buttons[0], (SourceRef{{}, 0}));    // A
    EXPECT_EQ(found.buttons[1], (SourceRef{{}, 1}));    // B
    EXPECT_EQ(found.buttons[2], (SourceRef{{}, 2}));    // X
    EXPECT_EQ(found.buttons[3], (SourceRef{{}, 3}));    // Y
    EXPECT_EQ(found.buttons[4], (SourceRef{{}, 13}));   // R Paddle
    EXPECT_EQ(found.buttons[5], (SourceRef{{}, 12}));   // L Paddle
    for (std::size_t t = 6; t < found.buttons.size(); ++t) EXPECT_FALSE(found.buttons[t].mapped()) << t;
    EXPECT_TRUE(found.notices.empty());
}

TEST(AutoMap, G923HasTheG920sCoreButtons) {
    const auto g920 = makeProfile("g920");
    const auto g923 = makeProfile("g923");
    for (std::size_t c = 0; c < kCoreButtonCount; ++c) {
        EXPECT_EQ(g923->coreButton(static_cast<CoreButton>(c)), g920->coreButton(static_cast<CoreButton>(c)));
    }
}

// The G25 and G27 have no A, B, X, Y: an Xbox-style rim's go on the black diamond by place.
TEST(AutoMap, G25AndG27PutTheFaceOnTheBlackDiamond) {
    for (const char* name : {"g25", "g27"}) {
        const auto profile = makeProfile(name);
        EXPECT_EQ(profile->buttonName(static_cast<std::size_t>(profile->coreButton(CoreButton::LPaddle))), "L Paddle");
        EXPECT_EQ(profile->buttonName(static_cast<std::size_t>(profile->coreButton(CoreButton::RPaddle))), "R Paddle");
        const AutoMapping found = autoMapping(sampleRig(), *profile, kWheelId);
        EXPECT_EQ(found.buttons[17], (SourceRef{{}, 0})) << name;   // A: bottom
        EXPECT_EQ(found.buttons[18], (SourceRef{{}, 1})) << name;   // B: right
        EXPECT_EQ(found.buttons[16], (SourceRef{{}, 2})) << name;   // X: left
        EXPECT_EQ(found.buttons[15], (SourceRef{{}, 3})) << name;   // Y: top
        EXPECT_EQ(found.buttons[4], (SourceRef{{}, 13})) << name;
        EXPECT_EQ(found.buttons[5], (SourceRef{{}, 12})) << name;
        EXPECT_FALSE(found.buttons[0].mapped()) << name;   // Red 1 is the user's to map
    }
    EXPECT_EQ(makeProfile("g25")->buttonName(17), "Blk bottom");
    EXPECT_EQ(makeProfile("g25")->buttonName(15), "Blk top");
}

// A Moza base gives its H-pattern shifter's gears as buttons 112-119 (Gear 1 .. Gear 7, Reverse).
Rig rigWithShifter() {
    Rig rig = sampleRig();
    for (std::size_t g = 0; g < kGearCount; ++g) rig.devices[0].buttons[112 + g] = {"", std::string(kGearKinds[g])};
    return rig;
}

// The gears go on the target's gears; the Logitech shifters have no 7th, so a Rig's Gear 7 maps nowhere.
TEST(AutoMap, TheShiftersGearsGoOnTheTargetsGears) {
    for (const auto& [name, first] : {std::pair{"g920", kG920FirstGear}, std::pair{"g923", kG923FirstGear},
                                      std::pair{"g25", kG25FirstGear}, std::pair{"g27", kG27FirstGear}}) {
        const auto profile = makeProfile(name);
        const AutoMapping found = autoMapping(rigWithShifter(), *profile, kWheelId);
        for (std::size_t g = 0; g < 6; ++g) {
            EXPECT_EQ(profile->buttonName(first + g), "Gear " + std::to_string(g + 1)) << name;
            EXPECT_EQ(found.buttons[first + g], (SourceRef{{}, static_cast<int>(112 + g)})) << name << " gear " << g;
        }
        const auto reverse = static_cast<std::size_t>(profile->gearButton(kReverseGear));
        EXPECT_EQ(profile->buttonName(reverse), "Gear R") << name;
        EXPECT_EQ(found.buttons[reverse], (SourceRef{{}, 119})) << name;
        EXPECT_EQ(profile->gearButton(6), -1) << name;
        for (const SourceRef& source : found.buttons) EXPECT_NE(source, (SourceRef{{}, 118})) << name;
        EXPECT_TRUE(found.notices.empty()) << name;
    }
}

// The TMX: the shifter's gears 1-7 and reverse go on its TH8A (Gear 7 too: the TH8A has one), the Rig's handbrake on
// its TSS Handbrake's lever. A target without a handbrake (the G920) takes none.
TEST(AutoMap, TmxTakesTheGearsAndTheHandbrake) {
    Rig rig = rigWithShifter();
    rig.devices[0].axes[3] = {"Hand", "Handbrake"};
    const auto tmx = makeProfile("tm_tmx");
    const AutoMapping found = autoMapping(rig, *tmx, kWheelId);
    for (std::size_t g = 0; g < kGearCount; ++g) {
        EXPECT_EQ(found.buttons[kTmxTh8aFirst + g], (SourceRef{{}, static_cast<int>(112 + g)})) << kGearKinds[g];
    }
    EXPECT_EQ(found.axes[MappingModel::kHandbrake], (SourceRef{{}, 3}));
    EXPECT_FALSE(found.buttons[kTmxTssFirst].mapped());   // TSS - and +: the user's to map
    EXPECT_TRUE(found.notices.empty());
    EXPECT_FALSE(autoMapping(rig, *makeProfile("g920"), kWheelId).axes[MappingModel::kHandbrake].mapped());

    EmulatorConfig config = loadConfig("[emulator]\nfrom_rig = true\ntarget_profile = tm_tmx\n");
    (void)applyRig(config, rig);
    EXPECT_EQ(config.mapper.handbrake.sourceAxis, 3);
    EXPECT_EQ(config.mapper.handbrake.sourceDevice, 0);
    EmulatorConfig own = loadConfig("[emulator]\nfrom_rig = true\ntarget_profile = tm_tmx\n[handbrake]\naxis = 5\n");
    (void)applyRig(own, rig);
    EXPECT_EQ(own.mapper.handbrake.sourceAxis, 5);   // a line wins
}

// The G25's sequential mode: the Rig's Shift up and Shift down go on its Shift up and Shift down (SequentialButtons);
// Mode switch never maps itself; a target without a sequential mode takes neither; a line wins.
TEST(AutoMap, G25TakesShiftUpAndDown) {
    Rig rig = sampleRig();
    rig.devices[0].buttons[40] = {"", "Shift up"};
    rig.devices[0].buttons[41] = {"", "Shift down"};
    const auto g25 = makeProfile("g25");
    const SequentialButtons seq = *g25->sequentialButtons();
    const AutoMapping found = autoMapping(rig, *g25, kWheelId);
    EXPECT_EQ(found.buttons[seq.shiftUp], (SourceRef{{}, 40}));
    EXPECT_EQ(found.buttons[seq.shiftDown], (SourceRef{{}, 41}));
    EXPECT_FALSE(found.buttons[seq.modeSwitch].mapped());
    EXPECT_TRUE(found.notices.empty());
    const AutoMapping g920 = autoMapping(rig, *makeProfile("g920"), kWheelId);
    for (const SourceRef& button : g920.buttons) EXPECT_NE(button, (SourceRef{{}, 40}));

    EmulatorConfig own = loadConfig("[emulator]\nfrom_rig = true\ntarget_profile = g25\n[buttons]\ntarget_" +
                                    std::to_string(seq.shiftUp) + " = 7\n");
    (void)applyRig(own, rig);
    EXPECT_EQ(own.mapper.buttonMap[seq.shiftUp], 7);    // a line wins
    EXPECT_EQ(own.mapper.buttonMap[seq.shiftDown], 41);

    rig.devices[0].buttons[42] = {"", "Shift up"};   // on two: neither, with a notice
    const AutoMapping twice = autoMapping(rig, *g25, kWheelId);
    EXPECT_FALSE(twice.buttons[seq.shiftUp].mapped());
    EXPECT_EQ(twice.notices.size(), 1U);
}

// A line wins over the Rig for a gear too, as for any button.
TEST(AutoMap, AGearsLineWins) {
    EmulatorConfig config =
        loadConfig("[emulator]\nfrom_rig = true\ntarget_profile = g920\n[buttons]\ntarget_12 = 30\n");
    (void)applyRig(config, rigWithShifter());
    EXPECT_EQ(config.mapper.buttonMap[12], 30);    // Gear 1: the line's
    EXPECT_EQ(config.mapper.buttonMap[13], 113);   // Gear 2: the Rig's
    EXPECT_EQ(config.mapper.buttonMap[11], 119);   // Gear R: the Rig's Reverse
}

// The G920's and G923's Gear R was button 18 until 2026-12-25 and is 11 now: a mapping saved with lines for 18 keeps its
// reverse (its own source, its secondaries, a game's values), and saving it writes 11.
TEST(AutoMap, AnOlderMappingsReverseMovesToItsNewButton) {
    for (const std::string target : {"g920", "g923"}) {
        const std::string base = "[emulator]\nfrom_rig = true\ntarget_profile = " + target +
                                 "\n[buttons]\ntarget_18 = 30\ntarget_18_or = 31\n"
                                 "[game_tuning]\nnfsunbound.button_18 = 32\nnfsunbound.button_18_or = 33\n";
        EmulatorConfig config = loadConfig(base);
        const GameTuning& tuning = config.gameTunings.at("nfsunbound");
        EXPECT_EQ(tuning.buttons.at(11), (SourceRef{{}, 32})) << target;
        EXPECT_EQ(tuning.buttons.count(18), 0U) << target;
        EXPECT_EQ(tuning.secondaries.count(11), 1U) << target;
        const MappingWriteResult written = writeMapping(base, mappingModel(config));
        ASSERT_TRUE(written.error.empty()) << written.error;
        const IniDocument ini = IniDocument::parse(written.text).document;
        EXPECT_EQ(ini.get("buttons", "target_11"), "30") << target;
        EXPECT_EQ(ini.get("buttons", "target_11_or"), "31") << target;
        EXPECT_EQ(ini.get("game_tuning", "nfsunbound.button_11"), "32") << target;
        EXPECT_EQ(ini.get("game_tuning", "nfsunbound.button_11_or"), "33") << target;
        for (const char* const old : {"target_18", "target_18_or"}) EXPECT_FALSE(ini.get("buttons", old)) << old;
        EXPECT_FALSE(ini.get("game_tuning", "nfsunbound.button_18")) << target;
        (void)applyRig(config, rigWithShifter());
        EXPECT_EQ(config.mapper.buttonMap[11], 30) << target;   // the line's, not the Rig's
        EXPECT_EQ(config.mapper.buttonMap[18], kUnmapped) << target;
    }
    // Reverse cleared by the user stays cleared; other Targets' 18 is a button of its own.
    EmulatorConfig cleared =
        loadConfig("[emulator]\nfrom_rig = true\ntarget_profile = g920\n[buttons]\ntarget_18 = -1\n");
    (void)applyRig(cleared, rigWithShifter());
    EXPECT_EQ(cleared.mapper.buttonMap[11], kUnmapped);
    const EmulatorConfig g25 =
        loadConfig("[emulator]\nfrom_rig = true\ntarget_profile = g25\n[buttons]\ntarget_18 = 30\n");
    EXPECT_EQ(g25.mapper.buttonMap[18], 30);
}

TEST(AutoMap, AKindOnTwoControlsMapsNeither) {
    Rig rig = sampleRig();
    rig.devices[1].buttons[0] = {"", "A"};   // a button box's A too
    const AutoMapping found = autoMapping(rig, *makeProfile("g920"), kWheelId);
    EXPECT_FALSE(found.buttons[0].mapped());
    ASSERT_EQ(found.notices.size(), 1U);
    EXPECT_EQ(found.notices.front(), "2 controls in the Rig are A: none is used");
}

TEST(AutoMap, NothingWithoutAKind) {
    Rig rig = sampleRig();
    rig.devices[1].axes[3] = {"Clutch", ""};   // named, but nothing picked under "It is"
    const AutoMapping found = autoMapping(rig, *makeProfile("g920"), kWheelId);
    EXPECT_FALSE(found.axes[MappingModel::kClutch].mapped());
    EXPECT_TRUE(autoMapping(Rig{}, *makeProfile("g920"), {}).notices.empty());
}

TEST(AutoMap, TheWheelIsTheMappingsOwn) {
    EXPECT_EQ(mappingWheel("", sampleRig()), kWheelId);
    EXPECT_EQ(mappingWheel("30b7:1001", sampleRig()), kPedalsId);
    EXPECT_EQ(mappingWheel("Moza", sampleRig()), DeviceId{});
    // Another wheel: the rig's wheel is an accessory then.
    const AutoMapping found = autoMapping(sampleRig(), *makeProfile("g920"), kPedalsId);
    EXPECT_EQ(found.axes[MappingModel::kSteering], (SourceRef{kWheelId, 0}));
    EXPECT_EQ(found.axes[MappingModel::kThrottle], (SourceRef{{}, 1}));
}

TEST(AutoMap, ApplyRigFillsWhatTheMappingLeavesOut) {
    EmulatorConfig config = loadConfig("[emulator]\nfrom_rig = true\ntarget_profile = g920\n");
    EXPECT_TRUE(config.fromRig);
    config.sourceDeviceMatch = "346e:0005";   // as the session sets it from the rig's wheel
    EXPECT_TRUE(applyRig(config, sampleRig()).empty());
    const MapperConfig& mapper = config.mapper;
    EXPECT_EQ(mapper.steering.sourceAxis, 0);
    EXPECT_EQ(mapper.steering.sourceDevice, 0);
    EXPECT_EQ(mapper.throttle.sourceAxis, 1);
    EXPECT_EQ(mapper.throttle.sourceDevice, 1);
    EXPECT_EQ(mapper.accessories[0], kPedalsId);
    EXPECT_EQ(mapper.accessoryCount(), 1U);
    EXPECT_EQ(mapper.hatButtons.up, 4);
    EXPECT_EQ(mapper.hatButtons.left, 7);
    EXPECT_EQ(mapper.buttonMap[0], 0);
    EXPECT_EQ(mapper.buttonMap[4], 13);
    EXPECT_EQ(mapper.buttonMap[5], 12);
    for (std::size_t t = 6; t < mapper.buttonMap.size(); ++t) EXPECT_EQ(mapper.buttonMap[t], kUnmapped) << t;
}

// A line wins over the Rig, -1 included; Invert is the mapping's own.
TEST(AutoMap, ALineWins) {
    EmulatorConfig config = loadConfig(
        "[emulator]\nfrom_rig = true\n[throttle]\naxis = 30b7:1001/5\n[brake]\ninvert = true\n"
        "[buttons]\ntarget_0 = -1\ntarget_6 = 35\n[hat]\nup = -1\n");
    (void)applyRig(config, sampleRig());
    const MapperConfig& mapper = config.mapper;
    EXPECT_EQ(mapper.throttle.sourceAxis, 5);
    EXPECT_EQ(mapper.brake.sourceAxis, 2);
    EXPECT_TRUE(mapper.brake.invert);
    EXPECT_EQ(mapper.buttonMap[0], kUnmapped);
    EXPECT_EQ(mapper.buttonMap[1], 1);
    EXPECT_EQ(mapper.buttonMap[6], 35);
    EXPECT_EQ(mapper.hatButtons.up, kUnmapped);
    EXPECT_EQ(mapper.hatButtons.right, 5);
}

// A mapping written before from_rig: as it was (unlisted buttons 1:1), the Rig is not read.
TEST(AutoMap, AnOlderMappingIsAsItWas) {
    EmulatorConfig config = loadConfig("[throttle]\naxis = 2\n");
    EXPECT_FALSE(config.fromRig);
    const MapperConfig before = config.mapper;
    EXPECT_TRUE(applyRig(config, sampleRig()).empty());
    EXPECT_EQ(config.mapper.buttonMap, before.buttonMap);
    EXPECT_EQ(config.mapper.buttonMap[7], 7);
    EXPECT_EQ(config.mapper.steering.sourceAxis, 0);
    EXPECT_EQ(config.mapper.hatButtons.up, kUnmapped);
}

// The mapping's own sources hold all accessory slots but three: the pedals and two boxes take them, the third box's
// D Left gets none.
TEST(AutoMap, AnAccessoryPastTheLimitIsLeftOut) {
    Rig rig = sampleRig();
    for (std::uint16_t pid = 1; pid <= 3; ++pid) {
        RigDevice box;
        box.id = {0x1234, pid};
        box.buttons[0] = {"", std::string(kAutoHatKinds[pid])};   // D Right, D Down, D Left on three more devices
        rig.devices.push_back(box);
        rig.devices[0].buttons[4 + pid] = {};
    }
    EmulatorConfig config = loadConfig("[emulator]\nfrom_rig = true\nsource_device = 346e:0005\n");
    for (std::size_t i = 0; i + 3 < MapperConfig::kMaxAccessories; ++i) {
        config.mapper.accessories[i] = {0x4321, static_cast<std::uint16_t>(0x0100 + i)};
    }
    const std::vector<std::string> notices = applyRig(config, rig);
    ASSERT_EQ(notices.size(), 1U);
    EXPECT_EQ(notices.front(), "1234:0003/0: at most " + std::to_string(MapperConfig::kMaxAccessories) +
                                   " accessories besides the wheel can be read at once");
    EXPECT_EQ(config.mapper.hatButtons.left, kUnmapped);
    EXPECT_NE(config.mapper.hatButtons.down, kUnmapped);
}

TEST(AutoMap, StartNeedsSeeTheRigsMapping) {
    EmulatorConfig config = loadConfig("[emulator]\nfrom_rig = true\n");
    const Rig rig = sampleRig();
    EXPECT_EQ(startNeeds(config, &rig).problem, kNoMapping);
    config.sourceDeviceMatch = "346e:0005";
    (void)applyRig(config, rig);
    EXPECT_EQ(startNeeds(config, &rig).problem, "");
}

// The Mapping tab: the Rig's sources shown, written with no line; a picked one is the user's.
TEST(AutoMap, TheMappingTabWritesOnlyWhatTheUserPicked) {
    const std::string base = "[emulator]\nfrom_rig = true\ntarget_profile = g920\n[brake]\ninvert = true\n";
    MappingModel model = mappingModel(loadConfig(base));
    const auto profile = makeProfile("g920");
    EXPECT_TRUE(followRig(model, sampleRig(), *profile).empty());
    EXPECT_EQ(model.buttons[0], (SourceRef{{}, 0}));
    EXPECT_EQ(model.axes[MappingModel::kThrottle], (SourceRef{kPedalsId, 1}));
    EXPECT_TRUE(controlsUsedTwice(model, *profile).empty());

    model.buttons[6] = {{}, 35};   // Menu <- Start, picked
    model.autoInputs.buttons[6] = false;
    model.hat[0] = {};             // D-pad Up cleared
    model.autoInputs.hat[0] = false;
    const MappingWriteResult written = writeMapping(base, model);
    ASSERT_TRUE(written.error.empty()) << written.error;
    const IniDocument ini = IniDocument::parse(written.text).document;
    EXPECT_EQ(ini.get("emulator", "from_rig"), "true");
    EXPECT_FALSE(ini.get("steering", "axis"));
    EXPECT_FALSE(ini.get("throttle", "axis"));
    EXPECT_EQ(ini.get("brake", "invert"), "true");
    EXPECT_FALSE(ini.get("buttons", "target_0"));
    EXPECT_FALSE(ini.get("buttons", "target_11"));
    EXPECT_EQ(ini.get("buttons", "target_6"), "35");
    EXPECT_EQ(ini.get("hat", "up"), "-1");
    EXPECT_FALSE(ini.get("hat", "right"));

    // Read back: the same.
    MappingModel back = mappingModel(loadConfig(written.text));
    (void)followRig(back, sampleRig(), *profile);
    EXPECT_EQ(back.buttons, model.buttons);
    EXPECT_EQ(back.hat, model.hat);
    EXPECT_EQ(back.axes, model.axes);
    EXPECT_EQ(back.autoInputs, model.autoInputs);
}

// Only the kinds the Rig maps by itself are one control's at most.
TEST(AutoMap, WhichKindsAreOneControlsOnly) {
    for (const char* kind : {"Steering", "Throttle", "Brake", "Clutch", "Handbrake", "D Up", "D Left", "A", "Y",
                             "R Paddle", "Gear 1", "Gear 7", "Reverse"}) {
        EXPECT_TRUE(isAutoKind(kind)) << kind;
    }
    for (const char* kind : {"", "Axis", "Button", "Horn", "throttle", "Shift up", "Gear R"}) {
        EXPECT_FALSE(isAutoKind(kind)) << kind;
    }
}
