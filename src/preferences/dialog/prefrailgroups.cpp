// AI-generated (Claude Code). Start of AI-generated text.
#include "preferences/dialog/prefrailgroups.h"

#include <QCoreApplication>
#include <QHash>

namespace mixxx::preferences {

namespace {

// The texts keep the translation context of the dialog.
QString trDlg(const char* text) {
    return QCoreApplication::translate("DlgPreferences", text);
}

} // namespace

QList<RailGroupSpec> railGroupSpecs() {
    return {
            {trDlg("Audio"),
                    {QStringLiteral("ic_preferences_soundhardware.svg"),
                            QStringLiteral("ic_preferences_crossfader.svg"),
                            QStringLiteral("ic_preferences_effects.svg"),
                            QStringLiteral("ic_preferences_replaygain.svg")}},
            {trDlg("Decks and hardware"),
                    {QStringLiteral("ic_preferences_decks.svg"),
                            kDeckSettingsIcon,
                            kControllersIcon,
                            QStringLiteral("ic_preferences_vinyl.svg"),
                            QStringLiteral("ic_preferences_autodj.svg")}},
            {trDlg("Library and analysis"),
                    {QStringLiteral("ic_preferences_library.svg"),
                            QStringLiteral("ic_preferences_bpmdetect.svg"),
                            QStringLiteral("ic_preferences_keydetect.svg"),
                            QStringLiteral("ic_preferences_modplug.svg")}},
            {trDlg("Display"),
                    {kInterfaceIcon,
                            kKeyboardIcon,
                            QStringLiteral("ic_preferences_waveforms.svg"),
                            QStringLiteral("ic_preferences_colors.svg")}},
            {trDlg("Record and stream"),
                    {QStringLiteral("ic_preferences_recording.svg"),
                            QStringLiteral("ic_preferences_broadcast.svg")}},
            {trDlg("About"), {kContributionsIcon}},
    };
}

QString railPageDescription(const QString& iconFile) {
    const QHash<QString, QString> descriptions = {
            {QStringLiteral("ic_preferences_soundhardware.svg"),
                    trDlg("Set the audio device, sample rate and outputs.")},
            {QStringLiteral("ic_preferences_crossfader.svg"),
                    trDlg("Set the crossfader and EQ behavior.")},
            {QStringLiteral("ic_preferences_effects.svg"),
                    trDlg("Set the effect units and the effects that show.")},
            {QStringLiteral("ic_preferences_replaygain.svg"),
                    trDlg("Set the track volume normalization.")},
            {QStringLiteral("ic_preferences_decks.svg"),
                    trDlg("Set the deck display and playback.")},
            {kDeckSettingsIcon,
                    trDlg("Set the player and mixer settings that go to your sticks.")},
            {kControllersIcon, trDlg("Connect and set your controllers.")},
            {QStringLiteral("ic_preferences_vinyl.svg"),
                    trDlg("Set the timecode vinyl inputs.")},
            {QStringLiteral("ic_preferences_autodj.svg"),
                    trDlg("Set the automatic track changes.")},
            {QStringLiteral("ic_preferences_library.svg"),
                    trDlg("Set the music folders and the track table.")},
            {QStringLiteral("ic_preferences_bpmdetect.svg"),
                    trDlg("Set how the app finds the beats.")},
            {QStringLiteral("ic_preferences_keydetect.svg"),
                    trDlg("Set how the app finds the key.")},
            {QStringLiteral("ic_preferences_modplug.svg"),
                    trDlg("Set the decoder for tracker files.")},
            {kInterfaceIcon, trDlg("Set the skin, the scale and the screen behavior.")},
            {kKeyboardIcon, trDlg("Set, clear or reset the keyboard shortcuts.")},
            {QStringLiteral("ic_preferences_waveforms.svg"),
                    trDlg("Set the waveform type and colors.")},
            {QStringLiteral("ic_preferences_colors.svg"),
                    trDlg("Set the hot cue and track colors.")},
            {QStringLiteral("ic_preferences_recording.svg"),
                    trDlg("Set the file format and the folder.")},
            {QStringLiteral("ic_preferences_broadcast.svg"),
                    trDlg("Set the stream servers.")},
            {kContributionsIcon,
                    trDlg("The Mixxx team made the base of Mix Two. Support their work.")},
    };
    // The pages of the single controllers have their own icons.
    return descriptions.value(iconFile, trDlg("Set the mapping for this controller."));
}

QList<RailGroup> groupRailPages(
        const QStringList& pageIcons, const QList<RailGroupSpec>& specs) {
    // Keyed by page: a page is taken once, whatever its icon.
    QList<bool> placed(pageIcons.size(), false);
    QList<RailGroup> result;
    for (const RailGroupSpec& spec : specs) {
        RailGroup group{spec.heading, {}};
        for (const QString& icon : spec.iconFiles) {
            for (int page = 0; page < pageIcons.size(); ++page) {
                if (!placed.at(page) && pageIcons.at(page) == icon) {
                    placed[page] = true;
                    group.pages.append(page);
                }
            }
        }
        if (!group.pages.isEmpty()) {
            result.append(group);
        }
    }
    RailGroup rest;
    for (int page = 0; page < pageIcons.size(); ++page) {
        if (!placed.at(page)) {
            rest.pages.append(page);
        }
    }
    if (!rest.pages.isEmpty()) {
        result.append(rest);
    }
    return result;
}

} // namespace mixxx::preferences

// End of AI-generated text.
