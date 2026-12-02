// AI-generated (Claude Code). Start of AI-generated text.
#include "library/sidebar/sidebarstyle.h"

namespace mixxx {
namespace library {

namespace {

const QString kTreeText = QStringLiteral("tree");
const QString kDrillInText = QStringLiteral("drillin");

} // namespace

const ConfigKey kSidebarStyleConfigKey =
        ConfigKey{QStringLiteral("[Library]"), QStringLiteral("sidebar_style")};

SidebarStyle sidebarStyleFromString(const QString& text) {
    if (text.trimmed() == kDrillInText) {
        return SidebarStyle::DrillIn;
    }
    return SidebarStyle::Tree;
}

QString sidebarStyleToString(SidebarStyle style) {
    switch (style) {
    case SidebarStyle::DrillIn:
        return kDrillInText;
    case SidebarStyle::Tree:
        break;
    }
    return kTreeText;
}

const ConfigKey kSidebarSlideConfigKey =
        ConfigKey{QStringLiteral("[Library]"), QStringLiteral("sidebar_slide")};

int sidebarSlideDurationMs(bool slideOn) {
    return slideOn ? 150 : 0;
}

} // namespace library
} // namespace mixxx

// End of AI-generated text.
