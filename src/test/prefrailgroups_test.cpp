// AI-generated (Claude Code). Start of AI-generated text.
// The rail of Preferences: every page is in it once, with its own subtitle,
// and every page icon is a file of the icon set.

#include "preferences/dialog/prefrailgroups.h"

#include <gtest/gtest.h>

#include <QDir>
#include <QFile>
#include <QSet>

#include "test/mixxxtest.h"

namespace {

using mixxx::preferences::groupRailPages;
using mixxx::preferences::RailGroup;
using mixxx::preferences::railGroupSpecs;
using mixxx::preferences::railPageDescription;

class PrefRailGroupsTest : public MixxxTest {};

QList<int> allPages(const QList<RailGroup>& groups) {
    QList<int> pages;
    for (const RailGroup& group : groups) {
        pages += group.pages;
    }
    return pages;
}

TEST_F(PrefRailGroupsTest, EveryPageIsInTheRailOnceAlsoWithTheSameIcon) {
    // Two pages with the same icon (the fault that hid the Interface page)
    // and a page that no group lists.
    const QStringList icons = {
            QStringLiteral("ic_preferences_soundhardware.svg"),
            mixxx::preferences::kInterfaceIcon,
            mixxx::preferences::kInterfaceIcon,
            QStringLiteral("ic_preferences_unknown.svg"),
            mixxx::preferences::kKeyboardIcon,
    };
    const QList<RailGroup> groups = groupRailPages(icons, railGroupSpecs());
    QList<int> pages = allPages(groups);
    std::sort(pages.begin(), pages.end());
    EXPECT_EQ(QList<int>({0, 1, 2, 3, 4}), pages);
    // The page without a group is last, under no heading.
    ASSERT_FALSE(groups.isEmpty());
    EXPECT_TRUE(groups.last().heading.isEmpty());
    EXPECT_EQ(QList<int>({3}), groups.last().pages);
}

TEST_F(PrefRailGroupsTest, EveryPageOfTheRealListIsInTheRailOnce) {
    // The icons of the pages that DlgPreferences makes, in its order.
    QStringList icons;
    for (const auto& spec : railGroupSpecs()) {
        icons += spec.iconFiles;
    }
    const QList<RailGroup> groups = groupRailPages(icons, railGroupSpecs());
    QList<int> pages = allPages(groups);
    std::sort(pages.begin(), pages.end());
    QList<int> expected;
    for (int i = 0; i < icons.size(); ++i) {
        expected.append(i);
    }
    EXPECT_EQ(expected, pages);
    for (const RailGroup& group : groups) {
        EXPECT_FALSE(group.heading.isEmpty());
    }
}

TEST_F(PrefRailGroupsTest, KeyboardHasItsOwnIconAndSubtitleBesideInterface) {
    EXPECT_NE(mixxx::preferences::kInterfaceIcon, mixxx::preferences::kKeyboardIcon);
    EXPECT_QSTRING_EQ(QStringLiteral("Set, clear or reset the keyboard shortcuts."),
            railPageDescription(mixxx::preferences::kKeyboardIcon));
    bool found = false;
    for (const auto& spec : railGroupSpecs()) {
        const int interfaceIndex = spec.iconFiles.indexOf(mixxx::preferences::kInterfaceIcon);
        if (interfaceIndex >= 0) {
            found = true;
            EXPECT_EQ(interfaceIndex + 1, spec.iconFiles.indexOf(mixxx::preferences::kKeyboardIcon));
        }
    }
    EXPECT_TRUE(found);
}

TEST_F(PrefRailGroupsTest, EveryPageHasItsOwnSubtitleAndIconFile) {
    const QString fallback = railPageDescription(QStringLiteral("ic_no_such_page.svg"));
    QSet<QString> icons;
    QSet<QString> descriptions;
    const QDir images(QDir(config()->getResourcePath()).filePath(
            QStringLiteral("images/preferences")));
    for (const auto& spec : railGroupSpecs()) {
        for (const QString& icon : spec.iconFiles) {
            EXPECT_FALSE(icons.contains(icon)) << icon.toStdString();
            icons.insert(icon);
            const QString description = railPageDescription(icon);
            EXPECT_NE(fallback, description) << icon.toStdString();
            EXPECT_FALSE(descriptions.contains(description)) << icon.toStdString();
            descriptions.insert(description);
            for (const char* theme : {"light", "dark"}) {
                EXPECT_TRUE(QFile::exists(images.filePath(
                        QString::fromLatin1(theme) + QChar('/') + icon)))
                        << theme << " " << icon.toStdString();
            }
        }
    }
}

} // namespace

// End of AI-generated text.
