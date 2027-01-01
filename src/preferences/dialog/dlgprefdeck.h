#pragma once

#include <memory>

#include "engine/controls/cuecontrol.h"
#include "engine/controls/ratecontrol.h"
#include "engine/defs_keylock.h"
#include "preferences/dialog/dlgpreferencepage.h"
#include "preferences/dialog/ui_dlgprefdeckdlg.h"
#include "preferences/interface.h"
#include "preferences/usersettings.h"
#include "util/parented_ptr.h"

class ControlProxy;
class ControlObject;
class QWidget;

namespace {
constexpr bool kDefaultCloneDeckOnLoad = true;
} // namespace

namespace {
const ConfigKey kConfigKeyLoadWhenDeckPlaying = ConfigKey("[Controls]", "LoadWhenDeckPlaying");
// Mix Two: Platter options > Scratch algorithm (EngineBuffer::ScratchAlgorithm).
const ConfigKey kConfigKeyScratchAlgorithm = ConfigKey("[App]", "scratch_algorithm");
const ConfigKey kConfigKeyAllowTrackLoadToPlayingDeck =
        ConfigKey("[Controls]", "AllowTrackLoadToPlayingDeck");
constexpr LoadWhenDeckPlaying kDefaultLoadWhenDeckPlaying = LoadWhenDeckPlaying::Reject;
} // namespace

class DlgPrefDeck : public DlgPreferencePage, public Ui::DlgPrefDeckDlg  {
    Q_OBJECT
  public:
    DlgPrefDeck(QWidget* parent,
            UserSettingsPointer pConfig);
    ~DlgPrefDeck() override;

  public slots:
    void slotUpdate() override;
    void slotApply() override;
    void slotResetToDefaults() override;

    void slotMoveIntroStartCheckbox(bool checked);
    void slotRateRangeComboBox(int index);
    void slotRateInversionCheckbox(bool invert);
    void slotKeyLockModeSelected(QAbstractButton*);
    void slotKeyUnlockModeSelected(QAbstractButton*);
    void slotRateTempCoarseSpinbox(double);
    void slotRateTempFineSpinbox(double);
    void slotRatePermCoarseSpinbox(double);
    void slotRatePermFineSpinbox(double);
    void slotSetTrackTimeDisplay(QAbstractButton*);
    void slotSetTrackTimeDisplay(double);
    void slotCueModeCombobox(int);
    void slotSetTrackLoadMode(int comboboxIndex);
    void slotAutoCueChanged(double value);
    void slotLoadWhenDeckPlayingIndexChanged(int comboboxIndex);
    void slotScratchAlgorithmIndexChanged(int comboboxIndex);
    void slotSyncTypeIndexChanged(int comboboxIndex);
    void slotCloneDeckOnLoadDoubleTapCheckbox(bool);
    void slotRateRampingModeLinearButton(bool);
    void slotRateRampSensitivitySlider(int);

    void slotTimeFormatChanged(double);

    void slotNumDecksChanged(double, bool initializing=false);
    void slotNumSamplersChanged(double, bool initializing=false);

    void slotUpdateSpeedAutoReset(bool);
    void slotUpdatePitchAutoReset(bool);

  private:
    // Because the CueDefault list is out of order, we have to set the combo
    // box using the user data, not the index.  Returns the index of the item
    // that has the corresponding userData. If the userdata is not in the list,
    // returns zero.
    int cueDefaultIndexByData(int userData) const;

    void setRateRangeForAllDecks(int rangePercent);
    void setRateDirectionForAllDecks(bool inverted);

    const UserSettingsPointer m_pConfig;

    const std::unique_ptr<ControlObject> m_pControlTrackTimeDisplay;
    const std::unique_ptr<ControlObject> m_pControlTrackTimeFormat;

    const parented_ptr<ControlProxy> m_pNumDecks;
    const parented_ptr<ControlProxy> m_pNumSamplers;

    QList<ControlProxy*> m_cueControls;
    QList<ControlProxy*> m_rateControls;
    QList<ControlProxy*> m_rateDirectionControls;
    QList<ControlProxy*> m_rateRangeControls;
    // AI-generated (Claude Code). Start of AI-generated text.
    // Mix Two: Vinyl Speed Adjust, one value for all decks
    // ([ChannelN],vinyl_brake_time and vinyl_start_time).
    QList<ControlProxy*> m_vinylBrakeControls;
    QList<ControlProxy*> m_vinylStartControls;
    // The values shown by slotUpdate: Apply writes all decks only when the
    // DJ changed a value, so other saved deck values stay.
    double m_vinylBrakeShown = 0.0;
    double m_vinylStartShown = 0.0;
    // End of AI-generated text.
    QList<ControlProxy*> m_keylockModeControls;
    QList<ControlProxy*> m_keyunlockModeControls;

    int m_iNumConfiguredDecks;
    int m_iNumConfiguredSamplers;

    TrackTime::DisplayMode m_timeDisplayMode;

    CueMode m_cueMode;

    bool m_bSetIntroStartAtMainCue;
    bool m_bCloneDeckOnLoadDoubleTap;

    int m_iRateRangePercent;
    bool m_bRateDownIncreasesSpeed;

    bool m_speedAutoReset;
    bool m_pitchAutoReset;
    KeylockMode m_keylockMode;
    KeyunlockMode m_keyunlockMode;
    SeekOnLoadMode m_seekOnLoadMode;
    LoadWhenDeckPlaying m_loadWhenDeckPlaying;
    // Mix Two: Platter options. EngineBuffer::ScratchAlgorithm as int.
    int m_scratchAlgorithm;
    std::unique_ptr<ControlProxy> m_pScratchAlgorithm;
    // Mix Two: Sync options ([App],sync_type and [App],sync_grid).
    std::unique_ptr<ControlProxy> m_pSyncType;
    std::unique_ptr<ControlProxy> m_pSyncGrid;
    // AI-generated (Claude Code). Start of AI-generated text.
    // Mix Two: [Controls],auto_cue (AUTO CUE); it writes CueRecall too.
    // End of AI-generated text.
    std::unique_ptr<ControlProxy> m_pAutoCue;
    // AI-generated (Claude Code). Start of AI-generated text.
    // Mix Two: the rekordbox Quantize settings and Memory Cue Call Lock
    // ([App] controls of LoadSettingsControls).
    std::unique_ptr<ControlProxy> m_pQuantizeSnap;
    std::unique_ptr<ControlProxy> m_pQuantizeHotcue;
    std::unique_ptr<ControlProxy> m_pQuantizeLoop;
    std::unique_ptr<ControlProxy> m_pQuantizeAllDecks;
    std::unique_ptr<ControlProxy> m_pMemoryCueCallLock;
    void updateDeckSettingCheckBoxes();
    // End of AI-generated text.
    void selectSyncOptions(int syncType, double syncGrid);

    RateControl::RampMode m_bRateRamping;
    int m_iRateRampSensitivity;
    double m_dRateTempCoarse;
    double m_dRateTempFine;
    double m_dRatePermCoarse;
    double m_dRatePermFine;
};
