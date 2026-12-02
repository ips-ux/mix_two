// AI-generated (Claude Code). Start of AI-generated text.
#include "library/rekordbox/decksettingspage.h"

#include <QDir>
#include <QFileInfo>
#include <QHash>
#include <QStorageInfo>
#include <QtDebug>

#include "library/export/stickeject.h"
#include "library/rekordbox/devicelibraryplusstick.h"
#include "moc_decksettingspage.cpp"

namespace mixxx {
namespace rekordbox {

namespace {

/// The device name of the export for a stick without a volume label.
const QString kDefaultDeviceName = QStringLiteral("Mix Two");

/// The PIONEER folder of a stick (any letter case), or the folder to make.
QString pioneerDirOf(const QString& stickRoot) {
    const QString found = dlpFindPathNoCase(stickRoot, QStringLiteral("PIONEER"));
    return found.isEmpty() ? QDir(stickRoot).filePath(QStringLiteral("PIONEER")) : found;
}

/// "touchAndRelease" gives "Touch And Release".
QString wordsOf(const QString& name) {
    QString words;
    for (int i = 0; i < name.size(); ++i) {
        const QChar c = name.at(i);
        if (i == 0) {
            words += c.toUpper();
        } else if (c.isUpper() || (c.isDigit() && !name.at(i - 1).isDigit())) {
            words += QLatin1Char(' ');
            words += c;
        } else {
            words += c;
        }
    }
    return words;
}

} // namespace

DeckSettingsStick deckSettingsStickAt(const QString& root) {
    DeckSettingsStick stick;
    stick.root = root;
    const QString volumeLabel = dlpStickInfo(root).volumeLabel;
    stick.key.deviceName = volumeLabel.isEmpty() ? kDefaultDeviceName : volumeLabel;
    stick.key.volume = makeSystemStickEjector()->volumeIdentity(QStorageInfo(root).rootPath());
    stick.label = volumeLabel.isEmpty() ? QDir::toNativeSeparators(root) : volumeLabel;
    return stick;
}

QString deckSettingsGroupName(DeckSettingsFile file) {
    switch (file) {
    case DeckSettingsFile::MySetting:
        return QStringLiteral("Player");
    case DeckSettingsFile::MySetting2:
        return QStringLiteral("Player 2");
    case DeckSettingsFile::DevSetting:
        return QStringLiteral("Device");
    case DeckSettingsFile::DjmMySetting:
        return QStringLiteral("Mixer");
    }
    return {};
}

QString deckSettingsOptionTitle(const DeckSettingsOption& option) {
    // The names that rekordbox and the players use.
    static const QHash<QString, QString> kTitles = {
            {QStringLiteral("onAirDisplay"), QStringLiteral("On Air Display")},
            {QStringLiteral("lcdBrightness"), QStringLiteral("LCD Brightness")},
            {QStringLiteral("ejectLoadLock"), QStringLiteral("Eject/Load Lock")},
            {QStringLiteral("playMode"), QStringLiteral("Play Mode / Auto Play Mode")},
            {QStringLiteral("hotCueAutoLoad"), QStringLiteral("Hot Cue Auto Load")},
            {QStringLiteral("padButtonBrightness"), QStringLiteral("Pad/Button Brightness")},
            {QStringLiteral("jogLcdBrightness"), QStringLiteral("Jog LCD Brightness")},
            {QStringLiteral("waveformOrPhaseMeter"), QStringLiteral("Waveform / Phase Meter")},
            {QStringLiteral("headphonesPreEq"), QStringLiteral("Headphones Pre EQ/Post EQ")},
            {QStringLiteral("beatFxQuantize"), QStringLiteral("Beat FX Quantize")},
            {QStringLiteral("midiChannel"), QStringLiteral("MIDI Channel")},
            {QStringLiteral("midiButtonType"), QStringLiteral("MIDI Button Type")},
            {QStringLiteral("crossfaderCurve"), QStringLiteral("Cross Fader Curve")},
            {QStringLiteral("channelFaderCurveLongFader"),
                    QStringLiteral("Channel Fader Curve (Long Fader)")},
    };
    const QString key = QString::fromLatin1(option.key);
    return kTitles.value(key, wordsOf(key));
}

QString deckSettingsValueTitle(
        const DeckSettingsOption& option, const DeckSettingsOptionValue& value) {
    const QString key = QString::fromLatin1(option.key);
    const QString name = QString::fromLatin1(value.name);
    if (key == QStringLiteral("tempoRange")) {
        return name == QStringLiteral("wide") ? QStringLiteral("WIDE")
                                              : QStringLiteral("%1%2%").arg(QChar(0x00B1), name);
    }
    static const QHash<QString, QString> kValues = {
            {QStringLiteral("cdj"), QStringLiteral("CDJ")},
            {QStringLiteral("rgb"), QStringLiteral("RGB")},
            {QStringLiteral("threeBand"), QStringLiteral("3Band")},
            {QStringLiteral("rekordboxSetting"), QStringLiteral("rekordbox SETTING")},
            {QStringLiteral("memory"), QStringLiteral("Memory")},
            {QStringLiteral("touchAndRelease"), QStringLiteral("Touch & Release")},
            {QStringLiteral("postEq"), QStringLiteral("Post EQ")},
            {QStringLiteral("preEq"), QStringLiteral("Pre EQ")},
            {QStringLiteral("monoSplit"), QStringLiteral("Mono Split")},
            {QStringLiteral("halfWaveform"), QStringLiteral("Half Waveform")},
            {QStringLiteral("fullWaveform"), QStringLiteral("Full Waveform")},
            {QStringLiteral("chineseSimplified"), QStringLiteral("Chinese (Simplified)")},
            {QStringLiteral("chineseTraditional"), QStringLiteral("Chinese (Traditional)")},
    };
    const auto it = kValues.constFind(name);
    if (it != kValues.constEnd()) {
        return it.value();
    }
    if (name.endsWith(QStringLiteral("dB"))) {
        return name.chopped(2) + QStringLiteral(" dB");
    }
    return wordsOf(name);
}

DeckSettingsPageModel::DeckSettingsPageModel(
        UserSettingsPointer pConfig, const QList<DeckSettingsStick>& sticks)
        : m_pConfig(pConfig) {
    DeckSettingsStore store(m_pConfig);
    m_global = store.globalSettings();
    for (const DeckSettingsStick& stick : sticks) {
        store.meetStick(stick.key, stick.root);
        StickEntry entry;
        entry.stick = stick;
        entry.own = store.stickSettings(stick.key);
        // The box is clear only when the stick has its own set and the set
        // differs from the global set.
        entry.adopts = stick.key.volume.isEmpty() || !store.hasStickSettings(stick.key) ||
                store.adoptsGlobal(stick.key) || entry.own == m_global;
        m_sticks.append(entry);
    }
}

int DeckSettingsPageModel::entryCount() const {
    return 1 + static_cast<int>(m_sticks.size());
}

QString DeckSettingsPageModel::entryLabel(int entry) const {
    if (entry < 1 || entry > m_sticks.size()) {
        return {};
    }
    return m_sticks.at(entry - 1).stick.label;
}

QString DeckSettingsPageModel::entryRoot(int entry) const {
    if (entry < 1 || entry > m_sticks.size()) {
        return {};
    }
    return m_sticks.at(entry - 1).stick.root;
}

int DeckSettingsPageModel::entryOfStick(const QString& root) const {
    for (int i = 0; i < m_sticks.size(); ++i) {
        if (QDir::cleanPath(m_sticks.at(i).stick.root) == QDir::cleanPath(root)) {
            return i + 1;
        }
    }
    return -1;
}

void DeckSettingsPageModel::setCurrent(int entry) {
    if (entry >= 0 && entry < entryCount()) {
        m_current = entry;
    }
}

bool DeckSettingsPageModel::showsInsertDeviceHint() const {
    return m_sticks.isEmpty();
}

bool DeckSettingsPageModel::showsAdoptCheckBox() const {
    return m_current > 0;
}

bool DeckSettingsPageModel::adoptsGlobal() const {
    return m_current > 0 && m_sticks.at(m_current - 1).adopts;
}

bool DeckSettingsPageModel::canChangeAdopt() const {
    return m_current > 0 && !m_sticks.at(m_current - 1).stick.key.volume.isEmpty();
}

void DeckSettingsPageModel::setAdoptsGlobal(bool adopts) {
    if (!canChangeAdopt()) {
        return;
    }
    StickEntry& entry = m_sticks[m_current - 1];
    if (entry.adopts != adopts) {
        entry.adopts = adopts;
        m_dirty = true;
    }
}

bool DeckSettingsPageModel::optionsEnabled() const {
    return m_current == 0 || !m_sticks.at(m_current - 1).adopts;
}

DeckSettings DeckSettingsPageModel::shownSettings() const {
    return optionsEnabled() && m_current > 0 ? m_sticks.at(m_current - 1).own : m_global;
}

bool DeckSettingsPageModel::setShownOption(const DeckSettingsOption& option, quint8 code) {
    if (!optionsEnabled()) {
        return false;
    }
    DeckSettings* pSet = m_current > 0 ? &m_sticks[m_current - 1].own : &m_global;
    DeckSettings changed = *pSet;
    if (!setDeckSettingsOptionCode(&changed, option, code)) {
        return false;
    }
    if (changed != *pSet) {
        *pSet = changed;
        m_dirty = true;
    }
    return true;
}

void DeckSettingsPageModel::resetShownToDefaults() {
    if (!optionsEnabled()) {
        return;
    }
    DeckSettings* pSet = m_current > 0 ? &m_sticks[m_current - 1].own : &m_global;
    if (*pSet != DeckSettings{}) {
        *pSet = DeckSettings{};
        m_dirty = true;
    }
}

bool DeckSettingsPageModel::importFromFolder(const QString& folder, QString* pError) {
    if (!optionsEnabled()) {
        if (pError) {
            *pError = QStringLiteral("The options of this stick are grey.");
        }
        return false;
    }
    // The folder with the files, a PIONEER folder or a stick root.
    QStringList candidates{folder};
    const QString pioneer = dlpFindPathNoCase(folder, QStringLiteral("PIONEER"));
    if (!pioneer.isEmpty()) {
        candidates.append(pioneer);
    }
    QString error;
    for (const QString& candidate : std::as_const(candidates)) {
        QStringList warnings;
        const std::optional<DeckSettings> read =
                readDeckSettingsFiles(candidate, &error, &warnings);
        if (!read) {
            continue;
        }
        for (const QString& warning : std::as_const(warnings)) {
            qWarning() << "Imported deck settings:" << warning;
        }
        DeckSettings* pSet = m_current > 0 ? &m_sticks[m_current - 1].own : &m_global;
        *pSet = *read;
        m_dirty = true;
        return true;
    }
    if (pError) {
        *pError = error;
    }
    return false;
}

DeckSettingsPageModel::ApplyResult DeckSettingsPageModel::apply() {
    ApplyResult result;
    if (!m_dirty) {
        return result;
    }
    DeckSettingsStore store(m_pConfig);
    store.applyGlobalSettings(m_global);
    for (const StickEntry& entry : std::as_const(m_sticks)) {
        if (entry.stick.key.volume.isEmpty()) {
            continue;
        }
        if (!entry.adopts) {
            store.setStickSettings(entry.stick.key, entry.own);
        }
        store.setAdoptsGlobal(entry.stick.key, entry.adopts);
    }
    for (const StickEntry& entry : std::as_const(m_sticks)) {
        const DeckSettings wanted = store.effectiveSettingsFor(entry.stick.key);
        const QString pioneerDir = pioneerDirOf(entry.stick.root);
        if (readDeckSettingsFiles(pioneerDir) == wanted) {
            continue;
        }
        QString error;
        if (writeDeckSettingsFiles(pioneerDir, wanted, &error)) {
            result.writtenRoots.append(entry.stick.root);
        } else {
            result.errors.append(QStringLiteral("%1: %2").arg(entry.stick.label, error));
        }
    }
    m_dirty = false;
    return result;
}

bool shouldOfferDeckSettings(const DeckSettingsStore& store,
        const DeckSettingsStickKey& key,
        bool offeredInThisConnection) {
    return !offeredInThisConnection && !key.volume.isEmpty() && !store.hasStickSettings(key);
}

bool assignGlobalDeckSettings(
        UserSettingsPointer pConfig, const DeckSettingsStick& stick, QString* pError) {
    DeckSettingsStore store(pConfig);
    if (!stick.key.volume.isEmpty()) {
        store.setAdoptsGlobal(stick.key, true);
    }
    return writeDeckSettingsFiles(
            pioneerDirOf(stick.root), store.effectiveSettingsFor(stick.key), pError);
}

DeckSettingsSticks* DeckSettingsSticks::instance() {
    static DeckSettingsSticks sticks;
    return &sticks;
}

void DeckSettingsSticks::add(const DeckSettingsStick& stick) {
    for (DeckSettingsStick& known : m_sticks) {
        if (known.root == stick.root) {
            known = stick;
            emit sticksChanged();
            return;
        }
    }
    m_sticks.append(stick);
    emit sticksChanged();
}

void DeckSettingsSticks::remove(const QString& root) {
    const auto removed = m_sticks.removeIf([&root](const DeckSettingsStick& stick) {
        return stick.root == root;
    });
    if (removed > 0) {
        emit sticksChanged();
    }
}

void DeckSettingsSticks::requestOwnSettings(const QString& root) {
    emit ownSettingsRequested(root);
}

} // namespace rekordbox
} // namespace mixxx

// End of AI-generated text.
