// AI-generated (Claude Code). Start of AI-generated text.
#include "library/rekordbox/decksettingsstore.h"

#include <QUrl>
#include <QtDebug>

namespace mixxx {
namespace rekordbox {

namespace {

const QString kGlobalGroup = QStringLiteral("[DeckSettings]");
const QString kAdoptsGlobalItem = QStringLiteral("adoptsGlobal");

/// Only letters, digits and "-._~" stay, so the group is one word of the
/// settings file and ':' separates the parts.
QString encodePart(const QString& text) {
    return QString::fromLatin1(QUrl::toPercentEncoding(text));
}

} // namespace

DeckSettingsStore::DeckSettingsStore(UserSettingsPointer pConfig)
        : m_pConfig(std::move(pConfig)) {
}

QString DeckSettingsStore::globalGroup() {
    return kGlobalGroup;
}

QString DeckSettingsStore::stickGroup(const DeckSettingsStickKey& key) {
    return QStringLiteral("[DeckSettings:%1:%2]")
            .arg(encodePart(key.volume), encodePart(key.deviceName));
}

DeckSettings DeckSettingsStore::read(const QString& group, const DeckSettings& fallback) const {
    DeckSettings settings = fallback;
    for (const DeckSettingsOption& option : deckSettingsOptions()) {
        const ConfigKey configKey(group, QLatin1String(option.key));
        if (!m_pConfig->exists(configKey)) {
            continue;
        }
        const QString name = m_pConfig->getValueString(configKey);
        const std::optional<quint8> code = option.codeOf(name);
        if (!code) {
            qWarning() << "Deck settings: unknown value" << name << "of" << option.key
                       << "in" << group << "; the default is used";
            setDeckSettingsOptionCode(
                    &settings, option, deckSettingsOptionCode(DeckSettings{}, option));
            continue;
        }
        setDeckSettingsOptionCode(&settings, option, *code);
    }
    return settings;
}

void DeckSettingsStore::write(const QString& group, const DeckSettings& settings) {
    for (const DeckSettingsOption& option : deckSettingsOptions()) {
        const char* name = option.nameOf(deckSettingsOptionCode(settings, option));
        if (!name) {
            // Only an int field out of range can give this (the MIDI
            // channel); the file writer writes its default.
            m_pConfig->remove(ConfigKey(group, QLatin1String(option.key)));
            continue;
        }
        m_pConfig->setValue(ConfigKey(group, QLatin1String(option.key)), QString::fromLatin1(name));
    }
}

DeckSettings DeckSettingsStore::globalSettings() const {
    return read(kGlobalGroup, DeckSettings{});
}

void DeckSettingsStore::setGlobalSettings(const DeckSettings& settings) {
    write(kGlobalGroup, settings);
}

bool DeckSettingsStore::adoptsGlobal(const DeckSettingsStickKey& key) const {
    return m_pConfig->getValue<bool>(ConfigKey(stickGroup(key), kAdoptsGlobalItem), true);
}

void DeckSettingsStore::setAdoptsGlobal(const DeckSettingsStickKey& key, bool adopts) {
    m_pConfig->setValue(ConfigKey(stickGroup(key), kAdoptsGlobalItem), adopts);
}

DeckSettings DeckSettingsStore::stickSettings(const DeckSettingsStickKey& key) const {
    return read(stickGroup(key), globalSettings());
}

void DeckSettingsStore::setStickSettings(
        const DeckSettingsStickKey& key, const DeckSettings& settings) {
    write(stickGroup(key), settings);
}

DeckSettings DeckSettingsStore::effectiveSettingsFor(const DeckSettingsStickKey& key) const {
    // A stick without a volume identity cannot be told from another stick.
    if (key.volume.isEmpty() || adoptsGlobal(key)) {
        return globalSettings();
    }
    return stickSettings(key);
}

} // namespace rekordbox
} // namespace mixxx

// End of AI-generated text.
