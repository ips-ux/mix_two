// AI-generated (Claude Code). Start of AI-generated text.
#pragma once

#include <QList>
#include <QString>
#include <QStringList>

namespace mixxx::preferences {

/// The icon files of the pages that the rail and the page header name.
inline const QString kInterfaceIcon = QStringLiteral("ic_preferences_interface.svg");
inline const QString kKeyboardIcon = QStringLiteral("ic_preferences_keyboard.svg");
inline const QString kControllersIcon = QStringLiteral("ic_preferences_controllers.svg");
inline const QString kContributionsIcon = QStringLiteral("ic_preferences_contributions.svg");
/// The Deck Settings page uses the equalizer icon.
inline const QString kDeckSettingsIcon = QStringLiteral("ic_preferences_equalizers.svg");

/// A group of the rail: its heading and the icons of its pages, in order.
struct RailGroupSpec {
    QString heading;
    QStringList iconFiles;
};

/// A group of the rail as it is shown: the heading (empty for the pages
/// that no group lists) and the indexes of its pages in the page list.
struct RailGroup {
    QString heading;
    QList<int> pages;
};

/// The groups of the rail and the order of their pages.
QList<RailGroupSpec> railGroupSpecs();

/// The subtitle of a page under its title, by the page's icon file.
QString railPageDescription(const QString& iconFile);

/// Puts the pages (given by their icon files, in creation order) into the
/// groups. Every page is in exactly one group, also when two pages have
/// the same icon. A page whose icon no group lists goes into a last group
/// with an empty heading, so that it stays reachable. Empty groups are
/// left out.
QList<RailGroup> groupRailPages(
        const QStringList& pageIcons, const QList<RailGroupSpec>& specs);

} // namespace mixxx::preferences

// End of AI-generated text.
