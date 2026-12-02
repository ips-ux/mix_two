#include <gtest/gtest.h>

#include <QDir>
#include <QSqlQuery>
#include <algorithm>
#include <utility>
#include <vector>
#include <QtDebug>

#include "library/searchquery.h"
#include "library/searchqueryparser.h"
#include "library/dao/tagdao.h"
#include "library/trackset/crate/crate.h"
#include "test/librarytest.h"
#include "track/track.h"
#include "util/assert.h"

TrackPointer newTestTrack() {
    TrackPointer pTrack(Track::newTemporary());
    pTrack->setAudioProperties(
            mixxx::audio::ChannelCount(2),
            mixxx::audio::SampleRate(44100),
            mixxx::audio::Bitrate(),
            mixxx::Duration::fromSeconds(180));
    return pTrack;
}

class SearchQueryParserTest : public LibraryTest {
  protected:
    SearchQueryParserTest()
            : m_parser(internalCollection(), QStringList()) {
    }

    virtual ~SearchQueryParserTest() {
    }

    TrackId addTrackToCollection(const QString& trackLocation) {
        TrackPointer pTrack =
                getOrAddTrackByLocation(trackLocation);
        return pTrack ? pTrack->getId() : TrackId();
    }

    SearchQueryParser m_parser;

    // The expected query to be returned by CrateFilterNode
    const QString m_crateFilterQuery =
        "id IN (SELECT DISTINCT track_id FROM crate_tracks"
        " JOIN crates ON crate_id=id WHERE name LIKE '%%1%' ORDER BY track_id)";
};

TEST_F(SearchQueryParserTest, EmptySearch) {
    auto pQuery(
            m_parser.parseQuery("", QString()));

    // An empty query matches all tracks.
    TrackPointer pTrack(Track::newTemporary());
    EXPECT_TRUE(pQuery->match(pTrack));

    EXPECT_STREQ(qPrintable(QString("")),
                 qPrintable(pQuery->toSql()));
}

TEST_F(SearchQueryParserTest, OneTermOneColumn) {
    m_parser.setSearchColumns({"artist"});
    auto pQuery(
            m_parser.parseQuery("asdf", QString()));

    TrackPointer pTrack(Track::newTemporary());
    pTrack->setTitle("testASDFtest");
    EXPECT_FALSE(pQuery->match(pTrack));
    pTrack->setArtist("testASDFtest");
    EXPECT_TRUE(pQuery->match(pTrack));

    EXPECT_STREQ(
            qPrintable(QString("artist IS NOT NULL AND artist LIKE '%asdf%'")),
            qPrintable(pQuery->toSql()));
}

TEST_F(SearchQueryParserTest, OneTermMultipleColumns) {
    m_parser.setSearchColumns({"artist", "album"});
    auto pQuery(
            m_parser.parseQuery("asdf", QString()));

    TrackPointer pTrack(Track::newTemporary());
    pTrack->setTitle("testASDFtest");
    EXPECT_FALSE(pQuery->match(pTrack));
    pTrack->setAlbum("testASDFtest");
    EXPECT_TRUE(pQuery->match(pTrack));

    EXPECT_STREQ(qPrintable(QString(
                         "(artist IS NOT NULL AND artist LIKE '%asdf%') OR "
                         "(album IS NOT NULL AND album LIKE '%asdf%')")),
            qPrintable(pQuery->toSql()));
}

TEST_F(SearchQueryParserTest, OneTermMultipleColumnsNegation) {
    m_parser.setSearchColumns({"artist", "album"});
    auto pQuery(
            m_parser.parseQuery("-asdf", QString()));

    TrackPointer pTrack(Track::newTemporary());
    pTrack->setTitle("testASDFtest");
    EXPECT_TRUE(pQuery->match(pTrack));
    pTrack->setAlbum("testASDFtest");
    EXPECT_FALSE(pQuery->match(pTrack));

    EXPECT_STREQ(qPrintable(QString(
                         "NOT ((artist IS NOT NULL AND artist LIKE '%asdf%') "
                         "OR (album IS NOT NULL AND album LIKE '%asdf%'))")),
            qPrintable(pQuery->toSql()));
}

TEST_F(SearchQueryParserTest, MultipleTermsOneColumn) {
    m_parser.setSearchColumns({"artist"});
    auto pQuery(
            m_parser.parseQuery("asdf zxcv", QString()));

    TrackPointer pTrack(Track::newTemporary());
    pTrack->setTitle("test zXcV test");
    EXPECT_FALSE(pQuery->match(pTrack));
    pTrack->setArtist("test zXcV test asDf");
    EXPECT_TRUE(pQuery->match(pTrack));

    EXPECT_STREQ(qPrintable(QString(
                         "(artist IS NOT NULL AND artist LIKE '%asdf%') AND "
                         "(artist IS NOT NULL AND artist LIKE '%zxcv%')")),
            qPrintable(pQuery->toSql()));
}

TEST_F(SearchQueryParserTest, MultipleTermsMultipleColumns) {
    m_parser.setSearchColumns({"artist", "album"});
    auto pQuery(
            m_parser.parseQuery("asdf zxcv", QString()));

    TrackPointer pTrack(Track::newTemporary());
    pTrack->setTitle("asdf zxcv");
    EXPECT_FALSE(pQuery->match(pTrack));
    pTrack->setArtist("zXcV");
    pTrack->setAlbum("asDF");
    EXPECT_TRUE(pQuery->match(pTrack));
    pTrack->setArtist("");
    pTrack->setAlbum("ASDF ZXCV");
    EXPECT_TRUE(pQuery->match(pTrack));

    EXPECT_STREQ(qPrintable(QString(
                         "((artist IS NOT NULL AND artist LIKE '%asdf%') OR "
                         "(album IS NOT NULL AND album LIKE '%asdf%')) "
                         "AND ((artist IS NOT NULL AND artist LIKE '%zxcv%') "
                         "OR (album IS NOT NULL AND album LIKE '%zxcv%'))")),
            qPrintable(pQuery->toSql()));
}

TEST_F(SearchQueryParserTest, MultipleTermsMultipleColumnsNegation) {
    m_parser.setSearchColumns({"artist", "album"});
    auto pQuery(
            m_parser.parseQuery("asdf -zxcv", QString()));

    TrackPointer pTrack(Track::newTemporary());
    pTrack->setTitle("asdf zxcv");
    EXPECT_FALSE(pQuery->match(pTrack));
    pTrack->setAlbum("asDF");
    EXPECT_TRUE(pQuery->match(pTrack));
    pTrack->setArtist("zXcV");
    EXPECT_FALSE(pQuery->match(pTrack));
    pTrack->setArtist("");
    pTrack->setAlbum("ASDF ZXCV");
    EXPECT_FALSE(pQuery->match(pTrack));

    EXPECT_STREQ(
            qPrintable(QString(
                    "((artist IS NOT NULL AND artist LIKE '%asdf%') OR (album "
                    "IS NOT NULL AND album LIKE '%asdf%')) "
                    "AND (NOT ((artist IS NOT NULL AND artist LIKE '%zxcv%') "
                    "OR (album IS NOT NULL AND album LIKE '%zxcv%')))")),
            qPrintable(pQuery->toSql()));
}

TEST_F(SearchQueryParserTest, TextFilter) {
    m_parser.setSearchColumns({"artist", "album"});
    auto pQuery(
            m_parser.parseQuery("comment:asdf", QString()));

    TrackPointer pTrack(Track::newTemporary());
    pTrack->setArtist("asdf");
    EXPECT_FALSE(pQuery->match(pTrack));
    pTrack->setComment("test ASDF test");
    EXPECT_TRUE(pQuery->match(pTrack));

    EXPECT_STREQ(
            qPrintable(QString("comment IS NOT NULL AND comment LIKE '%asdf%'")),
            qPrintable(pQuery->toSql()));
}

// AI-generated (Claude Code). Start of AI-generated text.
// Mix Two: "label:" filters by the record label (schema 49); plain search
// text does not look at the label.
TEST_F(SearchQueryParserTest, LabelFilterMatchesTheRecordLabel) {
    m_parser.setSearchColumns({"artist", "album"});
    auto pQuery(m_parser.parseQuery("label:warp", QString()));

    TrackPointer pTrack(Track::newTemporary());
    pTrack->setArtist("Warp");
    EXPECT_FALSE(pQuery->match(pTrack));
    pTrack->setRecordLabel("Warp Records");
    EXPECT_TRUE(pQuery->match(pTrack));
    EXPECT_STREQ(qPrintable(QString("label IS NOT NULL AND label LIKE '%warp%'")),
            qPrintable(pQuery->toSql()));
    EXPECT_TRUE(SearchQueryParser::searchableColumns().contains("label"));

    auto pPlain(m_parser.parseQuery("Records", QString()));
    TrackPointer pOther(Track::newTemporary());
    pOther->setRecordLabel("Warp Records");
    EXPECT_FALSE(pPlain->match(pOther));
}
// End of AI-generated text.

TEST_F(SearchQueryParserTest, TextFilterEquals) {
    m_parser.setSearchColumns({"artist", "album"});
    auto pQuery(m_parser.parseQuery("comment:=\"asdf\"", QString()));

    TrackPointer pTrack(Track::newTemporary());
    pTrack->setComment("test ASDF test");
    EXPECT_FALSE(pQuery->match(pTrack));
    pTrack->setComment("ASDF");
    EXPECT_TRUE(pQuery->match(pTrack));

    EXPECT_STREQ(
            qPrintable(QString("comment IS NOT NULL AND comment LIKE 'asdf'")),
            qPrintable(pQuery->toSql()));

    // Incomplete quoting should use StringMatch::Contains,
    // i.e. equal to 'comment:asdf'
    pQuery = m_parser.parseQuery("comment:=\"asdf", QString());

    pTrack->setComment("test ASDF test");
    EXPECT_TRUE(pQuery->match(pTrack));

    EXPECT_STREQ(
            qPrintable(QString("comment IS NOT NULL AND comment LIKE '%asdf%'")),
            qPrintable(pQuery->toSql()));
}

TEST_F(SearchQueryParserTest, TextFilterEmpty) {
    m_parser.setSearchColumns({"artist", "album"});
    // An empty argument should pass everything.
    auto pQuery(
            m_parser.parseQuery("comment:", QString()));

    TrackPointer pTrack(Track::newTemporary());
    pTrack->setComment("test ASDF test");
    EXPECT_TRUE(pQuery->match(pTrack));

    EXPECT_STREQ(
        qPrintable(QString("")),
        qPrintable(pQuery->toSql()));
}

TEST_F(SearchQueryParserTest, TextFilterQuote) {
    m_parser.setSearchColumns({"artist", "album"});
    auto pQuery(
            m_parser.parseQuery("comment:\"asdf zxcv\"", QString()));

    TrackPointer pTrack(Track::newTemporary());
    pTrack->setArtist("asdf zxcv");
    EXPECT_FALSE(pQuery->match(pTrack));
    pTrack->setComment("test ASDF zxcv test");
    EXPECT_TRUE(pQuery->match(pTrack));

    EXPECT_STREQ(
            qPrintable(QString("comment IS NOT NULL AND comment LIKE '%asdf zxcv%'")),
            qPrintable(pQuery->toSql()));
}

TEST_F(SearchQueryParserTest, TextFilterQuote_NoEndQuoteTakesWholeQuery) {
    m_parser.setSearchColumns({"artist", "album"});
    auto pQuery(
            m_parser.parseQuery("comment:\"asdf zxcv qwer", QString()));

    TrackPointer pTrack(Track::newTemporary());
    pTrack->setArtist("asdf zxcv qwer");
    EXPECT_FALSE(pQuery->match(pTrack));
    pTrack->setComment("test ASDF zxcv qwer test");
    EXPECT_TRUE(pQuery->match(pTrack));

    EXPECT_STREQ(
            qPrintable(QString("comment IS NOT NULL AND comment LIKE '%asdf zxcv qwer%'")),
            qPrintable(pQuery->toSql()));
}

TEST_F(SearchQueryParserTest, TextFilterAllowsSpace) {
    m_parser.setSearchColumns({"artist", "album"});
    auto pQuery(
            m_parser.parseQuery("comment: asdf", QString()));

    TrackPointer pTrack(Track::newTemporary());
    pTrack->setArtist("asdf");
    EXPECT_FALSE(pQuery->match(pTrack));
    pTrack->setComment("test ASDF test");
    EXPECT_TRUE(pQuery->match(pTrack));

    EXPECT_STREQ(
            qPrintable(QString("comment IS NOT NULL AND comment LIKE '%asdf%'")),
            qPrintable(pQuery->toSql()));
}

TEST_F(SearchQueryParserTest, TextFilterQuotes) {
    m_parser.setSearchColumns({"artist", "album"});
    auto pQuery(
            m_parser.parseQuery("comment:\"asdf ewe\"", QString()));

    TrackPointer pTrack(Track::newTemporary());
    pTrack->setArtist("asdf");
    EXPECT_FALSE(pQuery->match(pTrack));
    pTrack->setComment("test ASDF ewetest");
    EXPECT_TRUE(pQuery->match(pTrack));

    EXPECT_STREQ(
            qPrintable(QString("comment IS NOT NULL AND comment LIKE '%asdf ewe%'")),
            qPrintable(pQuery->toSql()));
}

TEST_F(SearchQueryParserTest, TextFilterDecoration) {
    m_parser.setSearchColumns({"artist", "album"});
    auto pQuery(m_parser.parseQuery(
            QString::fromUtf8("comment:\"asdf\xC2\xB0 ewe\""),
            QString())); // with ˚

    TrackPointer pTrack(Track::newTemporary());
    pTrack->setArtist("asdf");
    EXPECT_FALSE(pQuery->match(pTrack));
    pTrack->setComment("test ASDF  ewetest");
    EXPECT_FALSE(pQuery->match(pTrack));

    pTrack->setComment(QString::fromUtf8("comment:\"asdf\xC2\xB0 ewe\""));
    EXPECT_TRUE(pQuery->match(pTrack));

    qDebug() << pQuery->toSql();

    EXPECT_STREQ(qPrintable(QString::fromUtf8("comment IS NOT NULL AND comment "
                                              "LIKE '%asdf\xC2\xB0 ewe%'")),
            qPrintable(pQuery->toSql()));
}

TEST_F(SearchQueryParserTest, TextFilterTrailingSpace) {
    m_parser.setSearchColumns({"artist", "album"});
    auto pQuery(
            m_parser.parseQuery("comment:\"asdf \"", QString()));

    TrackPointer pTrack(Track::newTemporary());
    pTrack->setArtist("asdf");
    EXPECT_FALSE(pQuery->match(pTrack));
    pTrack->setComment("test ASDF test");
    EXPECT_TRUE(pQuery->match(pTrack));

    EXPECT_STREQ(
            qPrintable(QString("comment IS NOT NULL AND comment LIKE '%asdf _%'")),
            qPrintable(pQuery->toSql()));

    // We allow to search for two consequitve spaces
    auto pQuery2(
            m_parser.parseQuery("comment:\"  \"", QString()));

    EXPECT_FALSE(pQuery2->match(pTrack));

    EXPECT_STREQ(
            qPrintable(QString("comment IS NOT NULL AND comment LIKE '%  _%'")),
            qPrintable(pQuery2->toSql()));
}

TEST_F(SearchQueryParserTest, TextFilterNegation) {
    m_parser.setSearchColumns({"artist", "album"});
    auto pQuery(
            m_parser.parseQuery("-comment: asdf", QString()));

    TrackPointer pTrack(Track::newTemporary());
    pTrack->setArtist("asdf");
    EXPECT_TRUE(pQuery->match(pTrack));
    pTrack->setComment("test ASDF test");
    EXPECT_FALSE(pQuery->match(pTrack));

    EXPECT_STREQ(
            qPrintable(QString("NOT (comment IS NOT NULL AND comment LIKE '%asdf%')")),
            qPrintable(pQuery->toSql()));
}

TEST_F(SearchQueryParserTest, NumericFilter) {
    m_parser.setSearchColumns({"artist", "album"});
    auto pQuery(m_parser.parseQuery("bitrate:127", QString()));

    TrackPointer pTrack = newTestTrack();
    pTrack->setBitrate(128);
    EXPECT_FALSE(pQuery->match(pTrack));
    pTrack->setBitrate(127);
    EXPECT_TRUE(pQuery->match(pTrack));

    EXPECT_STREQ(
            qPrintable(QString("bitrate = 127")),
            qPrintable(pQuery->toSql()));
}

TEST_F(SearchQueryParserTest, NumericFilterYear) {
    m_parser.setSearchColumns({"year"});

    auto pQuery(
            m_parser.parseQuery("year:1969", QString()));

    TrackPointer pTrack = newTestTrack();
    EXPECT_FALSE(pQuery->match(pTrack));
    // Note: The sourounding spaces are checking that a user input is popperly trimmed.
    pTrack->setYear(" 1969-08-15 ");
    EXPECT_TRUE(pQuery->match(pTrack));
    pTrack->setYear(" 19690815 ");
    EXPECT_TRUE(pQuery->match(pTrack));
    pTrack->setYear(" 1969-extra ");
    EXPECT_TRUE(pQuery->match(pTrack));

    EXPECT_STREQ(
            qPrintable(QStringLiteral("CAST(substr(year,1,4) AS INTEGER) = 1969")),
            qPrintable(pQuery->toSql()));
}

TEST_F(SearchQueryParserTest, NumericFilterEmpty) {
    m_parser.setSearchColumns({"artist", "album"});
    auto pQuery(m_parser.parseQuery("bitrate:", QString()));

    TrackPointer pTrack = newTestTrack();
    pTrack->setBitrate(127);
    EXPECT_TRUE(pQuery->match(pTrack));

    EXPECT_STREQ(
        qPrintable(QString("")),
        qPrintable(pQuery->toSql()));
}

TEST_F(SearchQueryParserTest, NumericFilterNegation) {
    m_parser.setSearchColumns({"artist", "album"});
    auto pQuery(m_parser.parseQuery("-bitrate:127", QString()));

    TrackPointer pTrack = newTestTrack();
    pTrack->setBitrate(129);
    EXPECT_TRUE(pQuery->match(pTrack));
    pTrack->setBitrate(127);
    EXPECT_FALSE(pQuery->match(pTrack));

    EXPECT_STREQ(
            qPrintable(QString("NOT (bitrate = 127)")),
            qPrintable(pQuery->toSql()));
}

TEST_F(SearchQueryParserTest, NumericFilterAllowsSpace) {
    m_parser.setSearchColumns({"artist", "album"});
    auto pQuery(m_parser.parseQuery("bitrate: 127", QString()));

    TrackPointer pTrack = newTestTrack();
    pTrack->setBitrate(128);
    EXPECT_FALSE(pQuery->match(pTrack));
    pTrack->setBitrate(127);
    EXPECT_TRUE(pQuery->match(pTrack));

    EXPECT_STREQ(qPrintable(QString("bitrate = 127")),
            qPrintable(pQuery->toSql()));
}

TEST_F(SearchQueryParserTest, NumericFilterOperators) {
    m_parser.setSearchColumns({"artist", "album"});
    auto pQuery(m_parser.parseQuery("bitrate:>127", QString()));

    TrackPointer pTrack = newTestTrack();
    pTrack->setBitrate(127);
    EXPECT_FALSE(pQuery->match(pTrack));
    pTrack->setBitrate(128);
    EXPECT_TRUE(pQuery->match(pTrack));
    EXPECT_STREQ(
            qPrintable(QString("bitrate > 127")),
            qPrintable(pQuery->toSql()));

    pQuery = m_parser.parseQuery("bitrate:>=127", QString());
    pTrack->setBitrate(126);
    EXPECT_FALSE(pQuery->match(pTrack));
    pTrack->setBitrate(127);
    EXPECT_TRUE(pQuery->match(pTrack));
    EXPECT_STREQ(
            qPrintable(QString("bitrate >= 127")),
            qPrintable(pQuery->toSql()));

    pQuery = m_parser.parseQuery("bitrate:<127", QString());
    pTrack->setBitrate(127);
    EXPECT_FALSE(pQuery->match(pTrack));
    pTrack->setBitrate(126);
    EXPECT_TRUE(pQuery->match(pTrack));
    EXPECT_STREQ(
            qPrintable(QString("bitrate < 127")),
            qPrintable(pQuery->toSql()));

    pQuery = m_parser.parseQuery("bitrate:<=127", QString());
    pTrack->setBitrate(129);
    EXPECT_FALSE(pQuery->match(pTrack));
    pTrack->setBitrate(127);
    EXPECT_TRUE(pQuery->match(pTrack));
    EXPECT_STREQ(
            qPrintable(QString("bitrate <= 127")),
            qPrintable(pQuery->toSql()));

    pQuery = m_parser.parseQuery("bitrate:=127", QString());
    pTrack->setBitrate(129);
    EXPECT_FALSE(pQuery->match(pTrack));
    pTrack->setBitrate(127);
    EXPECT_TRUE(pQuery->match(pTrack));
    EXPECT_STREQ(
            qPrintable(QString("bitrate = 127")),
            qPrintable(pQuery->toSql()));
}

TEST_F(SearchQueryParserTest, NumericRangeFilter) {
    m_parser.setSearchColumns({"artist", "album"});
    auto pQuery(m_parser.parseQuery("bitrate:127-129", QString()));

    TrackPointer pTrack = newTestTrack();
    pTrack->setBitrate(125);
    EXPECT_FALSE(pQuery->match(pTrack));
    pTrack->setBitrate(127);
    EXPECT_TRUE(pQuery->match(pTrack));
    pTrack->setBitrate(129);
    EXPECT_TRUE(pQuery->match(pTrack));

    EXPECT_STREQ(
            qPrintable(QString("bitrate BETWEEN 127 AND 129")),
            qPrintable(pQuery->toSql()));
}

TEST_F(SearchQueryParserTest, BpmFilter) {
    m_parser.setSearchColumns({"artist", "album"});

    // Test BpmFilter's MatchModes:

    // HalveDouble even
    auto pQuery = m_parser.parseQuery("bpm:126", QString());
    TrackPointer pTrack = newTestTrack();
    EXPECT_FALSE(pQuery->match(pTrack));
    pTrack->trySetBpm(126.13);
    EXPECT_TRUE(pQuery->match(pTrack));

    EXPECT_STREQ(
            qPrintable(QString("(bpm >= 125.95 AND bpm < 127) OR "
                               "(bpm >= 62.95 AND bpm < 64) OR "
                               "(bpm >= 251.95 AND bpm < 254)")),
            qPrintable(pQuery->toSql()));

    // HalveDouble uneven
    pQuery = m_parser.parseQuery("bpm:127", QString());
    EXPECT_FALSE(pQuery->match(pTrack));
    pTrack->trySetBpm(127.13);
    EXPECT_TRUE(pQuery->match(pTrack));

    EXPECT_STREQ(
            qPrintable(QString("(bpm >= 126.95 AND bpm < 128) OR "
                               "(bpm >= 62.95 AND bpm < 64.5) OR "
                               "(bpm >= 253.95 AND bpm < 256)")),
            qPrintable(pQuery->toSql()));

    // HalveDoubleStrict
    pQuery = m_parser.parseQuery("bpm:127.12", QString());
    EXPECT_FALSE(pQuery->match(pTrack));
    pTrack->trySetBpm(127.12);
    EXPECT_TRUE(pQuery->match(pTrack));

    EXPECT_STREQ(
            qPrintable(QString("(bpm BETWEEN 127.115 AND 127.125) OR "
                               "(bpm BETWEEN 63.555 AND 63.565) OR "
                               "(bpm BETWEEN 254.235 AND 254.245)")),
            qPrintable(pQuery->toSql()));

    // ExplicitStrict
    // '=' omits halve/double ==> MatchMode::Explicit
    // decimals engage Strict mode
    pQuery = m_parser.parseQuery("bpm:=127.12", QString());
    EXPECT_TRUE(pQuery->match(pTrack));
    pTrack->trySetBpm(127.13);
    EXPECT_FALSE(pQuery->match(pTrack));

    EXPECT_STREQ(
            qPrintable(QString("bpm BETWEEN 127.115 AND 127.125")),
            qPrintable(pQuery->toSql()));

    // Range
    pQuery = m_parser.parseQuery("bpm:127.12-129", QString());
    pTrack->trySetBpm(125);
    EXPECT_FALSE(pQuery->match(pTrack));
    pTrack->trySetBpm(127.12);
    EXPECT_TRUE(pQuery->match(pTrack));
    pTrack->trySetBpm(129);
    EXPECT_TRUE(pQuery->match(pTrack));

    EXPECT_STREQ(
            qPrintable(QString("bpm BETWEEN 127.12 AND 129")),
            qPrintable(pQuery->toSql()));

    // Fuzzy
    // Should be enabled by default and default range is 6% (= 75% of default
    // pitch slider range)
    pQuery = m_parser.parseQuery("~bpm:100", QString());
    EXPECT_FALSE(pQuery->match(pTrack));
    pTrack->trySetBpm(106);
    EXPECT_TRUE(pQuery->match(pTrack));
    pTrack->trySetBpm(94);
    EXPECT_TRUE(pQuery->match(pTrack));

    EXPECT_STREQ(
            qPrintable(QString("(bpm >= 94 AND bpm < 106) OR (bpm >= 47 AND "
                               "bpm < 53) OR (bpm >= 188 AND bpm < 212)")),
            qPrintable(pQuery->toSql()));

    // Test empty BPM (incomplete query)
    pQuery = m_parser.parseQuery("bpm:", QString());
    EXPECT_TRUE(pQuery->match(pTrack));

    EXPECT_STREQ(
            qPrintable(QString("")),
            qPrintable(pQuery->toSql()));

    // Null
    pQuery = m_parser.parseQuery("bpm:\"\"", QString());
    EXPECT_FALSE(pQuery->match(pTrack));

    EXPECT_STREQ(
            qPrintable(QString("bpm IS 0")),
            qPrintable(pQuery->toSql()));
    // Null
    pQuery = m_parser.parseQuery("bpm:00.0", QString());
    EXPECT_FALSE(pQuery->match(pTrack));

    EXPECT_STREQ(
            qPrintable(QString("bpm IS 0")),
            qPrintable(pQuery->toSql()));
    // Null
    pQuery = m_parser.parseQuery("bpm:-", QString());
    EXPECT_FALSE(pQuery->match(pTrack));

    EXPECT_STREQ(
            qPrintable(QString("bpm IS 0")),
            qPrintable(pQuery->toSql()));

    // Invalid ~bpm:= | ~bpm:12-34
    pQuery = m_parser.parseQuery("~bpm:=106", QString());
    EXPECT_FALSE(pQuery->match(pTrack));

    EXPECT_STREQ(
            qPrintable(QString("bpm IS NULL")),
            qPrintable(pQuery->toSql()));
}

TEST_F(SearchQueryParserTest, NumPlusMinusOperator) {
    m_parser.setSearchColumns({"artist", "album"});

    // Test the +/- suffix for numerical queries
    // + means >=
    // - means <=

    // BPM
    TrackPointer pTrack = newTestTrack();
    pTrack->trySetBpm(124);
    auto pQuery = m_parser.parseQuery("bpm:123+", QString());
    EXPECT_TRUE(pQuery->match(pTrack));

    EXPECT_STREQ(
            qPrintable(QString("bpm >= 123")),
            qPrintable(pQuery->toSql()));

    pQuery = m_parser.parseQuery("bpm:125+", QString());
    EXPECT_FALSE(pQuery->match(pTrack));

    pQuery = m_parser.parseQuery("bpm:124-", QString());
    EXPECT_TRUE(pQuery->match(pTrack));

    // Duration
    pTrack->setDuration(91);
    pQuery = m_parser.parseQuery("duration:1:30+", QString());

    EXPECT_STREQ(
            qPrintable(QString("duration >= 90")),
            qPrintable(pQuery->toSql()));

    EXPECT_TRUE(pQuery->match(pTrack));

    pQuery = m_parser.parseQuery("duration:1:25-", QString());
    EXPECT_FALSE(pQuery->match(pTrack));

    pQuery = m_parser.parseQuery("duration:1:31-", QString());
    EXPECT_TRUE(pQuery->match(pTrack));
}

TEST_F(SearchQueryParserTest, MultipleFilters) {
    m_parser.setSearchColumns({"artist", "title"});
    auto pQuery(
            m_parser.parseQuery("bpm:127.12-129 artist:\"com truise\" Colorvision", QString()));

    TrackPointer pTrack = newTestTrack();
    pTrack->trySetBpm(128);
    EXPECT_FALSE(pQuery->match(pTrack));
    pTrack->setArtist("Com Truise");
    EXPECT_FALSE(pQuery->match(pTrack));
    pTrack->setTitle("Colorvision");
    EXPECT_TRUE(pQuery->match(pTrack));

    EXPECT_STREQ(
            qPrintable(QString(
                    "(bpm BETWEEN 127.12 AND 129) AND "
                    "((artist IS NOT NULL AND artist LIKE '%com truise%') OR "
                    "(album_artist IS NOT NULL AND album_artist LIKE '%com "
                    "truise%')) AND "
                    "((artist IS NOT NULL AND artist LIKE '%colorvision%') OR "
                    "(title IS NOT NULL AND title LIKE '%colorvision%'))")),
            qPrintable(pQuery->toSql()));
}

TEST_F(SearchQueryParserTest, ExtraFilterAppended) {
    m_parser.setSearchColumns({"artist"});
    auto pQuery(
            m_parser.parseQuery("asdf", "1 > 2"));

    TrackPointer pTrack = newTestTrack();
    pTrack->setArtist("zxcv");
    EXPECT_FALSE(pQuery->match(pTrack));
    pTrack->setArtist("asdf");
    EXPECT_TRUE(pQuery->match(pTrack));

    EXPECT_STREQ(
            qPrintable(QString("(1 > 2) AND (artist IS NOT NULL AND artist LIKE '%asdf%')")),
            qPrintable(pQuery->toSql()));
}

TEST_F(SearchQueryParserTest, HumanReadableDurationSearch) {
    m_parser.setSearchColumns({"artist", "album"});
    auto pQuery(
            m_parser.parseQuery("duration:1:30", QString()));

    TrackPointer pTrack = newTestTrack();
    pTrack->setDuration(91);
    EXPECT_FALSE(pQuery->match(pTrack));
    pTrack->setDuration(90);
    EXPECT_TRUE(pQuery->match(pTrack));

    EXPECT_STREQ(
        qPrintable(QString("duration = 90")),
        qPrintable(pQuery->toSql()));

    pQuery = m_parser.parseQuery("duration:1m30s", QString());
    pTrack->setDuration(91);
    EXPECT_FALSE(pQuery->match(pTrack));
    pTrack->setDuration(90);
    EXPECT_TRUE(pQuery->match(pTrack));

    EXPECT_STREQ(
        qPrintable(QString("duration = 90")),
        qPrintable(pQuery->toSql()));

    pQuery = m_parser.parseQuery("duration:90", QString());
    pTrack->setDuration(91);
    EXPECT_FALSE(pQuery->match(pTrack));
    pTrack->setDuration(90);
    EXPECT_TRUE(pQuery->match(pTrack));

    EXPECT_STREQ(
        qPrintable(QString("duration = 90")),
        qPrintable(pQuery->toSql()));
}

TEST_F(SearchQueryParserTest, HumanReadableDurationSearchWithOperators) {
    m_parser.setSearchColumns({"artist", "album"});
    auto pQuery(
            m_parser.parseQuery("duration:>1:30", QString()));

    TrackPointer pTrack = newTestTrack();
    pTrack->setDuration(89);
    EXPECT_FALSE(pQuery->match(pTrack));
    pTrack->setDuration(91);
    EXPECT_TRUE(pQuery->match(pTrack));
    EXPECT_STREQ(
        qPrintable(QString("duration > 90")),
        qPrintable(pQuery->toSql()));

    pQuery = m_parser.parseQuery("duration:>=90", QString());
    pTrack->setDuration(89);
    EXPECT_FALSE(pQuery->match(pTrack));
    pTrack->setDuration(90);
    EXPECT_TRUE(pQuery->match(pTrack));
    EXPECT_STREQ(
        qPrintable(QString("duration >= 90")),
        qPrintable(pQuery->toSql()));

    pQuery = m_parser.parseQuery("duration:>=1:30", QString());
    pTrack->setDuration(89);
    EXPECT_FALSE(pQuery->match(pTrack));
    pTrack->setDuration(90);
    EXPECT_TRUE(pQuery->match(pTrack));
    EXPECT_STREQ(
        qPrintable(QString("duration >= 90")),
        qPrintable(pQuery->toSql()));

    pQuery = m_parser.parseQuery("duration:<2:30", QString());
    pTrack->setDuration(151);
    EXPECT_FALSE(pQuery->match(pTrack));
    pTrack->setDuration(89);
    EXPECT_TRUE(pQuery->match(pTrack));
    EXPECT_STREQ(
        qPrintable(QString("duration < 150")),
        qPrintable(pQuery->toSql()));

    pQuery = m_parser.parseQuery("duration:<=2:30", QString());
    pTrack->setDuration(191);
    EXPECT_FALSE(pQuery->match(pTrack));
    pTrack->setDuration(150);
    EXPECT_TRUE(pQuery->match(pTrack));
    EXPECT_STREQ(
        qPrintable(QString("duration <= 150")),
        qPrintable(pQuery->toSql()));

    pQuery = m_parser.parseQuery("duration:<=150", QString());
    pTrack->setDuration(191);
    EXPECT_FALSE(pQuery->match(pTrack));
    pTrack->setDuration(150);
    EXPECT_TRUE(pQuery->match(pTrack));
    EXPECT_STREQ(
        qPrintable(QString("duration <= 150")),
        qPrintable(pQuery->toSql()));

    pQuery = m_parser.parseQuery("duration:<=2m30s", QString());
    pTrack->setDuration(191);
    EXPECT_FALSE(pQuery->match(pTrack));
    pTrack->setDuration(150);
    EXPECT_TRUE(pQuery->match(pTrack));
    EXPECT_STREQ(
        qPrintable(QString("duration <= 150")),
        qPrintable(pQuery->toSql()));

    pQuery = m_parser.parseQuery("duration:<=2m", QString());
    pTrack->setDuration(191);
    EXPECT_FALSE(pQuery->match(pTrack));
    pTrack->setDuration(110);
    EXPECT_TRUE(pQuery->match(pTrack));
    EXPECT_STREQ(
        qPrintable(QString("duration <= 120")),
        qPrintable(pQuery->toSql()));

    pQuery = m_parser.parseQuery("duration:<=2:", QString());
    pTrack->setDuration(191);
    EXPECT_FALSE(pQuery->match(pTrack));
    pTrack->setDuration(110);
    EXPECT_TRUE(pQuery->match(pTrack));
    EXPECT_STREQ(
        qPrintable(QString("duration <= 120")),
        qPrintable(pQuery->toSql()));

    pQuery = m_parser.parseQuery("duration:>=1:3", QString());
    pTrack->setDuration(60);
    EXPECT_FALSE(pQuery->match(pTrack));
    pTrack->setDuration(150);
    EXPECT_TRUE(pQuery->match(pTrack));
    EXPECT_STREQ(
        qPrintable(QString("duration >= 63")),
        qPrintable(pQuery->toSql()));

    // Seconds out of range
    pQuery = m_parser.parseQuery("duration:>=1:60", QString());
    pTrack->setDuration(60);
    EXPECT_FALSE(pQuery->match(pTrack));
    EXPECT_TRUE(pQuery->toSql().isEmpty());
}

TEST_F(SearchQueryParserTest, HumanReadableDurationSearchwithRangeFilter) {
    m_parser.setSearchColumns({"artist", "album"});
    auto pQuery(
            m_parser.parseQuery("duration:2:30-3:20", QString()));

    TrackPointer pTrack = newTestTrack();
    pTrack->setDuration(80);
    EXPECT_FALSE(pQuery->match(pTrack));
    pTrack->setDuration(150);
    EXPECT_TRUE(pQuery->match(pTrack));
    pTrack->setDuration(199);
    EXPECT_TRUE(pQuery->match(pTrack));

    EXPECT_STREQ(
            qPrintable(QString("duration BETWEEN 150 AND 200")),
            qPrintable(pQuery->toSql()));

    pQuery = m_parser.parseQuery("duration:2:30-200", QString());
    pTrack->setDuration(80);
    EXPECT_FALSE(pQuery->match(pTrack));
    pTrack->setDuration(150);
    EXPECT_TRUE(pQuery->match(pTrack));
    pTrack->setDuration(199);
    EXPECT_TRUE(pQuery->match(pTrack));

    EXPECT_STREQ(
            qPrintable(QString("duration BETWEEN 150 AND 200")),
            qPrintable(pQuery->toSql()));

    pQuery = m_parser.parseQuery("duration:150-200", QString());
    pTrack->setDuration(80);
    EXPECT_FALSE(pQuery->match(pTrack));
    pTrack->setDuration(150);
    EXPECT_TRUE(pQuery->match(pTrack));
    pTrack->setDuration(199);
    EXPECT_TRUE(pQuery->match(pTrack));

    EXPECT_STREQ(
            qPrintable(QString("duration BETWEEN 150 AND 200")),
            qPrintable(pQuery->toSql()));

    pQuery = m_parser.parseQuery("duration:2m30s-3m20s", QString());
    pTrack->setDuration(80);
    EXPECT_FALSE(pQuery->match(pTrack));
    pTrack->setDuration(150);
    EXPECT_TRUE(pQuery->match(pTrack));
    pTrack->setDuration(199);
    EXPECT_TRUE(pQuery->match(pTrack));

    EXPECT_STREQ(
            qPrintable(QString("duration BETWEEN 150 AND 200")),
            qPrintable(pQuery->toSql()));
}

TEST_F(SearchQueryParserTest, CrateFilter) {
    // User's search term
    QString searchTerm = "test";

    // Parse the user query
    auto pQuery(m_parser.parseQuery(QString("crate: %1").arg(searchTerm), QString()));

    // locations for test tracks
    const QString kTrackALocationTest(getTestFile(QStringLiteral("-jpg.mp3")));
    const QString kTrackBLocationTest(getTestFile(QStringLiteral("-png.mp3")));

    // Create new crate and add it to the collection
    Crate testCrate;
    testCrate.setName(searchTerm);
    CrateId testCrateId;
    internalCollection()->insertCrate(testCrate, &testCrateId);

    // Add the track in the collection
    TrackId trackAId = addTrackToCollection(kTrackALocationTest);
    TrackPointer pTrackA(Track::newDummy(kTrackALocationTest, trackAId));
    TrackId trackBId = addTrackToCollection(kTrackBLocationTest);
    TrackPointer pTrackB(Track::newDummy(kTrackBLocationTest, trackBId));

    // Add track A to the newly created crate
    QList<TrackId> trackIds;
    trackIds << trackAId;
    internalCollection()->addCrateTracks(testCrateId, trackIds);

    EXPECT_TRUE(pQuery->match(pTrackA));
    EXPECT_FALSE(pQuery->match(pTrackB));

    EXPECT_STREQ(
                 qPrintable(m_crateFilterQuery.arg(searchTerm)),
                 qPrintable(pQuery->toSql()));
}

TEST_F(SearchQueryParserTest, ShortCrateFilter) {
    // User's search term
    QString crateName = "somecrate";
    QString searchTerm = "ecrat";
    m_parser.setSearchColumns({"crate", "artist", "comment"});
    // Parse the user query
    auto pQuery(m_parser.parseQuery(QString("%1").arg(searchTerm), QString()));

    // locations for test tracks
    const QString kTrackALocationTest(getTestFile(QStringLiteral("-jpg.mp3")));
    const QString kTrackBLocationTest(getTestFile(QStringLiteral("-png.mp3")));
    const QString kTrackCLocationTest(getTestFile(QStringLiteral("-vbr.mp3")));

    // Create new crate and add it to the collection
    Crate testCrate;
    testCrate.setName(crateName);
    CrateId testCrateId;
    internalCollection()->insertCrate(testCrate, &testCrateId);

    // Add the track in the collection
    TrackId trackAId = addTrackToCollection(kTrackALocationTest);
    TrackPointer pTrackA(Track::newDummy(kTrackALocationTest, trackAId));
    TrackId trackBId = addTrackToCollection(kTrackBLocationTest);
    TrackPointer pTrackB(Track::newDummy(kTrackBLocationTest, trackBId));
    TrackId trackCId = addTrackToCollection(kTrackCLocationTest);
    TrackPointer pTrackC(Track::newDummy(kTrackCLocationTest, trackCId));
    pTrackC->setComment("garbage somecrate garbage");

    // Add track A to the newly created crate
    QList<TrackId> trackIds;
    trackIds << trackAId;
    internalCollection()->addCrateTracks(testCrateId, trackIds);

    EXPECT_TRUE(pQuery->match(pTrackA));
    EXPECT_FALSE(pQuery->match(pTrackB));
    EXPECT_TRUE(pQuery->match(pTrackC));
}

TEST_F(SearchQueryParserTest, CrateFilterEmpty) {
    // Empty should match everything
    auto pQuery(m_parser.parseQuery(QString("crate: "), QString()));

    TrackPointer pTrackA(Track::newTemporary());

    EXPECT_TRUE(pQuery->match(pTrackA));

    EXPECT_STREQ(
                 qPrintable(""),
                 qPrintable(pQuery->toSql()));
}

// Checks if the crate filter works with quoted text with whitespaces
TEST_F(SearchQueryParserTest, CrateFilterQuote){
    // User's search term
    QString searchTerm = "test with whitespace";

    // Parse the user query
    auto pQuery(m_parser.parseQuery(QString("crate: \"%1\"").arg(searchTerm), QString()));

    // locations for test tracks
    const QString kTrackALocationTest(getTestFile(QStringLiteral("-jpg.mp3")));
    const QString kTrackBLocationTest(getTestFile(QStringLiteral("-png.mp3")));

    // Create new crate and add it to the collection
    Crate testCrate;
    testCrate.setName(searchTerm);
    CrateId testCrateId;
    internalCollection()->insertCrate(testCrate, &testCrateId);

    // Add the tracks in the collection
    TrackId trackAId = addTrackToCollection(kTrackALocationTest);
    TrackPointer pTrackA(Track::newDummy(kTrackALocationTest, trackAId));
    TrackId trackBId = addTrackToCollection(kTrackBLocationTest);
    TrackPointer pTrackB(Track::newDummy(kTrackBLocationTest, trackBId));

    // Add track A to the newly created crate
    QList<TrackId> trackIds;
    trackIds << trackAId;
    internalCollection()->addCrateTracks(testCrateId, trackIds);

    EXPECT_TRUE(pQuery->match(pTrackA));
    EXPECT_FALSE(pQuery->match(pTrackB));

    EXPECT_STREQ(
                 qPrintable(m_crateFilterQuery.arg(searchTerm)),
                 qPrintable(pQuery->toSql()));
}

// Tests if the crate filter works along with other filters (artist)
TEST_F(SearchQueryParserTest, CrateFilterWithOther){
    QStringList searchColumns;
    searchColumns << "artist"
                  << "album";

    // User's search term
    QString searchTerm = "test";

    // Parse the user query
    auto pQuery(m_parser.parseQuery(QString("crate: %1 artist: asdf").arg(searchTerm), QString()));

    // locations for test tracks
    const QString kTrackALocationTest(getTestFile(QStringLiteral("-jpg.mp3")));
    const QString kTrackBLocationTest(getTestFile(QStringLiteral("-png.mp3")));

    // Create new crate and add it to the collection
    Crate testCrate;
    testCrate.setName(searchTerm);
    CrateId testCrateId;
    internalCollection()->insertCrate(testCrate, &testCrateId);

    // Add the tracks in the collection
    TrackId trackAId = addTrackToCollection(kTrackALocationTest);
    TrackPointer pTrackA(Track::newDummy(kTrackALocationTest, trackAId));
    TrackId trackBId = addTrackToCollection(kTrackBLocationTest);
    TrackPointer pTrackB(Track::newDummy(kTrackBLocationTest, trackBId));

    // Add trackA to the newly created crate
    QList<TrackId> trackIds;
    trackIds << trackAId;
    internalCollection()->addCrateTracks(testCrateId, trackIds);

    pTrackA->setArtist("asdf");
    pTrackB->setArtist("asdf");

    EXPECT_TRUE(pQuery->match(pTrackA));
    EXPECT_FALSE(pQuery->match(pTrackB));

    EXPECT_STREQ(qPrintable("(" + m_crateFilterQuery.arg(searchTerm) +
                         ") AND ((artist IS NOT NULL AND artist LIKE '%asdf%') "
                         "OR (album_artist IS NOT NULL AND album_artist LIKE "
                         "'%asdf%'))"),
            qPrintable(pQuery->toSql()));
}

TEST_F(SearchQueryParserTest, CrateFilterWithCrateFilterAndNegation){
    // User's search term
    QString searchTermA = "testA'1"; // Also a test if "'" is escaped #9419
    QString searchTermAEsc = "testA''1";
    QString searchTermB = "testB";

    // Parse the user query
    auto pQueryA(m_parser.parseQuery(
            QString("crate: %1 crate: %2").arg(searchTermA, searchTermB),
            QString()));

    // locations for test tracks
    const QString kTrackALocationTest(getTestFile(QStringLiteral("-jpg.mp3")));
    const QString kTrackBLocationTest(getTestFile(QStringLiteral("-png.mp3")));

    // Create new crates and add them to the collection
    Crate testCrateA;
    testCrateA.setName(searchTermA);
    CrateId testCrateAId;
    internalCollection()->insertCrate(testCrateA, &testCrateAId);
    Crate testCrateB;
    testCrateB.setName(searchTermB);
    CrateId testCrateBId;
    internalCollection()->insertCrate(testCrateB, &testCrateBId);

    // Add the tracks in the collection
    TrackId trackAId = addTrackToCollection(kTrackALocationTest);
    TrackPointer pTrackA(Track::newDummy(kTrackALocationTest, trackAId));
    TrackId trackBId = addTrackToCollection(kTrackBLocationTest);
    TrackPointer pTrackB(Track::newDummy(kTrackBLocationTest, trackBId));

    // Add trackA and trackB to crate A
    QList<TrackId> trackIdsA;
    trackIdsA << trackAId << trackBId;
    internalCollection()->addCrateTracks(testCrateAId, trackIdsA);

    // Add trackA to crate B
    QList<TrackId> trackIdsB;
    trackIdsB << trackAId;
    internalCollection()->addCrateTracks(testCrateBId, trackIdsB);

    EXPECT_TRUE(pQueryA->match(pTrackA));
    EXPECT_FALSE(pQueryA->match(pTrackB));

    EXPECT_STREQ(
                 qPrintable("(" + m_crateFilterQuery.arg(searchTermAEsc) +
                            ") AND (" + m_crateFilterQuery.arg(searchTermB) + ")"),
                 qPrintable(pQueryA->toSql()));

    // parse again to test negation
    auto pQueryB(m_parser.parseQuery(
            QString("crate: %1 -crate: %2").arg(searchTermA, searchTermB),
            QString()));

    EXPECT_FALSE(pQueryB->match(pTrackA));
    EXPECT_TRUE(pQueryB->match(pTrackB));

    EXPECT_STREQ(
                 qPrintable("(" + m_crateFilterQuery.arg(searchTermAEsc) +
                            ") AND (NOT (" + m_crateFilterQuery.arg(searchTermB) + "))"),
                 qPrintable(pQueryB->toSql()));
}

TEST_F(SearchQueryParserTest, SplitQueryIntoWords) {
    QStringList rv = SearchQueryParser::splitQueryIntoWords(QString("a test b"));
    QStringList ex = QStringList() << "a"
                                   << "test"
                                   << "b";
    qDebug() << rv << ex;
    EXPECT_EQ(rv, ex);

    QStringList rv2 = SearchQueryParser::splitQueryIntoWords(QString("a \"test ' b\" x"));
    QStringList ex2 = QStringList() << "a"
                                    << "\"test ' b\""
                                    << "x";
    qDebug() << rv2 << ex2;
    EXPECT_EQ(rv2, ex2);

    QStringList rv3 = SearchQueryParser::splitQueryIntoWords(QString("a x"));
    QStringList ex3 = QStringList() << "a"
                                    << "x";
    qDebug() << rv3 << ex3;
    EXPECT_EQ(rv3, ex3);

    QStringList rv4 = SearchQueryParser::splitQueryIntoWords(
            QString("a crate:x title:\"S p A C e\" ~key:2m"));
    QStringList ex4 = QStringList() << "a"
                                    << "crate:x"
                                    << "title:\"S p A C e\""
                                    << "~key:2m";
    qDebug() << rv4 << ex4;
    EXPECT_EQ(rv4, ex4);
}

TEST_F(SearchQueryParserTest, QueryIsLessSpecific) {
    // Generate a file name for the temporary file
    EXPECT_TRUE(SearchQueryParser::queryIsLessSpecific(
            QStringLiteral("searchme"),
            QStringLiteral("searchm")));

    EXPECT_TRUE(SearchQueryParser::queryIsLessSpecific(
            QStringLiteral("A B C"),
            QStringLiteral("A C")));

    EXPECT_FALSE(SearchQueryParser::queryIsLessSpecific(
            QStringLiteral("A B C"),
            QStringLiteral("A D C")));

    EXPECT_TRUE(SearchQueryParser::queryIsLessSpecific(
            QStringLiteral("A D C"),
            QStringLiteral("A D C ")));

    EXPECT_TRUE(SearchQueryParser::queryIsLessSpecific(
            QStringLiteral("A D  C "),
            QStringLiteral("A D C")));

    EXPECT_FALSE(SearchQueryParser::queryIsLessSpecific(
            QStringLiteral("A B  C"),
            QStringLiteral("A D C")));

    EXPECT_TRUE(SearchQueryParser::queryIsLessSpecific(
            QStringLiteral("A D C"),
            QStringLiteral("A D C ")));

    EXPECT_TRUE(SearchQueryParser::queryIsLessSpecific(
            QStringLiteral("A D  C "),
            QStringLiteral("A D C")));

    EXPECT_FALSE(SearchQueryParser::queryIsLessSpecific(
            QStringLiteral("A B  C"),
            QStringLiteral("A D C")));

    EXPECT_TRUE(SearchQueryParser::queryIsLessSpecific(
            QStringLiteral("Abba1 Abba2 Abb"),
            QStringLiteral("Abba1 Abba Abb")));

    EXPECT_FALSE(SearchQueryParser::queryIsLessSpecific(
            QStringLiteral("Abba1 Abba2 Abb"),
            QStringLiteral("Abba1 Aba Abb")));

    EXPECT_TRUE(SearchQueryParser::queryIsLessSpecific(
            QStringLiteral("Abba1"),
            QLatin1String("")));

    EXPECT_TRUE(SearchQueryParser::queryIsLessSpecific(
            QStringLiteral("Abba1"),
            QStringLiteral("bba")));

    EXPECT_TRUE(SearchQueryParser::queryIsLessSpecific(
            QStringLiteral("crate:abc"),
            QStringLiteral("crate:ab")));

    EXPECT_FALSE(SearchQueryParser::queryIsLessSpecific(
            QStringLiteral("crate:\"a b c\""),
            QStringLiteral("crate:\"a c\"")));

    EXPECT_FALSE(SearchQueryParser::queryIsLessSpecific(
            QStringLiteral("-crate:\"a b c\""),
            QStringLiteral("crate:\"a b c\"")));

    EXPECT_FALSE(SearchQueryParser::queryIsLessSpecific(
            QStringLiteral("-crate:\"a b c\""),
            QStringLiteral("crate:\"a b c\"")));
}

TEST_F(SearchQueryParserTest, EmptyOrOperator) {
    auto pQuery = m_parser.parseQuery("|", QString());

    // An empty OR query matches no tracks.
    TrackPointer pTrack = Track::newTemporary();
    EXPECT_FALSE(pQuery->match(pTrack));
}

TEST_F(SearchQueryParserTest, EmptySpelledOutOrOperator) {
    auto pQuery = m_parser.parseQuery("OR", QString());

    // An empty OR query matches no tracks.
    TrackPointer pTrack = Track::newTemporary();
    EXPECT_FALSE(pQuery->match(pTrack));
}

TEST_F(SearchQueryParserTest, PrefixedSpelledOutOrOperator) {
    m_parser.setSearchColumns({"title"});

    // 'OR' needs to have a boundary on the left to be parsed as an operator
    auto pQuery = m_parser.parseQuery("aOR", QString());

    TrackPointer pTrackA = newTestTrack();
    pTrackA->setTitle("aOR");
    EXPECT_TRUE(pQuery->match(pTrackA));

    TrackPointer pTrackB = newTestTrack();
    pTrackB->setTitle("a");
    EXPECT_FALSE(pQuery->match(pTrackB));
}

TEST_F(SearchQueryParserTest, SuffixedSpelledOutOrOperator) {
    m_parser.setSearchColumns({"title"});

    // 'OR' needs to have a boundary on the right to be parsed as an operator
    auto pQuery = m_parser.parseQuery("ORa", QString());

    TrackPointer pTrackA = newTestTrack();
    pTrackA->setTitle("ORa");
    EXPECT_TRUE(pQuery->match(pTrackA));

    TrackPointer pTrackB = newTestTrack();
    pTrackB->setTitle("a");
    EXPECT_FALSE(pQuery->match(pTrackB));
}

TEST_F(SearchQueryParserTest, LowercaseOr) {
    m_parser.setSearchColumns({"title"});

    // Lowercase 'or' is not parsed as an operator and treated literally instead
    auto pQuery = m_parser.parseQuery("or", QString());

    TrackPointer pTrackA = newTestTrack();
    pTrackA->setTitle("or");
    EXPECT_TRUE(pQuery->match(pTrackA));

    TrackPointer pTrackB = newTestTrack();
    pTrackB->setTitle("and");
    EXPECT_FALSE(pQuery->match(pTrackB));

    TrackPointer pTrackC = newTestTrack();
    pTrackC->setTitle("OR");
    EXPECT_TRUE(pQuery->match(pTrackC));
}

TEST_F(SearchQueryParserTest, QuotedOr) {
    m_parser.setSearchColumns({"title"});

    // Quoted uppercase 'OR' is treated literally too.
    auto pQuery = m_parser.parseQuery("\"OR\"", QString());

    TrackPointer pTrackA = newTestTrack();
    pTrackA->setTitle("or");
    EXPECT_TRUE(pQuery->match(pTrackA));

    TrackPointer pTrackB = newTestTrack();
    pTrackB->setTitle("and");
    EXPECT_FALSE(pQuery->match(pTrackB));

    TrackPointer pTrackC = newTestTrack();
    pTrackC->setTitle("OR");
    EXPECT_TRUE(pQuery->match(pTrackC));
}

TEST_F(SearchQueryParserTest, DurationSearchWithOrOperator) {
    // Query is intentionally "misformatted" to ensure whitespace-invariance
    auto pQuery = m_parser.parseQuery("duration:<39|duration:>=2:00", QString());

    TrackPointer pTrackA = newTestTrack();
    pTrackA->setDuration(39);
    EXPECT_FALSE(pQuery->match(pTrackA));

    TrackPointer pTrackB = newTestTrack();
    pTrackB->setDuration(38);
    EXPECT_TRUE(pQuery->match(pTrackB));

    TrackPointer pTrackC = newTestTrack();
    pTrackC->setDuration(120);
    EXPECT_TRUE(pQuery->match(pTrackC));

    TrackPointer pTrackD = newTestTrack();
    pTrackD->setDuration(119);
    EXPECT_FALSE(pQuery->match(pTrackD));
}

TEST_F(SearchQueryParserTest, MultiWayOrOperator) {
    m_parser.setSearchColumns({"title", "album", "comment"});

    auto pQuery = m_parser.parseQuery("house|  funk | big room", QString());

    TrackPointer pTrackA = newTestTrack();
    pTrackA->setComment("tech house");
    EXPECT_TRUE(pQuery->match(pTrackA));

    TrackPointer pTrackB = newTestTrack();
    pTrackB->setTitle("The Funk, the Whole Funk, and Nothing but the Funk");
    EXPECT_TRUE(pQuery->match(pTrackB));

    TrackPointer pTrackC = newTestTrack();
    pTrackC->setAlbum("Big room anthems vol. 1");
    EXPECT_TRUE(pQuery->match(pTrackC));

    TrackPointer pTrackD = newTestTrack();
    pTrackD->setAlbum("homework");
    EXPECT_FALSE(pQuery->match(pTrackD));

    TrackPointer pTrackE = newTestTrack();
    pTrackE->setAlbum("housework");
    EXPECT_TRUE(pQuery->match(pTrackE));

    TrackPointer pTrackF = newTestTrack();
    pTrackF->setAlbum("small room");
    EXPECT_FALSE(pQuery->match(pTrackF));

    TrackPointer pTrackG = newTestTrack();
    pTrackG->setAlbum("big   room");
    EXPECT_TRUE(pQuery->match(pTrackG));

    TrackPointer pTrackH = newTestTrack();
    pTrackH->setTitle("big");
    EXPECT_FALSE(pQuery->match(pTrackH));

    TrackPointer pTrackI = newTestTrack();
    pTrackI->setTitle("big");
    pTrackI->setComment("Room");
    EXPECT_TRUE(pQuery->match(pTrackI));
}

TEST_F(SearchQueryParserTest, QuotedOrOperator) {
    m_parser.setSearchColumns({"title", "comment"});

    auto pQuery = m_parser.parseQuery("title:\"a | contrived|example\" house | techno", QString());

    TrackPointer pTrackA = newTestTrack();
    pTrackA->setTitle("a");
    EXPECT_FALSE(pQuery->match(pTrackA));

    TrackPointer pTrackB = newTestTrack();
    pTrackB->setTitle("a  contrived example");
    EXPECT_FALSE(pQuery->match(pTrackB));

    TrackPointer pTrackC = newTestTrack();
    pTrackC->setTitle("a | contrived|example");
    EXPECT_FALSE(pQuery->match(pTrackC));

    TrackPointer pTrackD = newTestTrack();
    pTrackD->setTitle("a | contrived|example");
    pTrackD->setComment("house");
    EXPECT_TRUE(pQuery->match(pTrackD));

    TrackPointer pTrackE = newTestTrack();
    pTrackE->setTitle("house");
    EXPECT_FALSE(pQuery->match(pTrackE));

    TrackPointer pTrackF = newTestTrack();
    pTrackF->setTitle("techno");
    EXPECT_TRUE(pQuery->match(pTrackF));

    TrackPointer pTrackG = newTestTrack();
    pTrackG->setTitle("a contrived|example");
    pTrackG->setComment("house");
    EXPECT_FALSE(pQuery->match(pTrackG));

    TrackPointer pTrackH = newTestTrack();
    pTrackH->setTitle("a  | contrived|example");
    pTrackH->setComment("house");
    EXPECT_FALSE(pQuery->match(pTrackH));

    TrackPointer pTrackI = newTestTrack();
    pTrackI->setTitle("a | contrived|example and more");
    pTrackI->setComment("house");
    EXPECT_TRUE(pQuery->match(pTrackI));
}

// AI-generated (Claude Code). Start of AI-generated text.
TEST_F(SearchQueryParserTest, SearchPrefixForColumn) {
    EXPECT_EQ(QStringLiteral("artist:"), SearchQueryParser::searchPrefixForColumn("artist"));
    EXPECT_EQ(QStringLiteral("album_artist:"),
            SearchQueryParser::searchPrefixForColumn("album_artist"));
    EXPECT_EQ(QStringLiteral("bpm:"), SearchQueryParser::searchPrefixForColumn("bpm"));
    EXPECT_EQ(QString(), SearchQueryParser::searchPrefixForColumn("nonsense"));
    EXPECT_EQ(QString(), SearchQueryParser::searchPrefixForColumn(QString()));
}

TEST_F(SearchQueryParserTest, KnownPrefixNamesAreParserFilters) {
    // Every known name must make the parser build a filter, so the list cannot
    // drift from the parser. The parser registers "type" and "date_added" but
    // has no SQL column for them, so they build no filter: skipped.
    m_parser.setSearchColumns({"artist", "album"});
    for (const QString& name : SearchQueryParser::knownSearchPrefixNames()) {
        if (name == "type" || name == "date_added") {
            continue;
        }
        const QString argument = name.contains("ad") ? QStringLiteral("2024-01-01")
                                                      : QStringLiteral("1");
        const QString sql = m_parser.parseQuery(name + ":" + argument, QString())->toSql();
        EXPECT_FALSE(sql.isEmpty()) << qPrintable(name);
    }
}

TEST_F(SearchQueryParserTest, SearchColumnsAreKnownPrefixNames) {
    const QStringList known = SearchQueryParser::knownSearchPrefixNames();
    for (const QString& column : SearchQueryParser::searchableColumns()) {
        EXPECT_TRUE(known.contains(column)) << qPrintable(column);
    }
}

TEST_F(SearchQueryParserTest, ApplySearchPrefix) {
    // Empty text: the prefix alone.
    EXPECT_EQ(QStringLiteral("artist:"),
            SearchQueryParser::applySearchPrefix(QString(), "artist:"));
    // One word: the prefix goes before it.
    EXPECT_EQ(QStringLiteral("artist:foo"),
            SearchQueryParser::applySearchPrefix("foo", "artist:"));
    // Leading spaces go away.
    EXPECT_EQ(QStringLiteral("artist:foo"),
            SearchQueryParser::applySearchPrefix("  foo", "artist:"));
    // More than one word: the prefix is for the whole text.
    EXPECT_EQ(QStringLiteral("artist:\"foo bar\""),
            SearchQueryParser::applySearchPrefix("foo bar", "artist:"));
    // A prefix that the text has is replaced, long or short form.
    EXPECT_EQ(QStringLiteral("genre:foo"),
            SearchQueryParser::applySearchPrefix("artist:foo", "genre:"));
    EXPECT_EQ(QStringLiteral("genre:foo"),
            SearchQueryParser::applySearchPrefix("a:foo", "genre:"));
    EXPECT_EQ(QStringLiteral("genre:\"foo bar\""),
            SearchQueryParser::applySearchPrefix("artist:\"foo bar\"", "genre:"));
    // Choosing the same column again changes nothing.
    EXPECT_EQ(QStringLiteral("artist:foo"),
            SearchQueryParser::applySearchPrefix("artist:foo", "artist:"));
    // The negation stays.
    EXPECT_EQ(QStringLiteral("-genre:foo"),
            SearchQueryParser::applySearchPrefix("-artist:foo", "genre:"));
    EXPECT_EQ(QStringLiteral("-artist:foo"),
            SearchQueryParser::applySearchPrefix("-foo", "artist:"));
    // Text with other operators gets the prefix only before the first word.
    EXPECT_EQ(QStringLiteral("artist:foo bpm:120"),
            SearchQueryParser::applySearchPrefix("foo bpm:120", "artist:"));
    // An unknown word before a colon is not a prefix.
    EXPECT_EQ(QStringLiteral("artist:foo:bar"),
            SearchQueryParser::applySearchPrefix("foo:bar", "artist:"));
    // Operators keep their meaning: no quotes, the prefix goes before the
    // first term only.
    EXPECT_EQ(QStringLiteral("artist:foo OR bar"),
            SearchQueryParser::applySearchPrefix("foo OR bar", "artist:"));
    EXPECT_EQ(QStringLiteral("artist:foo | bar"),
            SearchQueryParser::applySearchPrefix("foo | bar", "artist:"));
    EXPECT_EQ(QStringLiteral("artist:foo -bar"),
            SearchQueryParser::applySearchPrefix("foo -bar", "artist:"));
    // A word that only contains the letters "or" is not the operator.
    EXPECT_EQ(QStringLiteral("artist:\"foo order\""),
            SearchQueryParser::applySearchPrefix("foo order", "artist:"));
    // A query with the fuzzy sign stays as it is.
    EXPECT_EQ(QStringLiteral("~bpm:120"),
            SearchQueryParser::applySearchPrefix("~bpm:120", "genre:"));
    // An empty prefix changes nothing.
    EXPECT_EQ(QStringLiteral("foo"), SearchQueryParser::applySearchPrefix("foo", QString()));
}

TEST_F(SearchQueryParserTest, SearchPrefixRoundTripWithParser) {
    // Every prefix that the column menu inserts must make the parser build a
    // filter on that column, not a plain text search.
    m_parser.setSearchColumns({"artist", "album"});
    const QHash<QString, QString> expectedSql = {
            {"artist", "artist"},
            {"title", "title"},
            {"album", "album"},
            {"album_artist", "album_artist"},
            {"genre", "genre"},
            {"composer", "composer"},
            {"grouping", "grouping"},
            {"comment", "comment"},
            {"label", "label"},
            {"year", "year"},
            {"key", "key"},
            {"bpm", "bpm"},
            {"rating", "rating"},
            {"bitrate", "bitrate"},
            {"track", "tracknumber"},
            {"played", "timesplayed"},
            {"added", "datetime_added"},
            {"duration", "duration"},
            {"location", "location"},
            {"directory", "directory"},
            {"crate", "crate"},
            {"tag", "track_tags"},
    };
    for (const QString& column : SearchQueryParser::searchableColumns()) {
        ASSERT_TRUE(expectedSql.contains(column)) << qPrintable(column);
        // "added" takes a date, the other filters take "1".
        const QString argument = column == "added" ? QStringLiteral("2024-01-01")
                                                    : QStringLiteral("1");
        const QString text = SearchQueryParser::applySearchPrefix(
                argument, SearchQueryParser::searchPrefixForColumn(column));
        auto pQuery = m_parser.parseQuery(text, QString());
        ASSERT_TRUE(pQuery != nullptr);
        const QString sql = pQuery->toSql();
        EXPECT_TRUE(sql.contains(expectedSql.value(column)))
                << qPrintable(text) << " -> " << qPrintable(sql);
        // The filter is not the plain search on the default columns.
        const QString plainSql = m_parser.parseQuery(argument, QString())->toSql();
        EXPECT_NE(plainSql, sql) << qPrintable(text);
    }
    // The text that the function returns for a replaced prefix parses too.
    const QString replaced = SearchQueryParser::applySearchPrefix("artist:foo", "genre:");
    auto pQuery = m_parser.parseQuery(replaced, QString());
    EXPECT_STREQ("genre IS NOT NULL AND genre LIKE '%foo%'", qPrintable(pQuery->toSql()));
    // A quoted phrase stays one term.
    pQuery = m_parser.parseQuery(
            SearchQueryParser::applySearchPrefix("foo bar", "comment:"), QString());
    EXPECT_STREQ("comment IS NOT NULL AND comment LIKE '%foo bar%'", qPrintable(pQuery->toSql()));
}
// End of AI-generated text.

// AI-generated (Claude Code). Start of AI-generated text.
// Mix Two: the tag filters "tag:" (any level) and "tag1:" .. "tag4:", and
// plain search text that matches tag names.
namespace {

/// Text for gtest messages: QString prints as bytes otherwise.
std::string tagTestText(const QString& text) {
    return text.toStdString();
}

std::string tagTestText(const QStringList& texts) {
    const QString joined = QStringLiteral("[") + texts.join(QStringLiteral(", ")) +
            QStringLiteral("]");
    return joined.toStdString();
}

} // namespace

class SearchQueryParserTagTest : public SearchQueryParserTest {
  protected:
    void SetUp() override {
        m_tagDao.initialize(internalCollection()->database());
        const QList<TagLevel> levels = m_tagDao.levels();
        ASSERT_EQ(4, levels.size());
        m_locations[0] = getTestFile(QStringLiteral("-jpg.mp3"));
        m_locations[1] = getTestFile(QStringLiteral("-png.mp3"));
        m_locations[2] = getTestFile(QStringLiteral("-vbr.mp3"));
        m_trackA = addTrackToCollection(m_locations[0]);
        m_trackB = addTrackToCollection(m_locations[1]);
        m_trackC = addTrackToCollection(m_locations[2]);
        ASSERT_TRUE(m_trackA.isValid() && m_trackB.isValid() && m_trackC.isValid());
        // A: Genre "Vocal House", Situation "Peak". B: Genre "House",
        // Components "Vocal". C: no tag.
        tag(levels[0].id, "Vocal House", m_trackA);
        tag(levels[2].id, "Peak", m_trackA);
        tag(levels[0].id, "House", m_trackB);
        tag(levels[1].id, "Vocal", m_trackB);
    }

    void tag(int levelId, const QString& name, TrackId trackId) {
        const int tagId = m_tagDao.createTag(levelId, name);
        ASSERT_GE(tagId, 0);
        ASSERT_TRUE(m_tagDao.setTrackTag({trackId}, tagId, true));
    }

    TrackPointer dummy(TrackId trackId) const {
        const int index = trackId == m_trackA ? 0 : (trackId == m_trackB ? 1 : 2);
        return Track::newDummy(m_locations[index], trackId);
    }

    /// Which of A, B, C the query matches, by match() and by its SQL on the
    /// library table ("ABC", "A", ...). Both must agree.
    QString matches(const QString& text) const {
        auto pQuery = m_parser.parseQuery(text, QString());
        QString byMatch;
        const std::vector<std::pair<QChar, TrackId>> tracks = {
                {'A', m_trackA}, {'B', m_trackB}, {'C', m_trackC}};
        for (const auto& [letter, trackId] : tracks) {
            if (pQuery->match(dummy(trackId))) {
                byMatch.append(letter);
            }
        }
        QString bySql;
        QSqlQuery query(internalCollection()->database());
        const QString sql = QStringLiteral("SELECT id FROM library WHERE ") + pQuery->toSql();
        if (pQuery->toSql().isEmpty() || !query.exec(sql)) {
            return byMatch + QStringLiteral(" / sql failed: ") + sql;
        }
        while (query.next()) {
            const TrackId id(query.value(0));
            for (const auto& [letter, trackId] : tracks) {
                if (id == trackId) {
                    bySql.append(letter);
                }
            }
        }
        std::sort(bySql.begin(), bySql.end());
        if (byMatch != bySql) {
            return byMatch + QStringLiteral(" / sql: ") + bySql;
        }
        return byMatch;
    }

    TagDao m_tagDao;
    TrackId m_trackA;
    TrackId m_trackB;
    TrackId m_trackC;
    QString m_locations[3];
};

TEST_F(SearchQueryParserTagTest, TagFilterSearchesEveryLevel) {
    EXPECT_EQ(tagTestText(QStringLiteral("AB")), tagTestText(matches("tag:hous")));
    EXPECT_EQ(tagTestText(QStringLiteral("AB")), tagTestText(matches("tag:vocal")));
    EXPECT_EQ(tagTestText(QStringLiteral("A")), tagTestText(matches("tag:peak")));
    EXPECT_EQ(tagTestText(QStringLiteral("A")), tagTestText(matches("tag:\"vocal house\"")));
}

TEST_F(SearchQueryParserTagTest, LevelFiltersSearchOneLevel) {
    EXPECT_EQ(tagTestText(QStringLiteral("A")), tagTestText(matches("tag1:vocal")));
    EXPECT_EQ(tagTestText(QStringLiteral("B")), tagTestText(matches("tag2:vocal")));
    EXPECT_EQ(tagTestText(QStringLiteral("A")), tagTestText(matches("tag3:peak")));
    EXPECT_EQ(tagTestText(QStringLiteral("")), tagTestText(matches("tag4:peak")));
}

TEST_F(SearchQueryParserTagTest, EqualsSignMatchesTheWholeName) {
    EXPECT_EQ(tagTestText(QStringLiteral("B")), tagTestText(matches("tag:=house")));
    EXPECT_EQ(tagTestText(QStringLiteral("A")), tagTestText(matches("tag1:=\"Vocal House\"")));
}

TEST_F(SearchQueryParserTagTest, EmptyArgumentFindsTracksWithoutTags) {
    EXPECT_EQ(tagTestText(QStringLiteral("C")), tagTestText(matches("tag:\"\"")));
    EXPECT_EQ(tagTestText(QStringLiteral("AC")), tagTestText(matches("tag2:\"\"")));
    EXPECT_EQ(tagTestText(QStringLiteral("BC")), tagTestText(matches("tag3:\"\"")));
}

TEST_F(SearchQueryParserTagTest, NegatedTagFilter) {
    EXPECT_EQ(tagTestText(QStringLiteral("BC")), tagTestText(matches("-tag:peak")));
    EXPECT_EQ(tagTestText(QStringLiteral("C")), tagTestText(matches("-tag:house")));
}

TEST_F(SearchQueryParserTagTest, PlainTextMatchesTagNamesWhenTheColumnsHaveTag) {
    // Without "tag" in the search columns, a tag name is not searched.
    m_parser.setSearchColumns({"artist"});
    EXPECT_EQ(tagTestText(QStringLiteral("")), tagTestText(matches("peak")));
    // With it, plain text matches tag names of every level.
    m_parser.setSearchColumns({"tag", "artist"});
    EXPECT_EQ(tagTestText(QStringLiteral("A")), tagTestText(matches("peak")));
    EXPECT_EQ(tagTestText(QStringLiteral("AB")), tagTestText(matches("vocal")));
    EXPECT_EQ(tagTestText(QStringLiteral("BC")), tagTestText(matches("-peak")));
}

TEST_F(SearchQueryParserTest, TagPrefixesAreKnown) {
    const QStringList known = SearchQueryParser::knownSearchPrefixNames();
    for (const QString& name : {"tag", "tag1", "tag2", "tag3", "tag4"}) {
        EXPECT_TRUE(known.contains(name)) << qPrintable(name);
    }
    EXPECT_TRUE(SearchQueryParser::searchableColumns().contains("tag"));
    EXPECT_EQ(tagTestText(QStringLiteral("tag:")), tagTestText(SearchQueryParser::searchPrefixForColumn("tag")));
    // "tag5" is no filter: it is plain search text.
    EXPECT_FALSE(known.contains("tag5"));
}
// End of AI-generated text.
