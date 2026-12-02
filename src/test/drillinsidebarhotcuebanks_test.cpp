// AI-generated (Claude Code). Start of AI-generated text.
// The Hot Cue Banks button inside the drill-in sidebar: it shows at the
// bottom of both pages, it sets [Library],show_hot_cue_banks (the control of
// the skin button), and it is the last item of the knob order. The skin's
// own button hides while the drill-in sidebar is on, so there are never two.
#include <gtest/gtest.h>

#include <QCoreApplication>
#include <QDomDocument>
#include <QFile>
#include <QPushButton>
#include <QSignalSpy>
#include <QTest>
#include <memory>

#include "control/controlobject.h"
#include "control/controlpushbutton.h"
#include "library/sidebar/sidebarknob.h"
#include "library/sidebar/sidebarpages.h"
#include "library/sidebarmodel.h"
#include "skin/legacy/skincontext.h"
#include "test/mixxxtest.h"
#include "util/valuetransformer.h"
#include "widget/controlwidgetconnection.h"
#include "widget/wdrillsidebar.h"
#include "widget/wpushbutton.h"

namespace {

const QString kButtonName = QStringLiteral("SidebarHotCueBanksButton");
const QString kButtonLabel = QStringLiteral("Hot Cue Banks");
const ConfigKey kShowKey(QStringLiteral("[Library]"), QStringLiteral("show_hot_cue_banks"));
const ConfigKey kDrillInKey(QStringLiteral("[Library]"), QStringLiteral("sidebar_drillin"));

// A real WDrillSidebar with both page models, as Library binds it.
class DrillInSidebarHotCueBanksTest : public MixxxTest {
  protected:
    void SetUp() override {
        m_pShow = std::make_unique<ControlPushButton>(kShowKey);
        m_pLibraryModel = std::make_unique<SidebarModel>();
        m_pCategoriesModel = std::make_unique<SidebarModel>();
        m_pSidebar = std::make_unique<WDrillSidebar>();
        m_pSidebar->setSidebarModel(m_pLibraryModel.get());
        m_pSidebar->setCategoriesModel(m_pCategoriesModel.get());
        m_pSidebar->setSlideDurationMs(0);
        m_pSidebar->resize(300, 600);
        m_pSidebar->show();
        QCoreApplication::processEvents();
    }

    void TearDown() override {
        m_pSidebar.reset();
        m_pCategoriesModel.reset();
        m_pLibraryModel.reset();
        m_pShow.reset();
    }

    QPushButton* button() const {
        return m_pSidebar->findChild<QPushButton*>(kButtonName);
    }

    void showPage(SidebarPages::Page page) {
        SidebarPages* pPages = m_pSidebar->findChild<SidebarPages*>();
        ASSERT_NE(nullptr, pPages);
        pPages->setPage(page);
        QCoreApplication::processEvents();
    }

    // The values that the control got (a push button: 1, then 0).
    static QList<double> valuesOf(const QSignalSpy& spy) {
        QList<double> values;
        for (const auto& args : spy) {
            values.append(args.at(0).toDouble());
        }
        return values;
    }

    std::unique_ptr<ControlPushButton> m_pShow;
    std::unique_ptr<SidebarModel> m_pLibraryModel;
    std::unique_ptr<SidebarModel> m_pCategoriesModel;
    std::unique_ptr<WDrillSidebar> m_pSidebar;
};

TEST_F(DrillInSidebarHotCueBanksTest, TheButtonShowsAtTheBottomOfTheLibraryPage) {
    QPushButton* pButton = button();
    ASSERT_NE(nullptr, pButton);
    EXPECT_EQ(kButtonLabel, pButton->text());
    EXPECT_TRUE(pButton->isVisible());
    // Below the page stack: its top is below every page widget.
    QWidget* pStack = m_pSidebar->findChild<QWidget*>(QStringLiteral("SidebarPageStack"));
    ASSERT_NE(nullptr, pStack);
    EXPECT_GE(pButton->mapTo(m_pSidebar.get(), QPoint(0, 0)).y(),
            pStack->mapTo(m_pSidebar.get(), QPoint(0, pStack->height())).y());
}

TEST_F(DrillInSidebarHotCueBanksTest, TheButtonShowsOnTheCategoriesPage) {
    showPage(SidebarPages::Page::Categories);
    QPushButton* pButton = button();
    ASSERT_NE(nullptr, pButton);
    EXPECT_TRUE(pButton->isVisible());
}

TEST_F(DrillInSidebarHotCueBanksTest, AClickSetsShowHotCueBanks) {
    QPushButton* pButton = button();
    ASSERT_NE(nullptr, pButton);
    QSignalSpy spy(m_pShow.get(), &ControlObject::valueChanged);
    QTest::mouseClick(pButton, Qt::LeftButton);
    QCoreApplication::processEvents();
    EXPECT_TRUE(valuesOf(spy).contains(1.0)) << spy.count();
}

TEST_F(DrillInSidebarHotCueBanksTest, TheButtonIsTheLastKnobItemOnBothPages) {
    for (const auto page : {SidebarPages::Page::Library, SidebarPages::Page::Categories}) {
        showPage(page);
        SidebarKnob* pKnob = m_pSidebar->knob();
        ASSERT_NE(nullptr, pKnob);
        const QList<SidebarKnobItem> order = pKnob->order();
        ASSERT_FALSE(order.isEmpty());
        EXPECT_EQ(SidebarKnobItem::Kind::BottomButton, order.last().kind)
                << "page " << static_cast<int>(page);
        EXPECT_EQ(kButtonLabel, order.last().label) << "page " << static_cast<int>(page);
    }
}

TEST_F(DrillInSidebarHotCueBanksTest, ATurnToTheEndAndAPressSetShowHotCueBanks) {
    SidebarKnob* pKnob = m_pSidebar->knob();
    ASSERT_NE(nullptr, pKnob);
    m_pSidebar->moveCursor(1000);
    ASSERT_EQ(SidebarKnobItem::Kind::BottomButton, pKnob->cursor().kind);
    // No wrap: one more turn stays on the button.
    const int last = pKnob->position();
    m_pSidebar->moveCursor(1);
    EXPECT_EQ(last, pKnob->position());
    // The knob highlight shows on the button.
    QPushButton* pButton = button();
    ASSERT_NE(nullptr, pButton);
    EXPECT_TRUE(pButton->property("knob").toBool());

    QSignalSpy spy(m_pShow.get(), &ControlObject::valueChanged);
    m_pSidebar->activateCursor();
    QCoreApplication::processEvents();
    EXPECT_TRUE(valuesOf(spy).contains(1.0)) << spy.count();
}

// The skin's own button (LateNight library.xml) ------------------------------

// The HotCueBanksButton node of LateNight's library.xml.
QDomElement lateNightButton(const QString& resourcePath, QDomDocument* pDoc) {
    QFile file(resourcePath + QStringLiteral("skins/LateNight/library.xml"));
    if (!file.open(QIODevice::ReadOnly) || !pDoc->setContent(&file)) {
        return QDomElement();
    }
    const QDomNodeList buttons = pDoc->elementsByTagName(QStringLiteral("PushButton"));
    for (int i = 0; i < buttons.size(); ++i) {
        const QDomElement button = buttons.at(i).toElement();
        if (button.firstChildElement(QStringLiteral("ObjectName")).text() ==
                QStringLiteral("HotCueBanksButton")) {
            return button;
        }
    }
    return QDomElement();
}

// The Connection of `button` to `key`.
QDomElement connectionTo(const QDomElement& button, const ConfigKey& key) {
    for (QDomElement con = button.firstChildElement(QStringLiteral("Connection"));
            !con.isNull();
            con = con.nextSiblingElement(QStringLiteral("Connection"))) {
        if (con.firstChildElement(QStringLiteral("ConfigKey")).text().trimmed() ==
                key.group + QStringLiteral(",") + key.item) {
            return con;
        }
    }
    return QDomElement();
}

class LegacySkinHotCueBanksTest : public MixxxTest {};

TEST_F(LegacySkinHotCueBanksTest, TheLateNightButtonHidesWhileTheDrillInIsOn) {
    ControlObject drillIn(kDrillInKey);
    ControlPushButton show(kShowKey);
    // Every WWidget reads this control (as wpushbutton_test.cpp makes it).
    ControlPushButton touchShift(
            ConfigKey(QStringLiteral("[Controls]"), QStringLiteral("touch_shift")));
    QDomDocument doc;
    const QDomElement node = lateNightButton(config()->getResourcePath(), &doc);
    ASSERT_FALSE(node.isNull());
    // The old connection stays: the tree sidebar keeps the button.
    EXPECT_FALSE(connectionTo(node, kShowKey).isNull());
    const QDomElement con = connectionTo(node, kDrillInKey);
    ASSERT_FALSE(con.isNull()) << "no Connection to [Library],sidebar_drillin";
    EXPECT_EQ(QStringLiteral("visible"),
            con.firstChildElement(QStringLiteral("BindProperty")).text().trimmed());
    const QDomElement transform = con.firstChildElement(QStringLiteral("Transform"));
    ASSERT_FALSE(transform.isNull());
    EXPECT_FALSE(transform.firstChildElement(QStringLiteral("Not")).isNull());

    // The connection as LegacySkinParser::setupConnections makes it.
    SkinContext context(config(), QStringLiteral("test"));
    QWidget parent;
    auto* pButton = new WPushButton(&parent);
    pButton->addPropertyConnection(std::make_unique<ControlWidgetPropertyConnection>(pButton,
            kDrillInKey,
            ValueTransformer::parseFromXml(transform, context),
            QStringLiteral("visible")));
    parent.show();
    drillIn.set(1);
    QCoreApplication::processEvents();
    EXPECT_TRUE(pButton->isHidden());
    drillIn.set(0);
    QCoreApplication::processEvents();
    EXPECT_FALSE(pButton->isHidden());
}

} // namespace

// End of AI-generated text.
