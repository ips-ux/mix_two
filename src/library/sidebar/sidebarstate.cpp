// AI-generated (Hermes implementer subagent, opus 5.5). Start of AI-generated text.
#include "library/sidebar/sidebarstate.h"

#include <QUrl>

const ConfigKey kSidebarPathConfigKey =
        ConfigKey{QStringLiteral("[Library]"), QStringLiteral("sidebar_path")};

QString encodeSidebarState(const SidebarState& state) {
    if (state.isOverview()) {
        return QString();
    }
    // The config file holds one key per line, so the separator must not be a
    // line break. Both halves are percent-encoded, so ';' never occurs in
    // them, and the first one ends the key.
    return QString::fromLatin1(QUrl::toPercentEncoding(state.sectionKey)) +
            QChar(';') + state.path.toString();
}

SidebarState decodeSidebarState(const QString& text) {
    const int separator = text.indexOf(QChar(';'));
    if (separator < 0) {
        return SidebarState();
    }
    SidebarState state;
    state.sectionKey = QUrl::fromPercentEncoding(text.left(separator).toLatin1());
    if (state.sectionKey.isEmpty()) {
        return SidebarState();
    }
    state.path = SidebarPath::fromString(text.mid(separator + 1));
    return state;
}

// End of AI-generated text.
