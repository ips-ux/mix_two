#pragma once
// AI-generated (Claude Code). Start of AI-generated text.
// The preference that selects the library sidebar: the tree (default) or the
// drill-in sidebar that shows one level at a time.

#include <QDomElement>
#include <QString>
#include <QStringList>

#include "preferences/configobject.h"
#include "preferences/usersettings.h"

namespace mixxx {
namespace library {

enum class SidebarStyle {
    Tree,
    DrillIn,
};

// [Library],sidebar_style = tree | drillin
extern const ConfigKey kSidebarStyleConfigKey;

// Unknown or empty text gives the tree.
SidebarStyle sidebarStyleFromString(const QString& text);
QString sidebarStyleToString(SidebarStyle style);

// [Library],sidebar_slide = 1 (default) | 0: the sections slide when one
// opens, or change at once.
extern const ConfigKey kSidebarSlideConfigKey;
// The slide time in ms: 150 when the slide is on, else 0.
int sidebarSlideDurationMs(bool slideOn);

// AI-generated (Hermes implementer subagent, opus 5.5). Start of AI-generated text.
// Slice 7a: the skin gives the default style, the profile can override it.

// [Library],sidebar_style_chosen = 1: the value of sidebar_style is the DJ's
// choice. The preference page writes it on every Apply from now on, and the
// one-time clean-up writes it. Before, Apply always wrote "tree", also when
// the DJ never chose it, so a "tree" without this key is not a choice.
extern const ConfigKey kSidebarStyleChosenConfigKey;

// The text of the <DefaultStyle> child of a <LibrarySidebar> skin node,
// trimmed; empty when the node has none.
QString sidebarSkinDefaultStyle(const QDomElement& librarySidebarNode);

// The style to build: a config text "tree" / "drillin" wins; an empty or
// unknown config text gives the skin default; an empty or unknown skin
// default gives the tree.
SidebarStyle resolveSidebarStyle(const QString& configText, const QString& skinDefaultText);

// The preference page's choices, in order: the data (empty = "Skin default")
// and the labels ("Skin default", "Tree", "Drill-in").
QStringList sidebarStyleChoiceData();
QStringList sidebarStyleChoiceLabels();
// The choice the page shows for the config: "tree", "drillin", or empty
// ("Skin default") for an empty or unknown value.
QString sidebarStyleChoiceFromConfig(const UserSettingsPointer& pConfig);
// Writes the page's choice: empty removes sidebar_style; "tree" / "drillin"
// sets it. Always sets sidebar_style_chosen = 1.
void applySidebarStyleChoice(const UserSettingsPointer& pConfig, const QString& choice);

// One-time clean-up, called once at start before the skin loads: when
// sidebar_style_chosen is absent, a "tree" value (written by the old Apply,
// not chosen) is removed; "drillin" stays (the old default was the tree, so it
// was chosen). Then sidebar_style_chosen = 1, so the clean-up runs only once.
// Returns true when it removed a value.
bool migrateSidebarStyleConfig(const UserSettingsPointer& pConfig);
// End of AI-generated text.

} // namespace library
} // namespace mixxx

// End of AI-generated text.
