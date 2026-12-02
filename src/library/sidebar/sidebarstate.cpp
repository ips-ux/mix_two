// AI-generated (Hermes implementer subagent, opus 5.5). Start of AI-generated text.
#include "library/sidebar/sidebarstate.h"

#include <QUrl>

const ConfigKey kSidebarPathConfigKey =
        ConfigKey{QStringLiteral("[Library]"), QStringLiteral("sidebar_path")};

QString encodeSidebarState(const SidebarState& state) {
    if (state.isOverview()) {
        return QString();
    }
    // The percent-encoded key has no line break, so the first one ends it.
    return QString::fromLatin1(QUrl::toPercentEncoding(state.sectionKey)) +
            QChar('\n') + state.path.toString();
}

SidebarState decodeSidebarState(const QString& text) {
    const int lineBreak = text.indexOf(QChar('\n'));
    if (lineBreak < 0) {
        return SidebarState();
    }
    SidebarState state;
    state.sectionKey = QUrl::fromPercentEncoding(text.left(lineBreak).toLatin1());
    if (state.sectionKey.isEmpty()) {
        return SidebarState();
    }
    state.path = SidebarPath::fromString(text.mid(lineBreak + 1));
    return state;
}

// End of AI-generated text.
