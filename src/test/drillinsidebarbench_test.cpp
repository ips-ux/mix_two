// AI-generated (Hermes implementer subagent, opus 5.5). Start of AI-generated text.
// The start time of the drill-in sidebar with a big library. Opt-in: it runs
// only when MIXTWO_SIDEBAR_BENCH is set. It prints the times; it fails only
// when MIXTWO_SIDEBAR_BENCH_LIMIT_MS gives a limit and the median drill-in
// build is above it.
//
// The model: 2,000 playlists in 100 folders + 5 other features. A drill-in
// build is: the widget, its models, the restore of a saved list 3 levels deep
// and the first show. The tree sidebar with the same model is measured for
// comparison.

#include <gtest/gtest.h>

#include <QCoreApplication>
#include <algorithm>
#include <cstdio>
#include <functional>
#include <memory>
#include <vector>

#include "library/libraryfeature.h"
#include "library/sidebar/sidebarpath.h"
#include "library/sidebar/sidebarsections.h"
#include "library/sidebar/sidebarstate.h"
#include "library/sidebarmodel.h"
#include "library/treeitem.h"
#include "library/treeitemmodel.h"
#include "test/mixxxtest.h"
#include "util/parented_ptr.h"
#include "util/performancetimer.h"
#include "widget/wdrillsidebar.h"
#include "widget/wlibrarysidebar.h"

namespace {

constexpr int kFolderCount = 100;
constexpr int kPlaylistsPerFolder = 20;
constexpr int kRunCount = 5;

/// A Library feature whose tree a function builds.
class BenchFeature : public LibraryFeature {
  public:
    BenchFeature(UserSettingsPointer pConfig,
            const QString& key,
            const std::function<void(TreeItem*)>& build)
            : LibraryFeature(nullptr, std::move(pConfig), key),
              m_title(key),
              m_pModel(make_parented<TreeItemModel>(this)) {
        std::unique_ptr<TreeItem> pRoot = TreeItem::newRoot(this);
        build(pRoot.get());
        m_pModel->setRootItem(std::move(pRoot));
    }

    QVariant title() override {
        return m_title;
    }
    TreeItemModel* sidebarModel() const override {
        return m_pModel;
    }
    void activate() override {
    }
    void activateChild(const QModelIndex&) override {
    }

  private:
    QString m_title;
    parented_ptr<TreeItemModel> m_pModel;
};

void settle() {
    for (int i = 0; i < 5; ++i) {
        QCoreApplication::processEvents();
    }
}

double median(std::vector<double> values) {
    std::sort(values.begin(), values.end());
    return values[values.size() / 2];
}

class DrillInSidebarBenchTest : public MixxxTest {};

} // namespace

TEST_F(DrillInSidebarBenchTest, TheDrillInSidebarStartsFastWithABigLibrary) {
    if (qEnvironmentVariable("MIXTWO_SIDEBAR_BENCH").isEmpty()) {
        GTEST_SKIP() << "MIXTWO_SIDEBAR_BENCH is not set.";
    }
    // No limit (report only) unless the variable gives one.
    const QString limitText = qEnvironmentVariable("MIXTWO_SIDEBAR_BENCH_LIMIT_MS");
    double limitMs = 0;
    if (!limitText.isEmpty()) {
        bool ok = false;
        limitMs = limitText.toDouble(&ok);
        ASSERT_TRUE(ok && limitMs > 0)
                << "MIXTWO_SIDEBAR_BENCH_LIMIT_MS is not a positive number: "
                << qPrintable(limitText);
    }

    PerformanceTimer timer;
    timer.start();
    std::vector<std::unique_ptr<BenchFeature>> features;
    const auto add = [&](const QString& key, const std::function<void(TreeItem*)>& build) {
        features.push_back(std::make_unique<BenchFeature>(config(), key, build));
    };
    const auto empty = [](TreeItem*) {};
    add(QStringLiteral("tracks"), empty);
    add(QStringLiteral("autodj"), empty);
    add(QStringLiteral("playlist"), [](TreeItem* pRoot) {
        for (int folder = 0; folder < kFolderCount; ++folder) {
            TreeItem* pFolder = pRoot->appendChild(QStringLiteral("Folder %1").arg(folder),
                    QStringLiteral("node:F%1").arg(folder));
            for (int list = 0; list < kPlaylistsPerFolder; ++list) {
                const int id = folder * kPlaylistsPerFolder + list;
                pFolder->appendChild(QStringLiteral("Playlist %1").arg(id),
                        QStringLiteral("node:%1").arg(id));
            }
        }
    });
    add(QStringLiteral("crates"), [](TreeItem* pRoot) {
        for (int crate = 0; crate < 20; ++crate) {
            pRoot->appendChild(QStringLiteral("Crate %1").arg(crate));
        }
    });
    add(QStringLiteral("computer"), [](TreeItem* pRoot) {
        pRoot->appendChild(QStringLiteral("C:"), QStringLiteral("C:/"));
    });
    add(QStringLiteral("history"), [](TreeItem* pRoot) {
        for (int day = 0; day < 50; ++day) {
            pRoot->appendChild(QStringLiteral("2026-10-%1").arg(day));
        }
    });
    SidebarModel model;
    for (const auto& pFeature : features) {
        model.addLibraryFeature(pFeature.get());
    }
    SidebarModel categoriesModel;
    BenchFeature categories(config(), QStringLiteral("categories"), [](TreeItem* pRoot) {
        TreeItem* pArtist = pRoot->appendChild(QStringLiteral("Artist"), QStringLiteral("artist"));
        for (int artist = 0; artist < 200; ++artist) {
            pArtist->appendChild(QStringLiteral("Artist %1").arg(artist));
        }
    });
    categoriesModel.addLibraryFeature(&categories);
    const double modelMs = timer.elapsed().toDoubleMillis();

    // The saved place: Playlists > Folder 50 > Playlist 1005.
    SidebarState saved;
    saved.sectionKey = SidebarSections::libraryKey();
    saved.path = SidebarPath({
            SidebarPathStep{QStringLiteral("playlist"), QStringLiteral("playlist"), 2},
            SidebarPathStep{QStringLiteral("node:F50"), QStringLiteral("Folder 50"), 50},
            SidebarPathStep{QStringLiteral("node:1005"), QStringLiteral("Playlist 1005"), 5},
    });

    std::vector<double> drillMs;
    std::vector<double> treeMs;
    for (int run = 0; run < kRunCount; ++run) {
        UserSettingsPointer pStateConfig(new UserSettings(QString()));
        pStateConfig->setValue(kSidebarPathConfigKey, encodeSidebarState(saved));
        timer.start();
        auto pDrill = std::make_unique<WDrillSidebar>();
        pDrill->setPinnedPlaylists(nullptr, pStateConfig);
        pDrill->setSidebarModel(&model);
        pDrill->setCategoriesModel(&categoriesModel);
        pDrill->setStateConfig(pStateConfig);
        pDrill->restoreSavedState();
        pDrill->resize(300, 600);
        pDrill->show();
        settle();
        drillMs.push_back(timer.elapsed().toDoubleMillis());
        EXPECT_EQ(QStringLiteral("Playlist 1005"),
                pDrill->sections()->selectedIndex().data(Qt::DisplayRole).toString());
        pDrill.reset();
        settle();

        timer.start();
        auto pTree = std::make_unique<WLibrarySidebar>();
        pTree->setModel(&model);
        pTree->resize(300, 600);
        pTree->show();
        settle();
        treeMs.push_back(timer.elapsed().toDoubleMillis());
        pTree.reset();
        settle();
    }

    QString drillRuns;
    QString treeRuns;
    for (int run = 0; run < kRunCount; ++run) {
        drillRuns += QStringLiteral(" %1").arg(drillMs[run], 0, 'f', 1);
        treeRuns += QStringLiteral(" %1").arg(treeMs[run], 0, 'f', 1);
    }
    const double drillMedian = median(drillMs);
    const double treeMedian = median(treeMs);
    std::printf("sidebar bench: %d playlists in %d folders, model built in %.1f ms\n",
            kFolderCount * kPlaylistsPerFolder,
            kFolderCount,
            modelMs);
    std::printf("drill-in build + restore + first show (ms):%s, median %.1f\n",
            qPrintable(drillRuns),
            drillMedian);
    std::printf("tree build + first show (ms):%s, median %.1f\n",
            qPrintable(treeRuns),
            treeMedian);
    if (limitMs > 0) {
        EXPECT_LE(drillMedian, limitMs) << "The drill-in sidebar build is too slow.";
    }
}

// End of AI-generated text.
