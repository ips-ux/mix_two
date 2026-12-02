// AI-generated (Hermes implementer subagent). Start of AI-generated text.
#include "library/tags/tagexport.h"

#include <gtest/gtest.h>

#include <string>

#include "database/mixxxdb.h"
#include "database/schemamanager.h"
#include "library/dao/tagdao.h"
#include "test/mixxxdbtest.h"

using mixxx::rekordbox::DlpExportMyTags;
using mixxx::rekordbox::DlpExportTagRef;

namespace {

TrackId track(int id) {
    return TrackId(QVariant(id));
}

/// The levels as text: "Genre: House, Techno | Components: Vocal".
std::string levelsText(const DlpExportMyTags& tags) {
    QStringList levels;
    for (const auto& level : tags.levels) {
        levels.append(level.name + QStringLiteral(": ") + level.tagNames.join(QStringLiteral(", ")));
    }
    return levels.join(QStringLiteral(" | ")).toStdString();
}

/// The tags of a track as text: "0/0 1/0" (level/tag), or "-" when the track
/// is not in the hash.
std::string refsText(const DlpExportMyTags& tags, int trackId) {
    const auto it = tags.trackTags.constFind(track(trackId));
    if (it == tags.trackTags.constEnd()) {
        return "-";
    }
    QStringList refs;
    for (const DlpExportTagRef& ref : it.value()) {
        refs.append(QStringLiteral("%1/%2").arg(ref.level).arg(ref.tag));
    }
    return refs.join(' ').toStdString();
}

class TagExportTest : public MixxxDbTest {
  protected:
    void SetUp() override {
        SchemaManager schemaManager(dbConnection());
        ASSERT_EQ(SchemaManager::Result::UpgradeSucceeded,
                schemaManager.upgradeToSchemaVersion(
                        MixxxDb::kRequiredSchemaVersion, MixxxDb::kDefaultSchemaFile));
        m_dao.initialize(dbConnection());
    }

    int levelAt(int position) const {
        const QList<TagLevel> levels = m_dao.levels();
        return position < levels.size() ? levels[position].id : -1;
    }

    TagDao m_dao;
};

} // namespace

// Two levels and three tags: all tags go to the stick, also a tag that no
// track of the export has; only the requested tracks get links.
TEST_F(TagExportTest, TwoLevelsAndThreeTags) {
    ASSERT_TRUE(m_dao.deleteLevel(levelAt(3)));
    ASSERT_TRUE(m_dao.deleteLevel(levelAt(2)));
    const int genre = levelAt(0);
    const int components = levelAt(1);
    const int house = m_dao.createTag(genre, QStringLiteral("House"));
    const int techno = m_dao.createTag(genre, QStringLiteral("Techno"));
    const int vocal = m_dao.createTag(components, QStringLiteral("Vocal"));
    ASSERT_GT(house, 0);
    ASSERT_GT(techno, 0);
    ASSERT_GT(vocal, 0);
    ASSERT_TRUE(m_dao.setTrackTag({track(1), track(9)}, house, true));
    ASSERT_TRUE(m_dao.setTrackTag({track(1)}, vocal, true));
    ASSERT_TRUE(m_dao.setTrackTag({track(2)}, techno, true));

    const DlpExportMyTags tags =
            mixxx::myTagsForExport(m_dao, {track(1), track(2), track(3)});

    EXPECT_EQ("Genre: House, Techno | Components: Vocal", levelsText(tags));
    EXPECT_EQ("0/0 1/0", refsText(tags, 1));
    EXPECT_EQ("0/1", refsText(tags, 2));
    EXPECT_EQ("-", refsText(tags, 3)); // no tags
    EXPECT_EQ("-", refsText(tags, 9)); // not in the export
    EXPECT_EQ(2, tags.trackTags.size());
}

// The stick has four categories: a fifth level and its links stay home.
TEST_F(TagExportTest, FifthLevelIsNotExported) {
    const int extra = m_dao.createLevel(QStringLiteral("Extra"));
    ASSERT_GT(extra, 0);
    const int peak = m_dao.createTag(levelAt(2), QStringLiteral("Peak"));
    const int odd = m_dao.createTag(extra, QStringLiteral("Odd"));
    ASSERT_TRUE(m_dao.setTrackTag({track(1)}, peak, true));
    ASSERT_TRUE(m_dao.setTrackTag({track(1), track(2)}, odd, true));

    const DlpExportMyTags tags = mixxx::myTagsForExport(m_dao, {track(1), track(2)});

    EXPECT_EQ("Genre:  | Components:  | Situation: Peak | Level 4: ", levelsText(tags));
    EXPECT_EQ("2/0", refsText(tags, 1));
    EXPECT_EQ("-", refsText(tags, 2));
}

// End of AI-generated text.
