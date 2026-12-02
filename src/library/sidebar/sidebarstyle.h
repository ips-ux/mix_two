#pragma once
// AI-generated (Claude Code). Start of AI-generated text.
// The preference that selects the library sidebar: the tree (default) or the
// drill-in sidebar that shows one level at a time.

#include <QString>

#include "preferences/configobject.h"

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

} // namespace library
} // namespace mixxx

// End of AI-generated text.
