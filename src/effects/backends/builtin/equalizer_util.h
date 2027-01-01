#pragma once

#include <QObject>

#include "effects/backends/effectmanifest.h"

class EqualizerUtil {
  public:
    // Creates common EQ parameters like low/mid/high gain and kill buttons.
    static void createCommonParameters(EffectManifest* pManifest, bool linear) {
        EffectManifestParameter::ValueScaler valueScaler =
                EffectManifestParameter::ValueScaler::Logarithmic;
        double maximum = 4.0;
        if (linear) {
            valueScaler = EffectManifestParameter::ValueScaler::Linear;
            maximum = 2.0;
        }

        EffectManifestParameterPointer low = pManifest->addParameter();
        low->setId("low");
        low->setName(QObject::tr("Low"));
        low->setDescription(QObject::tr("Gain for Low Filter"));
        low->setValueScaler(valueScaler);
        low->setUnitsHint(EffectManifestParameter::UnitsHint::Unknown);
        low->setNeutralPointOnScale(0.5);
        low->setRange(0, 1.0, maximum);

        EffectManifestParameterPointer killLow = pManifest->addParameter();
        killLow->setId("killLow");
        killLow->setName(QObject::tr("Kill Low"));
        killLow->setDescription(QObject::tr("Kill the Low Filter"));
        killLow->setValueScaler(EffectManifestParameter::ValueScaler::Toggle);
        killLow->setUnitsHint(EffectManifestParameter::UnitsHint::Unknown);
        killLow->setRange(0, 0, 1);

        EffectManifestParameterPointer mid = pManifest->addParameter();
        mid->setId("mid");
        mid->setName(QObject::tr("Mid"));
        mid->setDescription(QObject::tr("Gain for Mid Filter"));
        mid->setValueScaler(valueScaler);
        mid->setUnitsHint(EffectManifestParameter::UnitsHint::Unknown);
        mid->setNeutralPointOnScale(0.5);
        mid->setRange(0, 1.0, maximum);

        EffectManifestParameterPointer killMid = pManifest->addParameter();
        killMid->setId("killMid");
        killMid->setName(QObject::tr("Kill Mid"));
        killMid->setDescription(QObject::tr("Kill the Mid Filter"));
        killMid->setValueScaler(EffectManifestParameter::ValueScaler::Toggle);
        killMid->setUnitsHint(EffectManifestParameter::UnitsHint::Unknown);
        killMid->setRange(0, 0, 1);

        EffectManifestParameterPointer high = pManifest->addParameter();
        high->setId("high");
        high->setName(QObject::tr("High"));
        high->setDescription(QObject::tr("Gain for High Filter"));
        high->setValueScaler(valueScaler);
        high->setUnitsHint(EffectManifestParameter::UnitsHint::Unknown);
        high->setNeutralPointOnScale(0.5);
        high->setRange(0, 1.0, maximum);

        EffectManifestParameterPointer killHigh = pManifest->addParameter();
        killHigh->setId("killHigh");
        killHigh->setName(QObject::tr("Kill High"));
        killHigh->setDescription(QObject::tr("Kill the High Filter"));
        killHigh->setValueScaler(EffectManifestParameter::ValueScaler::Toggle);
        killHigh->setUnitsHint(EffectManifestParameter::UnitsHint::Unknown);
        killHigh->setRange(0, 0, 1);
    }

    // AI-generated (Claude Code). Start of AI-generated text.
    // Mix Two: the parameters of the DJM-900NXS2 EQ and ISOLATOR. The ids and
    // their order are the same as above, so that parameter1..3 stay low, mid
    // and high. The value is the knob position (0..1, 0.5 is 0 dB); the
    // effect makes the gain from it.
    static void createDjmParameters(EffectManifest* pManifest) {
        const auto addBand = [pManifest](const QString& id,
                                     const QString& name,
                                     const QString& description) {
            EffectManifestParameterPointer band = pManifest->addParameter();
            band->setId(id);
            band->setName(name);
            band->setDescription(description);
            band->setValueScaler(EffectManifestParameter::ValueScaler::Linear);
            band->setUnitsHint(EffectManifestParameter::UnitsHint::Unknown);
            band->setNeutralPointOnScale(0.5);
            band->setRange(0, 0.5, 1.0);
        };
        const auto addKill = [pManifest](const QString& id,
                                     const QString& name,
                                     const QString& description) {
            EffectManifestParameterPointer kill = pManifest->addParameter();
            kill->setId(id);
            kill->setName(name);
            kill->setDescription(description);
            kill->setValueScaler(EffectManifestParameter::ValueScaler::Toggle);
            kill->setUnitsHint(EffectManifestParameter::UnitsHint::Unknown);
            kill->setRange(0, 0, 1);
        };
        addBand(QStringLiteral("low"), QObject::tr("Low"), QObject::tr("Gain for Low Filter"));
        addKill(QStringLiteral("killLow"),
                QObject::tr("Kill Low"),
                QObject::tr("Kill the Low Filter"));
        addBand(QStringLiteral("mid"), QObject::tr("Mid"), QObject::tr("Gain for Mid Filter"));
        addKill(QStringLiteral("killMid"),
                QObject::tr("Kill Mid"),
                QObject::tr("Kill the Mid Filter"));
        addBand(QStringLiteral("high"), QObject::tr("High"), QObject::tr("Gain for High Filter"));
        addKill(QStringLiteral("killHigh"),
                QObject::tr("Kill High"),
                QObject::tr("Kill the High Filter"));
    }
    // End of AI-generated text.

    static QString adjustFrequencyShelvesTip() {
        return QObject::tr(
                "To adjust frequency shelves, go to Preferences -> Mixer.");
    }
};
