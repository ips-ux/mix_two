// AI-generated (Claude Code). Start of AI-generated text.
// Tests for the default cue mode: Pioneer mode when no cue mode is saved,
// and a saved cue mode stays as the DJ chose it.

#include <gtest/gtest.h>

#include "engine/controls/cuecontrol.h"
#include "test/mixxxtest.h"

namespace {

const ConfigKey kCueDefaultKey("[Controls]", "CueDefault");

class CueDefaultTest : public MixxxTest {
  protected:
    void SetUp() override {
        config()->remove(kCueDefaultKey);
    }
};

TEST_F(CueDefaultTest, MissingKeyGivesPioneer) {
    ASSERT_FALSE(config()->exists(kCueDefaultKey));
    EXPECT_EQ(CueMode::Pioneer, kDefaultCueMode);
    EXPECT_EQ(CueMode::Pioneer, cueModeFromConfig(config()));
}

TEST_F(CueDefaultTest, SavedMixxxModeIsKept) {
    config()->setValue(kCueDefaultKey, static_cast<int>(CueMode::Mixxx));
    EXPECT_EQ(CueMode::Mixxx, cueModeFromConfig(config()));
}

TEST_F(CueDefaultTest, SavedPioneerIsKept) {
    config()->setValue(kCueDefaultKey, static_cast<int>(CueMode::Pioneer));
    EXPECT_EQ(CueMode::Pioneer, cueModeFromConfig(config()));
}

TEST_F(CueDefaultTest, SavedDenonIsKept) {
    config()->setValue(kCueDefaultKey, static_cast<int>(CueMode::Denon));
    EXPECT_EQ(CueMode::Denon, cueModeFromConfig(config()));
}

TEST_F(CueDefaultTest, UnknownValueGivesPioneer) {
    config()->setValue(kCueDefaultKey, 17);
    EXPECT_EQ(CueMode::Pioneer, cueModeFromConfig(config()));
    config()->setValue(kCueDefaultKey, -1);
    EXPECT_EQ(CueMode::Pioneer, cueModeFromConfig(config()));
}

TEST_F(CueDefaultTest, EmptyValueGivesPioneer) {
    config()->setValue(kCueDefaultKey, QString());
    EXPECT_EQ(CueMode::Pioneer, cueModeFromConfig(config()));
}

} // namespace
// End of AI-generated text.
