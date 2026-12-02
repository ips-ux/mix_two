// AI-generated (Claude Code). Start of AI-generated text.
#include "library/sidebar/sidebarstyle.h"

#include <QCoreApplication>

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

// AI-generated (Hermes implementer subagent, opus 5.5). Start of AI-generated text.
// Slice 7a: the skin gives the default style, the profile can override it.
const ConfigKey kSidebarStyleChosenConfigKey =
        ConfigKey{QStringLiteral("[Library]"), QStringLiteral("sidebar_style_chosen")};

namespace {

bool isKnownStyleText(const QString& text) {
    const QString trimmed = text.trimmed();
    return trimmed == kTreeText || trimmed == kDrillInText;
}

} // namespace

QString sidebarSkinDefaultStyle(const QDomElement& librarySidebarNode) {
    return librarySidebarNode.firstChildElement(QStringLiteral("DefaultStyle")).text().trimmed();
}

SidebarStyle resolveSidebarStyle(const QString& configText, const QString& skinDefaultText) {
    if (isKnownStyleText(configText)) {
        return sidebarStyleFromString(configText);
    }
    // An unknown skin default gives the tree (sidebarStyleFromString).
    return sidebarStyleFromString(skinDefaultText);
}

QStringList sidebarStyleChoiceData() {
    return {QString(), kTreeText, kDrillInText};
}

QStringList sidebarStyleChoiceLabels() {
    return {QCoreApplication::translate("DlgPrefLibrary", "Skin default"),
            QCoreApplication::translate("DlgPrefLibrary", "Tree"),
            QCoreApplication::translate("DlgPrefLibrary", "Drill-in")};
}

QString sidebarStyleChoiceFromConfig(const UserSettingsPointer& pConfig) {
    const QString text = pConfig->getValueString(kSidebarStyleConfigKey).trimmed();
    return isKnownStyleText(text) ? text : QString();
}

void applySidebarStyleChoice(const UserSettingsPointer& pConfig, const QString& choice) {
    if (isKnownStyleText(choice)) {
        pConfig->setValue(kSidebarStyleConfigKey, choice.trimmed());
    } else {
        pConfig->remove(kSidebarStyleConfigKey);
    }
    pConfig->setValue(kSidebarStyleChosenConfigKey, 1);
}

bool migrateSidebarStyleConfig(const UserSettingsPointer& pConfig) {
    if (pConfig->exists(kSidebarStyleChosenConfigKey)) {
        return false;
    }
    bool removed = false;
    if (pConfig->getValueString(kSidebarStyleConfigKey).trimmed() == kTreeText) {
        removed = pConfig->remove(kSidebarStyleConfigKey);
    }
    pConfig->setValue(kSidebarStyleChosenConfigKey, 1);
    return removed;
}
// End of AI-generated text.

} // namespace library
} // namespace mixxx

// End of AI-generated text.
