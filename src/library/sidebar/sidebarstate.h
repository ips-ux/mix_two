#pragma once
// AI-generated (Hermes implementer subagent, opus 5.5). Start of AI-generated text.
// The saved place of the drill-in sidebar ([Library],sidebar_path): the open
// section of the Library page and the path in it. The sidebar opens there
// again at the next start (slice 7b).

#include <QString>

#include "library/sidebar/sidebarpath.h"
#include "preferences/configobject.h"

struct SidebarState {
    // The open section: "::library" (SidebarSections::libraryKey()), a stick
    // key (its root path), or empty for the overview.
    QString sectionKey;
    // From the section root (the model top for the Library) down to the
    // selected item, or to the open level when nothing in it is selected.
    SidebarPath path;

    bool isOverview() const {
        return sectionKey.isEmpty();
    }
    bool operator==(const SidebarState& other) const {
        return sectionKey == other.sectionKey && path == other.path;
    }
};

// [Library],sidebar_path
extern const ConfigKey kSidebarPathConfigKey;

// The time after the last navigation before the state is written (ms).
constexpr int kSidebarStateSaveDelayMs = 250;

// Text form: the percent-encoded section key, a newline, then
// SidebarPath::toString(). decode(encode(s)) == s for any key and label text.
QString encodeSidebarState(const SidebarState& state);
// Bad or empty text gives the overview (an empty state).
SidebarState decodeSidebarState(const QString& text);

// End of AI-generated text.
