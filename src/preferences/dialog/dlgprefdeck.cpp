#include "preferences/dialog/dlgprefdeck.h"

#include <QDoubleSpinBox>

#include "control/controlobject.h"
#include "control/controlproxy.h"
#include "defs_urls.h"
#include "engine/controls/ratecontrol.h"
#include "engine/enginebuffer.h"
#include "engine/sync/enginesync.h"
#include "mixer/basetrackplayer.h"
#include "mixer/playermanager.h"
#include "moc_dlgprefdeck.cpp"
#include "preferences/usersettings.h"
#include "util/duration.h"

namespace {
constexpr int kDefaultRateRangePercent = 8;
constexpr double kRateDirectionInverted = -1;
constexpr bool kDefaultRateDirectionInverted = true;
constexpr RateControl::RampMode kDefaultRampingMode = RateControl::RampMode::Stepping;
constexpr double kDefaultTemporaryRateChangeCoarse = 4.00; // percent
constexpr double kDefaultTemporaryRateChangeFine = 2.00;
constexpr double kDefaultPermanentRateChangeCoarse = 0.50;
constexpr double kDefaultPermanentRateChangeFine = 0.05;
constexpr int kDefaultRateRampSensitivity = 250;
constexpr double kDefaultPositionDisplayType =
        static_cast<double>(TrackTime::DisplayMode::ELAPSED_AND_REMAINING);
// bool kDefaultCloneDeckOnLoad is defined in header file to make it available
// to playermanager.cpp
const QString kAppGroup = QStringLiteral("[App]");
const QString kControlsGroup = QStringLiteral("[Controls]");
} // namespace

DlgPrefDeck::DlgPrefDeck(QWidget* parent, UserSettingsPointer pConfig)
        : DlgPreferencePage(parent),
          m_pConfig(pConfig),
          m_pControlTrackTimeDisplay(std::make_unique<ControlObject>(
                  ConfigKey(kControlsGroup, QStringLiteral("ShowDurationRemaining")))),
          m_pControlTrackTimeFormat(std::make_unique<ControlObject>(
                  ConfigKey(kControlsGroup, QStringLiteral("TimeFormat")))),
          m_pNumDecks(make_parented<ControlProxy>(
                  kAppGroup, QStringLiteral("num_decks"), this)),
          m_pNumSamplers(make_parented<ControlProxy>(
                  kAppGroup, QStringLiteral("num_samplers"), this)),
          m_iNumConfiguredDecks(0),
          m_iNumConfiguredSamplers(0) {
    setupUi(this);
    // Create text color for the cue mode link "?" to the manual
    createLinkColor();

    m_pNumDecks->connectValueChanged(this, [=, this](double value) { slotNumDecksChanged(value); });
    slotNumDecksChanged(m_pNumDecks->get(), true);

    m_pNumSamplers->connectValueChanged(
            this, [=, this](double value) { slotNumSamplersChanged(value); });
    slotNumSamplersChanged(m_pNumSamplers->get(), true);

    // Set default value in config file and control objects, if not present
    // Mix Two: the default is Pioneer mode; a saved cue mode is kept.
    int cueDefaultValue = static_cast<int>(cueModeFromConfig(m_pConfig));

    // Update combo box
    ComboBoxCueMode->addItem(tr("Mixxx mode"), static_cast<int>(CueMode::Mixxx));
    ComboBoxCueMode->addItem(tr("Mixxx mode (no blinking)"), static_cast<int>(CueMode::MixxxNoBlinking));
    ComboBoxCueMode->addItem(tr("Pioneer mode"), static_cast<int>(CueMode::Pioneer));
    ComboBoxCueMode->addItem(tr("Denon mode"), static_cast<int>(CueMode::Denon));
    ComboBoxCueMode->addItem(tr("Numark mode"), static_cast<int>(CueMode::Numark));
    ComboBoxCueMode->addItem(tr("CUP mode"), static_cast<int>(CueMode::CueAndPlay));
    const int cueModeIndex = cueDefaultIndexByData(cueDefaultValue);
    ComboBoxCueMode->setCurrentIndex(cueModeIndex);
    slotCueModeCombobox(cueModeIndex);
    for (ControlProxy* pControl : std::as_const(m_cueControls)) {
        pControl->set(static_cast<int>(m_cueMode));
    }
    connect(ComboBoxCueMode,
            QOverload<int>::of(&QComboBox::currentIndexChanged),
            this,
            &DlgPrefDeck::slotCueModeCombobox);

    // Track time display configuration
    connect(m_pControlTrackTimeDisplay.get(),
            &ControlObject::valueChanged,
            this,
            QOverload<double>::of(&DlgPrefDeck::slotSetTrackTimeDisplay));

    double positionDisplayType = m_pConfig->getValue(
            ConfigKey(kControlsGroup, QStringLiteral("PositionDisplay")),
            kDefaultPositionDisplayType);
    if (positionDisplayType ==
            static_cast<double>(TrackTime::DisplayMode::REMAINING)) {
        radioButtonRemaining->setChecked(true);
        m_pControlTrackTimeDisplay->set(
            static_cast<double>(TrackTime::DisplayMode::REMAINING));
    } else if (positionDisplayType ==
                   static_cast<double>(TrackTime::DisplayMode::ELAPSED_AND_REMAINING)) {
        radioButtonElapsedAndRemaining->setChecked(true);
        m_pControlTrackTimeDisplay->set(
            static_cast<double>(TrackTime::DisplayMode::ELAPSED_AND_REMAINING));
    } else {
        radioButtonElapsed->setChecked(true);
        m_pControlTrackTimeDisplay->set(
            static_cast<double>(TrackTime::DisplayMode::ELAPSED));
    }
    connect(buttonGroupTrackTime,
            QOverload<QAbstractButton*>::of(&QButtonGroup::buttonClicked),
            this,
            QOverload<QAbstractButton*>::of(
                    &DlgPrefDeck::slotSetTrackTimeDisplay));

    // display time format
    connect(m_pControlTrackTimeFormat.get(),
            &ControlObject::valueChanged,
            this,
            &DlgPrefDeck::slotTimeFormatChanged);

    // Track Display model
    comboBoxTimeFormat->clear();

    comboBoxTimeFormat->addItem(tr("mm:ss%1zz - Traditional")
                                .arg(mixxx::DurationBase::kDecimalSeparator),
                                static_cast<int>
                                (TrackTime::DisplayFormat::TRADITIONAL));

    comboBoxTimeFormat->addItem(tr("mm:ss - Traditional (Coarse)"),
                                static_cast<int>
                                (TrackTime::DisplayFormat::TRADITIONAL_COARSE));

    comboBoxTimeFormat->addItem(tr("s%1zz - Seconds")
                                .arg(mixxx::DurationBase::kDecimalSeparator),
                                static_cast<int>
                                (TrackTime::DisplayFormat::SECONDS));

    comboBoxTimeFormat->addItem(tr("sss%1zz - Seconds (Long)")
                                .arg(mixxx::DurationBase::kDecimalSeparator),
                                static_cast<int>
                                (TrackTime::DisplayFormat::SECONDS_LONG));

    comboBoxTimeFormat->addItem(tr("s%1sss%2zz - Kiloseconds")
                                .arg(QString(mixxx::DurationBase::kDecimalSeparator),
                                     QString(mixxx::DurationBase::kKiloGroupSeparator)),
                                static_cast<int>
                                (TrackTime::DisplayFormat::KILO_SECONDS));

    double time_format = static_cast<double>(
            m_pConfig->getValue(
                    ConfigKey(kControlsGroup, QStringLiteral("TimeFormat")),
                    static_cast<int>(TrackTime::DisplayFormat::TRADITIONAL)));
    m_pControlTrackTimeFormat->set(time_format);
    comboBoxTimeFormat->setCurrentIndex(
                comboBoxTimeFormat->findData(time_format));

    comboBoxLoadPoint->addItem(tr("Intro start"), static_cast<int>(SeekOnLoadMode::IntroStart));
    comboBoxLoadPoint->addItem(tr("Main cue"), static_cast<int>(SeekOnLoadMode::MainCue));
    comboBoxLoadPoint->addItem(tr("First hotcue"), static_cast<int>(SeekOnLoadMode::FirstHotcue));
    comboBoxLoadPoint->addItem(tr("First sound (skip silence)"), static_cast<int>(SeekOnLoadMode::FirstSound));
    comboBoxLoadPoint->addItem(tr("Beginning of track"), static_cast<int>(SeekOnLoadMode::Beginning));
    // AI-generated (Claude Code). Start of AI-generated text.
    comboBoxLoadPoint->addItem(tr("Memory cue or hot cue nearest the start"),
            static_cast<int>(SeekOnLoadMode::NearestCue));
    // End of AI-generated text.
    bool seekModeExisted = m_pConfig->exists(
            ConfigKey(kControlsGroup, QStringLiteral("CueRecall")));
    int seekMode = m_pConfig->getValue(ConfigKey(kControlsGroup, QStringLiteral("CueRecall")),
            static_cast<int>(SeekOnLoadMode::IntroStart));
    comboBoxLoadPoint->setCurrentIndex(
            comboBoxLoadPoint->findData(seekMode));
    m_seekOnLoadMode = static_cast<SeekOnLoadMode>(seekMode);
    connect(comboBoxLoadPoint,
            QOverload<int>::of(&QComboBox::currentIndexChanged),
            this,
            &DlgPrefDeck::slotSetTrackLoadMode);
    // AI-generated (Claude Code). Start of AI-generated text.
    // AUTO CUE ([Controls],auto_cue) also writes CueRecall: follow it.
    m_pAutoCue = std::make_unique<ControlProxy>(
            kControlsGroup, QStringLiteral("auto_cue"), this, ControlFlag::AllowMissingOrInvalid);
    m_pAutoCue->connectValueChanged(this, &DlgPrefDeck::slotAutoCueChanged);
    // The rekordbox Quantize settings and Memory Cue Call Lock.
    const auto makeAppProxy = [this](const QString& item) {
        return std::make_unique<ControlProxy>(
                kAppGroup, item, this, ControlFlag::AllowMissingOrInvalid);
    };
    m_pQuantizeSnap = makeAppProxy(QStringLiteral("quantize_snap"));
    m_pQuantizeHotcue = makeAppProxy(QStringLiteral("quantize_hotcue"));
    m_pQuantizeLoop = makeAppProxy(QStringLiteral("quantize_loop"));
    m_pQuantizeAllDecks = makeAppProxy(QStringLiteral("quantize_all_decks"));
    m_pMemoryCueCallLock = makeAppProxy(QStringLiteral("memory_cue_call_lock"));
    updateDeckSettingCheckBoxes();
    // End of AI-generated text.

    comboBoxLoadWhenDeckPlaying->addItem(
            tr("Reject"), static_cast<int>(LoadWhenDeckPlaying::Reject));
    comboBoxLoadWhenDeckPlaying->addItem(tr("Allow, but stop deck"),
            static_cast<int>(LoadWhenDeckPlaying::AllowButStopDeck));
    comboBoxLoadWhenDeckPlaying->addItem(tr("Allow, play from load point"),
            static_cast<int>(LoadWhenDeckPlaying::Allow));
    int loadWhenDeckPlaying;
    if (m_pConfig->exists(kConfigKeyLoadWhenDeckPlaying)) {
        loadWhenDeckPlaying = m_pConfig->getValueString(kConfigKeyLoadWhenDeckPlaying).toInt();
    } else {
        // upgrade from older versions
        if (m_pConfig->getValue(kConfigKeyAllowTrackLoadToPlayingDeck, false)) {
            loadWhenDeckPlaying = static_cast<int>(LoadWhenDeckPlaying::Allow);
        } else {
            loadWhenDeckPlaying = static_cast<int>(kDefaultLoadWhenDeckPlaying);
        }
    }
    comboBoxLoadWhenDeckPlaying->setCurrentIndex(
            comboBoxLoadWhenDeckPlaying->findData(loadWhenDeckPlaying));
    m_loadWhenDeckPlaying = static_cast<LoadWhenDeckPlaying>(loadWhenDeckPlaying);
    connect(comboBoxLoadWhenDeckPlaying,
            QOverload<int>::of(&QComboBox::currentIndexChanged),
            this,
            &DlgPrefDeck::slotLoadWhenDeckPlayingIndexChanged);

    // Mix Two: Platter options. Each algorithm is named after where it comes
    // from and that version, so later ones can sit next to them.
    for (const auto algorithm : EngineBuffer::kScratchAlgorithms) {
        QString name;
        switch (algorithm) {
        case EngineBuffer::ScratchAlgorithm::Mixxx:
            name = tr("Mixxx (2.7)");
            break;
        case EngineBuffer::ScratchAlgorithm::Rekordbox:
            name = tr("Rekordbox (6.8.5)");
            break;
        }
        comboBoxScratchAlgorithm->addItem(name, static_cast<int>(algorithm));
    }
    m_pScratchAlgorithm = std::make_unique<ControlProxy>(
            kAppGroup, QStringLiteral("scratch_algorithm"), this);
    m_scratchAlgorithm = static_cast<int>(m_pConfig->getValue(
            kConfigKeyScratchAlgorithm, EngineBuffer::defaultScratchAlgorithm()));
    comboBoxScratchAlgorithm->setCurrentIndex(
            comboBoxScratchAlgorithm->findData(m_scratchAlgorithm));
    connect(comboBoxScratchAlgorithm,
            QOverload<int>::of(&QComboBox::currentIndexChanged),
            this,
            &DlgPrefDeck::slotScratchAlgorithmIndexChanged);

    // Mix Two: Sync options, Pioneer's BEAT SYNC / BPM SYNC.
    comboBoxSyncType->addItem(tr("BPM Sync"),
            static_cast<int>(EngineSync::SyncType::BpmSync));
    comboBoxSyncType->setItemData(0,
            tr("Sync matches the tempo only. Start the track on the beat and "
               "line it up with the jog wheel."),
            Qt::ToolTipRole);
    comboBoxSyncType->addItem(tr("Grid Lock"),
            static_cast<int>(EngineSync::SyncType::GridLock));
    comboBoxSyncType->setItemData(1,
            tr("Sync matches the tempo and locks the beats: a synced track "
               "snaps to the nearest beat of the grid below when it starts."),
            Qt::ToolTipRole);
    comboBoxSyncGrid->addItem(QStringLiteral("1/8"), 0.125);
    comboBoxSyncGrid->addItem(QStringLiteral("1/4"), 0.25);
    comboBoxSyncGrid->addItem(QStringLiteral("1/2"), 0.5);
    comboBoxSyncGrid->addItem(tr("Whole"), 1.0);
    m_pSyncType = std::make_unique<ControlProxy>(kSyncTypeConfigKey, this);
    m_pSyncGrid = std::make_unique<ControlProxy>(kSyncGridConfigKey, this);
    selectSyncOptions(
            m_pConfig->getValue(kSyncTypeConfigKey,
                    static_cast<int>(EngineSync::kDefaultSyncType)),
            m_pConfig->getValue(kSyncGridConfigKey, EngineSync::kDefaultSyncGrid));
    connect(comboBoxSyncType,
            QOverload<int>::of(&QComboBox::currentIndexChanged),
            this,
            &DlgPrefDeck::slotSyncTypeIndexChanged);

    // This option was introduced in Mixxx 2.3 with the intro & outro cues.
    // If the user has set main cue points with the intention of starting tracks
    // from those points, enable this option. With Denon and Numark CueModes,
    // it is not safe to assume that the user wants to start tracks from the
    // main cue point because it is very easy to move the main cue point without
    // explicitly intending to in those modes (the main cue point moves whenever
    // the deck is not at the main cue point and play is pressed).
    bool introStartMoveDefault = (m_seekOnLoadMode == SeekOnLoadMode::MainCue ||
                                         !seekModeExisted) &&
            !(m_cueMode == CueMode::Denon ||
                    m_cueMode == CueMode::Numark);
    m_bSetIntroStartAtMainCue = m_pConfig->getValue(
            ConfigKey(kControlsGroup, QStringLiteral("SetIntroStartAtMainCue")),
            introStartMoveDefault);
    // This is an ugly hack to ensure AnalyzerSilence gets the correct default
    // value because ConfigValue::getValue does not set the value of the ConfigValue
    // in case no value had been set previously (when mixxx.cfg is empty).
    m_pConfig->setValue(
            ConfigKey(kControlsGroup, QStringLiteral("SetIntroStartAtMainCue")),
            m_bSetIntroStartAtMainCue);
    checkBoxIntroStartMove->setChecked(m_bSetIntroStartAtMainCue);
    connect(checkBoxIntroStartMove,
            &QCheckBox::toggled,
            this,
            &DlgPrefDeck::slotMoveIntroStartCheckbox);

    // Double-tap Load to clone a deck via keyboard or controller ([ChannelN],LoadSelectedTrack)
    m_bCloneDeckOnLoadDoubleTap = m_pConfig->getValue(
            ConfigKey(kControlsGroup, QStringLiteral("CloneDeckOnLoadDoubleTap")), true);
    checkBoxCloneDeckOnLoadDoubleTap->setChecked(m_bCloneDeckOnLoadDoubleTap);
    connect(checkBoxCloneDeckOnLoadDoubleTap,
            &QCheckBox::toggled,
            this,
            &DlgPrefDeck::slotCloneDeckOnLoadDoubleTapCheckbox);

    m_bRateDownIncreasesSpeed = m_pConfig->getValue(
            ConfigKey(kControlsGroup, QStringLiteral("RateDir")), kDefaultRateDirectionInverted);
    setRateDirectionForAllDecks(m_bRateDownIncreasesSpeed);
    checkBoxInvertSpeedSlider->setChecked(m_bRateDownIncreasesSpeed);
    connect(checkBoxInvertSpeedSlider,
            &QCheckBox::toggled,
            this,
            &DlgPrefDeck::slotRateInversionCheckbox);

    ComboBoxRateRange->clear();
    ComboBoxRateRange->addItem(tr("4%"), 4);
    ComboBoxRateRange->addItem(tr("6% (semitone)"), 6);
    ComboBoxRateRange->addItem(tr("8% (Technics SL-1210)"), 8);
    ComboBoxRateRange->addItem(tr("10%"), 10);
    ComboBoxRateRange->addItem(tr("16%"), 16);
    ComboBoxRateRange->addItem(tr("24%"), 24);
    ComboBoxRateRange->addItem(tr("50%"), 50);
    ComboBoxRateRange->addItem(tr("90%"), 90);
    connect(ComboBoxRateRange,
            QOverload<int>::of(&QComboBox::currentIndexChanged),
            this,
            &DlgPrefDeck::slotRateRangeComboBox);

    // RateRange is the legacy ConfigKey. RateRangePercent is used now.
    if (m_pConfig->exists(ConfigKey(kControlsGroup, QStringLiteral("RateRange"))) &&
            !m_pConfig->exists(ConfigKey(kControlsGroup, QStringLiteral("RateRangePercent")))) {
        int legacyIndex = m_pConfig
                                  ->getValueString(ConfigKey(kControlsGroup,
                                          QStringLiteral("RateRange")))
                                  .toInt();
        if (legacyIndex == 0) {
            m_iRateRangePercent = 6;
        } else if (legacyIndex == 1) {
            m_iRateRangePercent = 8;
        } else {
            m_iRateRangePercent = (legacyIndex-1) * 10;
        }
    } else {
        m_iRateRangePercent = m_pConfig->getValue(
                ConfigKey(kControlsGroup, QStringLiteral("RateRangePercent")),
                kDefaultRateRangePercent);
    }
    if (!(m_iRateRangePercent > 0 && m_iRateRangePercent <= 90)) {
        m_iRateRangePercent = kDefaultRateRangePercent;
    }
    setRateRangeForAllDecks(m_iRateRangePercent);
    // Write verified value back to config so DlgPrefLibrary can use it to
    // calculate the 'fuzzy' BPM search range
    m_pConfig->set(ConfigKey(kControlsGroup, QStringLiteral("RateRangePercent")),
            ConfigValue{m_iRateRangePercent});

    // Key lock mode
    connect(buttonGroupKeyLockMode,
            QOverload<QAbstractButton*>::of(&QButtonGroup::buttonClicked),
            this,
            &DlgPrefDeck::slotKeyLockModeSelected);

    m_keylockMode = static_cast<KeylockMode>(
            m_pConfig->getValue(ConfigKey(kControlsGroup, QStringLiteral("keylockMode")),
                    static_cast<int>(KeylockMode::LockOriginalKey)));
    for (ControlProxy* pControl : std::as_const(m_keylockModeControls)) {
        pControl->set(static_cast<double>(m_keylockMode));
    }

    // Key unlock mode
    connect(buttonGroupKeyUnlockMode,
            QOverload<QAbstractButton*>::of(&QButtonGroup::buttonClicked),
            this,
            &DlgPrefDeck::slotKeyUnlockModeSelected);

    m_keyunlockMode = static_cast<KeyunlockMode>(
            m_pConfig->getValue(ConfigKey(kControlsGroup, QStringLiteral("keyunlockMode")),
                    static_cast<int>(KeyunlockMode::ResetLockedKey)));
    for (ControlProxy* pControl : std::as_const(m_keyunlockModeControls)) {
        pControl->set(static_cast<int>(m_keyunlockMode));
    }

    // Cue Mode
    // Add "(?)" with a manual link to the label
    labelCueMode->setText(labelCueMode->text() + QChar(' ') +
            coloredLinkString(
                    m_pLinkColor,
                    QStringLiteral("(?)"),
                    MIXXX_MANUAL_CUE_MODES_URL));

    // Sync Mode
    // Add "(?)" with a manual link to the label
    labelSyncMode->setText(labelSyncMode->text() + QChar(' ') +
            coloredLinkString(
                    m_pLinkColor,
                    QStringLiteral("(?)"),
                    MIXXX_MANUAL_SYNC_MODES_URL));

    // Speed / Pitch reset configuration
    // Update "reset speed" and "reset pitch" check boxes
    // TODO: All defaults should only be set in slotResetToDefaults.
    auto configSPAutoReset = m_pConfig->getValue(
            ConfigKey(kControlsGroup, QStringLiteral("SpeedAutoReset")),
            BaseTrackPlayer::TrackLoadReset::RESET_PITCH);

    m_speedAutoReset = (configSPAutoReset == BaseTrackPlayer::TrackLoadReset::RESET_SPEED ||
            configSPAutoReset == BaseTrackPlayer::TrackLoadReset::RESET_PITCH_AND_SPEED);
    m_pitchAutoReset = (configSPAutoReset == BaseTrackPlayer::TrackLoadReset::RESET_PITCH ||
            configSPAutoReset == BaseTrackPlayer::TrackLoadReset::RESET_PITCH_AND_SPEED);

    checkBoxResetSpeed->setChecked(m_speedAutoReset);
    checkBoxResetPitch->setChecked(m_pitchAutoReset);

    connect(checkBoxResetSpeed, &QCheckBox::toggled, this, &DlgPrefDeck::slotUpdateSpeedAutoReset);
    connect(checkBoxResetPitch, &QCheckBox::toggled, this, &DlgPrefDeck::slotUpdatePitchAutoReset);

    //
    // Ramping Temporary Rate Change configuration
    //

    // Rate Ramp Sensitivity slider
    m_iRateRampSensitivity =
            m_pConfig->getValue(ConfigKey(kControlsGroup, QStringLiteral("RateRampSensitivity")),
                    kDefaultRateRampSensitivity);
    SliderRateRampSensitivity->setValue(m_iRateRampSensitivity);
    connect(SliderRateRampSensitivity,
            &QSlider::valueChanged,
            this,
            &DlgPrefDeck::slotRateRampSensitivitySlider);

    // Enable/disable permanent rate spinboxes when smooth ramping is selected
    connect(radioButtonRateRampModeLinear,
            &QRadioButton::toggled,
            labelSpeedRampSensitivity,
            &QWidget::setEnabled);
    connect(radioButtonRateRampModeLinear,
            &QRadioButton::toggled,
            SliderRateRampSensitivity,
            &QWidget::setEnabled);
    // Enable/disable temporary rate spinboxes when abrupt ramping is selected
    connect(radioButtonRateRampModeStepping,
            &QRadioButton::toggled,
            labelSpeedTemporary,
            &QWidget::setEnabled);
    connect(radioButtonRateRampModeStepping,
            &QRadioButton::toggled,
            spinBoxTemporaryRateCoarse,
            &QWidget::setEnabled);
    connect(radioButtonRateRampModeStepping,
            &QRadioButton::toggled,
            spinBoxTemporaryRateFine,
            &QWidget::setEnabled);
    // Set Ramp Rate On or Off
    connect(radioButtonRateRampModeLinear,
            &QRadioButton::toggled,
            this,
            &DlgPrefDeck::slotRateRampingModeLinearButton);
    m_bRateRamping = static_cast<RateControl::RampMode>(
            m_pConfig->getValue(ConfigKey(kControlsGroup, QStringLiteral("RateRamp")),
                    static_cast<int>(kDefaultRampingMode)));
    if (m_bRateRamping == RateControl::RampMode::Linear) {
        radioButtonRateRampModeLinear->setChecked(true);
    } else {
        radioButtonRateRampModeStepping->setChecked(true);
    }

    // Rate buttons configuration
    connect(spinBoxTemporaryRateCoarse,
            QOverload<double>::of(&QDoubleSpinBox::valueChanged),
            this,
            &DlgPrefDeck::slotRateTempCoarseSpinbox);
    connect(spinBoxTemporaryRateFine,
            QOverload<double>::of(&QDoubleSpinBox::valueChanged),
            this,
            &DlgPrefDeck::slotRateTempFineSpinbox);
    connect(spinBoxPermanentRateCoarse,
            QOverload<double>::of(&QDoubleSpinBox::valueChanged),
            this,
            &DlgPrefDeck::slotRatePermCoarseSpinbox);
    connect(spinBoxPermanentRateFine,
            QOverload<double>::of(&QDoubleSpinBox::valueChanged),
            this,
            &DlgPrefDeck::slotRatePermFineSpinbox);

    m_dRateTempCoarse = m_pConfig->getValue(
            ConfigKey(kControlsGroup, QStringLiteral("RateTempLeft")),
            kDefaultTemporaryRateChangeCoarse);
    m_dRateTempFine = m_pConfig->getValue(
            ConfigKey(kControlsGroup, QStringLiteral("RateTempRight")),
            kDefaultTemporaryRateChangeFine);
    m_dRatePermCoarse = m_pConfig->getValue(
            ConfigKey(kControlsGroup, QStringLiteral("RatePermLeft")),
            kDefaultPermanentRateChangeCoarse);
    m_dRatePermFine = m_pConfig->getValue(
            ConfigKey(kControlsGroup, QStringLiteral("RatePermRight")),
            kDefaultPermanentRateChangeFine);

    spinBoxTemporaryRateCoarse->setValue(m_dRateTempCoarse);
    spinBoxTemporaryRateFine->setValue(m_dRateTempFine);
    spinBoxPermanentRateCoarse->setValue(m_dRatePermCoarse);
    spinBoxPermanentRateFine->setValue(m_dRatePermFine);
    // AI-generated (Claude Code). Start of AI-generated text.
    // The small permanent tempo buttons use the steps of rekordbox. The saved
    // value stays in the settings, but it has no effect.
    spinBoxPermanentRateFine->setEnabled(false);
    spinBoxPermanentRateFine->setToolTip(
            tr("Mix Two uses the tempo steps of rekordbox for these buttons. "
               "The step depends on the tempo range."));
    // End of AI-generated text.

    RateControl::setTemporaryRateChangeCoarseAmount(m_dRateTempCoarse);
    RateControl::setTemporaryRateChangeFineAmount(m_dRateTempFine);
    RateControl::setPermanentRateChangeCoarseAmount(m_dRatePermCoarse);
    RateControl::setPermanentRateChangeFineAmount(m_dRatePermFine);

    slotUpdate();
}

DlgPrefDeck::~DlgPrefDeck() {
    qDeleteAll(m_rateControls);
    qDeleteAll(m_rateDirectionControls);
    qDeleteAll(m_cueControls);
    qDeleteAll(m_rateRangeControls);
    qDeleteAll(m_keylockModeControls);
    qDeleteAll(m_keyunlockModeControls);
    qDeleteAll(m_vinylBrakeControls);
    qDeleteAll(m_vinylStartControls);
}

// AI-generated (Claude Code). Start of AI-generated text.
void DlgPrefDeck::updateDeckSettingCheckBoxes() {
    checkBoxQuantizeSnap->setChecked(m_pQuantizeSnap->get() > 0);
    checkBoxQuantizeHotcue->setChecked(m_pQuantizeHotcue->get() > 0);
    checkBoxQuantizeLoop->setChecked(m_pQuantizeLoop->get() > 0);
    checkBoxQuantizeAllDecks->setChecked(m_pQuantizeAllDecks->get() > 0);
    checkBoxMemoryCueCallLock->setChecked(m_pMemoryCueCallLock->get() > 0);
}
// End of AI-generated text.

void DlgPrefDeck::slotUpdate() {
    // AI-generated (Claude Code). Start of AI-generated text.
    // Mix Two: Vinyl Speed Adjust shows the value of deck 1 (all decks get
    // the same value on Apply).
    if (!m_vinylBrakeControls.isEmpty()) {
        spinBoxVinylBrakeTime->setValue(m_vinylBrakeControls[0]->get());
        spinBoxVinylStartTime->setValue(m_vinylStartControls[0]->get());
    }
    m_vinylBrakeShown = spinBoxVinylBrakeTime->value();
    m_vinylStartShown = spinBoxVinylStartTime->value();
    // End of AI-generated text.
    // AI-generated (Claude Code). Start of AI-generated text.
    updateDeckSettingCheckBoxes();
    // End of AI-generated text.
    // AI-generated (Claude Code). Start of AI-generated text.
    // AUTO CUE can have changed CueRecall since the last time.
    comboBoxLoadPoint->setCurrentIndex(comboBoxLoadPoint->findData(
            m_pConfig->getValue(ConfigKey(kControlsGroup, QStringLiteral("CueRecall")),
                    static_cast<int>(SeekOnLoadMode::IntroStart))));
    // End of AI-generated text.

    checkBoxIntroStartMove->setChecked(m_pConfig->getValue(
            ConfigKey(kControlsGroup, QStringLiteral("SetIntroStartAtMainCue")), false));

    slotSetTrackTimeDisplay(m_pControlTrackTimeDisplay->get());

    checkBoxCloneDeckOnLoadDoubleTap->setChecked(m_pConfig->getValue(
            ConfigKey(kControlsGroup, QStringLiteral("CloneDeckOnLoadDoubleTap")), true));

    comboBoxScratchAlgorithm->setCurrentIndex(comboBoxScratchAlgorithm->findData(
            static_cast<int>(m_pScratchAlgorithm->get())));

    selectSyncOptions(static_cast<int>(m_pSyncType->get()), m_pSyncGrid->get());

    double rateRange = m_rateRangeControls[0]->get();
    int index = ComboBoxRateRange->findData(static_cast<int>(rateRange * 100.0));
    if (index == -1) {
        ComboBoxRateRange->addItem(QString::number(rateRange * 100.).append("%"),
                rateRange * 100.);
    }
    ComboBoxRateRange->setCurrentIndex(index);

    double rateDirection = m_rateDirectionControls[0]->get();
    checkBoxInvertSpeedSlider->setChecked(rateDirection == kRateDirectionInverted);

    double cueMode = m_cueControls[0]->get();
    index = ComboBoxCueMode->findData(static_cast<int>(cueMode));
    ComboBoxCueMode->setCurrentIndex(index);

    const EngineSync::SyncLockAlgorithm syncLockAlgorithm =
            static_cast<EngineSync::SyncLockAlgorithm>(m_pConfig->getValue<int>(
                    ConfigKey(kBpmConfigGroup, kSyncLockAlgorithmConfigKey),
                    EngineSync::SyncLockAlgorithm::PREFER_SOFT_LEADER));
    if (syncLockAlgorithm == EngineSync::SyncLockAlgorithm::PREFER_SOFT_LEADER) {
        radioButtonSoftLeader->setChecked(true);
    } else {
        radioButtonLockBpm->setChecked(true);
    }

    KeylockMode keylockMode =
            static_cast<KeylockMode>(static_cast<int>(m_keylockModeControls[0]->get()));
    if (keylockMode == KeylockMode::LockCurrentKey) {
        radioButtonCurrentKey->setChecked(true);
    } else {
        radioButtonOriginalKey->setChecked(true);
    }

    KeyunlockMode keyunlockMode =
            static_cast<KeyunlockMode>(static_cast<int>(m_keyunlockModeControls[0]->get()));
    if (keyunlockMode == KeyunlockMode::KeepLockedKey) {
        radioButtonKeepUnlockedKey->setChecked(true);
    } else {
        radioButtonResetUnlockedKey->setChecked(true);
    }

    auto reset = m_pConfig->getValue(ConfigKey(kControlsGroup, QStringLiteral("SpeedAutoReset")),
            BaseTrackPlayer::TrackLoadReset::RESET_PITCH);
    if (reset == BaseTrackPlayer::TrackLoadReset::RESET_PITCH) {
        checkBoxResetPitch->setChecked(true);
        checkBoxResetSpeed->setChecked(false);
    } else if (reset == BaseTrackPlayer::TrackLoadReset::RESET_SPEED) {
        checkBoxResetPitch->setChecked(false);
        checkBoxResetSpeed->setChecked(true);
    } else if (reset == BaseTrackPlayer::TrackLoadReset::RESET_PITCH_AND_SPEED) {
        checkBoxResetPitch->setChecked(true);
        checkBoxResetSpeed->setChecked(true);
    } else if (reset == BaseTrackPlayer::TrackLoadReset::RESET_NONE) {
        checkBoxResetPitch->setChecked(false);
        checkBoxResetSpeed->setChecked(false);
    }

    if (m_bRateRamping == RateControl::RampMode::Linear) {
        radioButtonRateRampModeLinear->setChecked(true);
    } else {
        radioButtonRateRampModeStepping->setChecked(true);
    }

    SliderRateRampSensitivity->setValue(
            m_pConfig->getValue(ConfigKey(kControlsGroup, QStringLiteral("RateRampSensitivity")),
                    kDefaultRateRampSensitivity));

    spinBoxTemporaryRateCoarse->setValue(RateControl::getTemporaryRateChangeCoarseAmount());
    spinBoxTemporaryRateFine->setValue(RateControl::getTemporaryRateChangeFineAmount());
    spinBoxPermanentRateCoarse->setValue(RateControl::getPermanentRateChangeCoarseAmount());
    spinBoxPermanentRateFine->setValue(RateControl::getPermanentRateChangeFineAmount());
}

void DlgPrefDeck::slotResetToDefaults() {
    // Track time display mode
    slotSetTrackTimeDisplay(kDefaultPositionDisplayType);

    // Up increases speed.
    checkBoxInvertSpeedSlider->setChecked(kDefaultRateDirectionInverted);

    // 8% Rate Range
    ComboBoxRateRange->setCurrentIndex(ComboBoxRateRange->findData(kDefaultRateRangePercent));

    // Clone decks by double-tapping Load button.
    checkBoxCloneDeckOnLoadDoubleTap->setChecked(kDefaultCloneDeckOnLoad);

    // Mix Two: Pioneer cue mode
    ComboBoxCueMode->setCurrentIndex(cueDefaultIndexByData(static_cast<int>(kDefaultCueMode)));

    // AI-generated (Claude Code). Start of AI-generated text.
    // The defaults of the rekordbox Quantize settings and the lock.
    checkBoxQuantizeSnap->setChecked(true);
    checkBoxQuantizeHotcue->setChecked(true);
    checkBoxQuantizeLoop->setChecked(true);
    checkBoxQuantizeAllDecks->setChecked(false);
    checkBoxMemoryCueCallLock->setChecked(false);
    // Mix Two: Vinyl Speed Adjust is off by default.
    spinBoxVinylBrakeTime->setValue(0.0);
    spinBoxVinylStartTime->setValue(0.0);
    // End of AI-generated text.

    // What to do if someone loads into a playing deck
    comboBoxLoadWhenDeckPlaying->setCurrentIndex(static_cast<int>(kDefaultLoadWhenDeckPlaying));

    comboBoxScratchAlgorithm->setCurrentIndex(comboBoxScratchAlgorithm->findData(
            static_cast<int>(EngineBuffer::defaultScratchAlgorithm())));

    selectSyncOptions(static_cast<int>(EngineSync::kDefaultSyncType),
            EngineSync::kDefaultSyncGrid);

    // Load at intro start
    comboBoxLoadPoint->setCurrentIndex(
            comboBoxLoadPoint->findData(static_cast<int>(SeekOnLoadMode::IntroStart)));

    // Rate-ramping default off.
    radioButtonRateRampModeStepping->setChecked(true);

    SliderRateRampSensitivity->setValue(kDefaultRateRampSensitivity);

    // Permanent and temporary pitch adjust fine/coarse.
    spinBoxTemporaryRateCoarse->setValue(4.0);
    spinBoxTemporaryRateFine->setValue(2.0);
    spinBoxPermanentRateCoarse->setValue(0.50);
    spinBoxPermanentRateFine->setValue(0.05);

    checkBoxResetSpeed->setChecked(false);
    checkBoxResetPitch->setChecked(true);

    radioButtonSoftLeader->setChecked(true);

    radioButtonOriginalKey->setChecked(true);
    radioButtonResetUnlockedKey->setChecked(true);
}

void DlgPrefDeck::slotMoveIntroStartCheckbox(bool checked) {
    m_bSetIntroStartAtMainCue = checked;
}

void DlgPrefDeck::slotRateRangeComboBox(int index) {
    m_iRateRangePercent = ComboBoxRateRange->itemData(index).toInt();
}

void DlgPrefDeck::setRateRangeForAllDecks(int rangePercent) {
    for (ControlProxy* pControl : std::as_const(m_rateRangeControls)) {
        pControl->set(rangePercent / 100.0);
    }
}

void DlgPrefDeck::slotRateInversionCheckbox(bool inverted) {
    m_bRateDownIncreasesSpeed = inverted;
}

void DlgPrefDeck::setRateDirectionForAllDecks(bool inverted) {
    double oldRateDirectionMultiplier = m_rateDirectionControls[0]->get();
    double rateDirectionMultiplier = 1.0;
    if (inverted) {
        rateDirectionMultiplier = kRateDirectionInverted;
    }
    for (ControlProxy* pControl : std::as_const(m_rateDirectionControls)) {
        pControl->set(rateDirectionMultiplier);
    }

    // If the rate slider direction setting has changed,
    // multiply the rate by -1 so the current sound does not change.
    if (rateDirectionMultiplier != oldRateDirectionMultiplier) {
        for (ControlProxy* pControl : std::as_const(m_rateControls)) {
            pControl->set(-1 * pControl->get());
        }
    }
}

void DlgPrefDeck::slotKeyLockModeSelected(QAbstractButton* pressedButton) {
    if (pressedButton == radioButtonCurrentKey) {
        m_keylockMode = KeylockMode::LockCurrentKey;
    } else {
        m_keylockMode = KeylockMode::LockOriginalKey;
    }
}

void DlgPrefDeck::slotKeyUnlockModeSelected(QAbstractButton* pressedButton) {
    if (pressedButton == radioButtonResetUnlockedKey) {
        m_keyunlockMode = KeyunlockMode::ResetLockedKey;
    } else {
        m_keyunlockMode = KeyunlockMode::KeepLockedKey;
    }
}

void DlgPrefDeck::slotCueModeCombobox(int index) {
    m_cueMode = static_cast<CueMode>(ComboBoxCueMode->itemData(index).toInt());
}

void DlgPrefDeck::slotCloneDeckOnLoadDoubleTapCheckbox(bool checked) {
    m_bCloneDeckOnLoadDoubleTap = checked;
}

void DlgPrefDeck::slotSetTrackTimeDisplay(QAbstractButton* b) {
    if (b == radioButtonRemaining) {
        m_timeDisplayMode = TrackTime::DisplayMode::REMAINING;
    } else if (b == radioButtonElapsedAndRemaining) {
        m_timeDisplayMode = TrackTime::DisplayMode::ELAPSED_AND_REMAINING;
    } else {
        m_timeDisplayMode = TrackTime::DisplayMode::ELAPSED;
    }
}

void DlgPrefDeck::slotSetTrackTimeDisplay(double v) {
    m_timeDisplayMode = static_cast<TrackTime::DisplayMode>(static_cast<int>(v));
    m_pConfig->set(ConfigKey(kControlsGroup, QStringLiteral("PositionDisplay")), ConfigValue(v));
    if (m_timeDisplayMode == TrackTime::DisplayMode::REMAINING) {
        radioButtonRemaining->setChecked(true);
    } else if (m_timeDisplayMode == TrackTime::DisplayMode::ELAPSED_AND_REMAINING) {
        radioButtonElapsedAndRemaining->setChecked(true);
    } else { // Elapsed
        radioButtonElapsed->setChecked(true);
    }
}

void DlgPrefDeck::slotRateTempCoarseSpinbox(double value) {
    m_dRateTempCoarse = value;
}

void DlgPrefDeck::slotRateTempFineSpinbox(double value) {
    m_dRateTempFine = value;
}

void DlgPrefDeck::slotRatePermCoarseSpinbox(double value) {
    m_dRatePermCoarse = value;
}

void DlgPrefDeck::slotRatePermFineSpinbox(double value) {
    m_dRatePermFine = value;
}

void DlgPrefDeck::slotRateRampSensitivitySlider(int value) {
    m_iRateRampSensitivity = value;
}

void DlgPrefDeck::slotRateRampingModeLinearButton(bool checked) {
    if (checked) {
        m_bRateRamping = RateControl::RampMode::Linear;
    } else {
        m_bRateRamping = RateControl::RampMode::Stepping;
    }
}

void DlgPrefDeck::slotTimeFormatChanged(double v) {
    int i = static_cast<int>(v);
    m_pConfig->set(ConfigKey(kControlsGroup, QStringLiteral("TimeFormat")), ConfigValue(v));
    comboBoxTimeFormat->setCurrentIndex(
                comboBoxTimeFormat->findData(i));
}

void DlgPrefDeck::slotSetTrackLoadMode(int comboboxIndex) {
    m_seekOnLoadMode = static_cast<SeekOnLoadMode>(
            comboBoxLoadPoint->itemData(comboboxIndex).toInt());
}

// AI-generated (Claude Code). Start of AI-generated text.
void DlgPrefDeck::slotAutoCueChanged(double value) {
    // The same rule as LoadSettingsControls: on = First sound; off changes
    // First sound to Main cue and keeps the other values.
    SeekOnLoadMode mode = m_seekOnLoadMode;
    if (value > 0) {
        mode = SeekOnLoadMode::FirstSound;
    } else if (mode == SeekOnLoadMode::FirstSound) {
        mode = SeekOnLoadMode::MainCue;
    }
    comboBoxLoadPoint->setCurrentIndex(comboBoxLoadPoint->findData(static_cast<int>(mode)));
}
// End of AI-generated text.

void DlgPrefDeck::slotLoadWhenDeckPlayingIndexChanged(int comboboxIndex) {
    m_loadWhenDeckPlaying = static_cast<LoadWhenDeckPlaying>(
            comboBoxLoadWhenDeckPlaying->itemData(comboboxIndex).toInt());
}

void DlgPrefDeck::selectSyncOptions(int syncType, double syncGrid) {
    comboBoxSyncType->setCurrentIndex(comboBoxSyncType->findData(syncType));
    int gridIndex = comboBoxSyncGrid->findData(syncGrid);
    if (gridIndex < 0) {
        gridIndex = comboBoxSyncGrid->findData(EngineSync::kDefaultSyncGrid);
    }
    comboBoxSyncGrid->setCurrentIndex(gridIndex);
    slotSyncTypeIndexChanged(comboBoxSyncType->currentIndex());
}

void DlgPrefDeck::slotSyncTypeIndexChanged(int comboboxIndex) {
    // The beat grid only matters for Grid Lock.
    const bool gridLock = comboBoxSyncType->itemData(comboboxIndex).toInt() ==
            static_cast<int>(EngineSync::SyncType::GridLock);
    labelSyncGrid->setEnabled(gridLock);
    comboBoxSyncGrid->setEnabled(gridLock);
}

void DlgPrefDeck::slotScratchAlgorithmIndexChanged(int comboboxIndex) {
    m_scratchAlgorithm = comboBoxScratchAlgorithm->itemData(comboboxIndex).toInt();
}

void DlgPrefDeck::slotApply() {
    m_pConfig->set(ConfigKey(kControlsGroup, QStringLiteral("SetIntroStartAtMainCue")),
            ConfigValue(m_bSetIntroStartAtMainCue));

    double timeDisplay = static_cast<double>(m_timeDisplayMode);
    m_pConfig->set(ConfigKey(kControlsGroup, QStringLiteral("PositionDisplay")),
            ConfigValue(timeDisplay));
    m_pControlTrackTimeDisplay->set(timeDisplay);

    // time format
    double timeFormat = comboBoxTimeFormat->itemData(comboBoxTimeFormat->currentIndex()).toDouble();
    m_pControlTrackTimeFormat->set(timeFormat);
    m_pConfig->setValue(ConfigKey(kControlsGroup, QStringLiteral("TimeFormat")), timeFormat);

    // Set cue mode for every deck
    for (ControlProxy* pControl : std::as_const(m_cueControls)) {
        pControl->set(static_cast<int>(m_cueMode));
    }
    m_pConfig->setValue(ConfigKey(kControlsGroup, QStringLiteral("CueDefault")), m_cueMode);

    m_pConfig->setValue(kConfigKeyLoadWhenDeckPlaying, m_loadWhenDeckPlaying);

    // AI-generated (Claude Code). Start of AI-generated text.
    // The controls save themselves.
    m_pQuantizeSnap->set(checkBoxQuantizeSnap->isChecked() ? 1.0 : 0.0);
    m_pQuantizeHotcue->set(checkBoxQuantizeHotcue->isChecked() ? 1.0 : 0.0);
    m_pQuantizeLoop->set(checkBoxQuantizeLoop->isChecked() ? 1.0 : 0.0);
    m_pQuantizeAllDecks->set(checkBoxQuantizeAllDecks->isChecked() ? 1.0 : 0.0);
    m_pMemoryCueCallLock->set(checkBoxMemoryCueCallLock->isChecked() ? 1.0 : 0.0);
    // Mix Two: Vinyl Speed Adjust writes all decks when it was changed.
    if (spinBoxVinylBrakeTime->value() != m_vinylBrakeShown) {
        for (ControlProxy* pControl : std::as_const(m_vinylBrakeControls)) {
            pControl->set(spinBoxVinylBrakeTime->value());
        }
        m_vinylBrakeShown = spinBoxVinylBrakeTime->value();
    }
    if (spinBoxVinylStartTime->value() != m_vinylStartShown) {
        for (ControlProxy* pControl : std::as_const(m_vinylStartControls)) {
            pControl->set(spinBoxVinylStartTime->value());
        }
        m_vinylStartShown = spinBoxVinylStartTime->value();
    }
    // End of AI-generated text.

    m_pConfig->setValue(kConfigKeyScratchAlgorithm, m_scratchAlgorithm);
    m_pScratchAlgorithm->set(m_scratchAlgorithm);

    const int syncType = comboBoxSyncType->currentData().toInt();
    const double syncGrid = comboBoxSyncGrid->currentData().toDouble();
    m_pConfig->setValue(kSyncTypeConfigKey, syncType);
    m_pConfig->setValue(kSyncGridConfigKey, syncGrid);
    m_pSyncType->set(syncType);
    m_pSyncGrid->set(syncGrid);

    m_pConfig->setValue(ConfigKey(kControlsGroup, QStringLiteral("CueRecall")), m_seekOnLoadMode);
    // AI-generated (Claude Code). Start of AI-generated text.
    // Keep AUTO CUE in line with the value that this page writes.
    m_pAutoCue->set(m_seekOnLoadMode == SeekOnLoadMode::FirstSound ? 1.0 : 0.0);
    // End of AI-generated text.
    m_pConfig->setValue(ConfigKey(kControlsGroup, QStringLiteral("CloneDeckOnLoadDoubleTap")),
            m_bCloneDeckOnLoadDoubleTap);

    // Set rate range
    // Set the config value before setting the CO values in setRateRangeForAllDecks()
    // because a proxy in DlgPrefLibrary listens to [Channe1],rate_range changes
    // in order to update the fuzzy BPM range with the new value of "RateRangePercent".
    m_pConfig->setValue(ConfigKey(kControlsGroup, QStringLiteral("RateRangePercent")),
            m_iRateRangePercent);
    setRateRangeForAllDecks(m_iRateRangePercent);

    m_pConfig->setValue(ConfigKey(kControlsGroup, QStringLiteral("RateDir")),
            m_bRateDownIncreasesSpeed);
    setRateDirectionForAllDecks(m_bRateDownIncreasesSpeed);

    BaseTrackPlayer::TrackLoadReset configSPAutoReset = BaseTrackPlayer::TrackLoadReset::RESET_NONE;

    if (m_speedAutoReset && m_pitchAutoReset) {
        configSPAutoReset = BaseTrackPlayer::TrackLoadReset::RESET_PITCH_AND_SPEED;
    } else if (m_speedAutoReset) {
        configSPAutoReset = BaseTrackPlayer::TrackLoadReset::RESET_SPEED;
    } else if (m_pitchAutoReset) {
        configSPAutoReset = BaseTrackPlayer::TrackLoadReset::RESET_PITCH;
    }

    m_pConfig->setValue(ConfigKey(kControlsGroup, QStringLiteral("SpeedAutoReset")),
            configSPAutoReset);

    if (radioButtonSoftLeader->isChecked()) {
        m_pConfig->setValue(ConfigKey(kBpmConfigGroup, kSyncLockAlgorithmConfigKey),
                static_cast<int>(EngineSync::SyncLockAlgorithm::PREFER_SOFT_LEADER));
    } else {
        m_pConfig->setValue(ConfigKey(kBpmConfigGroup, kSyncLockAlgorithmConfigKey),
                static_cast<int>(EngineSync::SyncLockAlgorithm::PREFER_LOCK_BPM));
    }

    m_pConfig->setValue(ConfigKey(kControlsGroup, QStringLiteral("keylockMode")),
            m_keylockMode);
    // Set key lock behavior for every group
    for (ControlProxy* pControl : std::as_const(m_keylockModeControls)) {
        pControl->set(static_cast<double>(m_keylockMode));
    }

    m_pConfig->setValue(ConfigKey(kControlsGroup, QStringLiteral("keyunlockMode")),
            m_keyunlockMode);
    // Set key un-lock behavior for every group
    for (ControlProxy* pControl : std::as_const(m_keyunlockModeControls)) {
        pControl->set(static_cast<double>(m_keyunlockMode));
    }

    RateControl::setRateRampMode(m_bRateRamping);
    m_pConfig->setValue(ConfigKey(kControlsGroup, QStringLiteral("RateRamp")), m_bRateRamping);

    RateControl::setRateRampSensitivity(m_iRateRampSensitivity);
    m_pConfig->setValue(
            ConfigKey(kControlsGroup, QStringLiteral("RateRampSensitivity")),
            m_iRateRampSensitivity);

    RateControl::setTemporaryRateChangeCoarseAmount(m_dRateTempCoarse);
    RateControl::setTemporaryRateChangeFineAmount(m_dRateTempFine);
    RateControl::setPermanentRateChangeCoarseAmount(m_dRatePermCoarse);
    RateControl::setPermanentRateChangeFineAmount(m_dRatePermFine);

    m_pConfig->setValue(
            ConfigKey(kControlsGroup, QStringLiteral("RateTempLeft")),
            m_dRateTempCoarse);
    m_pConfig->setValue(
            ConfigKey(kControlsGroup, QStringLiteral("RateTempRight")),
            m_dRateTempFine);
    m_pConfig->setValue(
            ConfigKey(kControlsGroup, QStringLiteral("RatePermLeft")),
            m_dRatePermCoarse);
    m_pConfig->setValue(
            ConfigKey(kControlsGroup, QStringLiteral("RatePermRight")),
            m_dRatePermFine);
}

void DlgPrefDeck::slotNumDecksChanged(double new_count, bool initializing) {
    int numdecks = static_cast<int>(new_count);
    if (numdecks <= m_iNumConfiguredDecks) {
        // TODO(owilliams): If we implement deck deletion, shrink the size of configured decks.
        return;
    }

    for (int i = m_iNumConfiguredDecks; i < numdecks; ++i) {
        QString group = PlayerManager::groupForDeck(i);
        m_rateControls.push_back(new ControlProxy(
                group, "rate"));
        m_rateRangeControls.push_back(new ControlProxy(
                group, "rateRange"));
        m_rateDirectionControls.push_back(new ControlProxy(
                group, "rate_dir"));
        m_cueControls.push_back(new ControlProxy(
                group, "cue_mode"));
        m_keylockModeControls.push_back(new ControlProxy(
                group, "keylockMode"));
        m_keylockModeControls.last()->set(static_cast<double>(m_keylockMode));
        m_keyunlockModeControls.push_back(new ControlProxy(
                group, "keyunlockMode"));
        m_keyunlockModeControls.last()->set(static_cast<double>(m_keyunlockMode));
        // AI-generated (Claude Code). Start of AI-generated text.
        m_vinylBrakeControls.push_back(new ControlProxy(group,
                QStringLiteral("vinyl_brake_time"),
                nullptr,
                ControlFlag::AllowMissingOrInvalid));
        m_vinylStartControls.push_back(new ControlProxy(group,
                QStringLiteral("vinyl_start_time"),
                nullptr,
                ControlFlag::AllowMissingOrInvalid));
        // A deck added later takes the one value of the setting.
        if (!initializing && i > 0) {
            m_vinylBrakeControls.last()->set(m_vinylBrakeControls[0]->get());
            m_vinylStartControls.last()->set(m_vinylStartControls[0]->get());
        }
        // End of AI-generated text.
    }

    m_iNumConfiguredDecks = numdecks;

    // The rate range hasn't been read from the config file when this is first called.
    if (!initializing) {
        setRateDirectionForAllDecks(m_rateDirectionControls[0]->get() == kRateDirectionInverted);
        setRateRangeForAllDecks(static_cast<int>(m_rateRangeControls[0]->get() * 100.0));
    }
}

void DlgPrefDeck::slotNumSamplersChanged(double new_count, bool initializing) {
    int numsamplers = static_cast<int>(new_count);
    if (numsamplers <= m_iNumConfiguredSamplers) {
        return;
    }

    for (int i = m_iNumConfiguredSamplers; i < numsamplers; ++i) {
        QString group = PlayerManager::groupForSampler(i);
        m_rateControls.push_back(new ControlProxy(
                group, "rate"));
        m_rateRangeControls.push_back(new ControlProxy(
                group, "rateRange"));
        m_rateDirectionControls.push_back(new ControlProxy(
                group, "rate_dir"));
        m_cueControls.push_back(new ControlProxy(
                group, "cue_mode"));
        m_keylockModeControls.push_back(new ControlProxy(
                group, "keylockMode"));
        m_keylockModeControls.last()->set(static_cast<double>(m_keylockMode));
        m_keyunlockModeControls.push_back(new ControlProxy(
                group, "keyunlockMode"));
        m_keyunlockModeControls.last()->set(static_cast<double>(m_keyunlockMode));
    }

    m_iNumConfiguredSamplers = numsamplers;

    // The rate range hasn't been read from the config file when this is first called.
    if (!initializing) {
        setRateDirectionForAllDecks(m_rateDirectionControls[0]->get() == kRateDirectionInverted);
        setRateRangeForAllDecks(static_cast<int>(m_rateRangeControls[0]->get() * 100.0));
    }
}

void DlgPrefDeck::slotUpdateSpeedAutoReset(bool b) {
    m_speedAutoReset = b;
}

void DlgPrefDeck::slotUpdatePitchAutoReset(bool b) {
    m_pitchAutoReset = b;
}

int DlgPrefDeck::cueDefaultIndexByData(int userData) const {
    for (int i = 0; i < ComboBoxCueMode->count(); ++i) {
        if (ComboBoxCueMode->itemData(i).toInt() == userData) {
            return i;
        }
    }
    qWarning() << "No default cue behavior found for value" << userData
               << "returning default";
    return 0;
}
