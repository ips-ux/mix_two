// AI-generated (Claude Code). Start of AI-generated text.

#include <gtest/gtest.h>

#include <QByteArray>
#include <QFile>
#include <QtEndian>
#include <algorithm>
#include <array>
#include <cstdio>

#include "library/rekordbox/legacyextpdb.h"
#include "library/rekordbox/legacylibrary.h"

namespace {
using namespace mixxx::rekordbox;

constexpr int kPage = 4096;

// The public empty export of rekordcrate (https://github.com/Holzhaus/rekordcrate),
// test data under the Mozilla Public License 2.0 (https://mozilla.org/MPL/2.0/);
// the file is embedded unchanged:
// data/complete_export/empty/PIONEER/rekordbox/exportExt.pdb, 73 728 bytes,
// SHA-256 ee544279e5bb3cc28bf2afb8940b78be2a5b1e9eae05ed063b59bec88a9ecb9f,
// as qCompress() bytes in base64. It holds rekordbox's default My Tag set
// (4 categories, 24 tags) and no tagged track. The owner's stick E: has a
// file that is the same except the tag IDs, the sequence numbers and one
// word of the table-7 row.
const char* const kRekordboxEmptySample =
        "AAEgAHja7Z1NbNtkGIBtf0mbJmvTris7MBSzpRsd5UdiBzQBKl35EaJTpXYIaTs0JFZjNbGj/AiNy1JpSOPEQAiNw1AFQggu"
        "XDlMMCEOHBCHCqEdx2W9TGigIU1ok/FX26m/jPTAKdWeR3qaJn5fx1/efFXtN3Y0zWdU04b8mwnfpO+Ato3hq8dM+IpQI4xN"
        "hsrH9vkO+qbC2LQWrHsojNnjmwmVuSO+w6Eyb9w3G2zS1jr2+o6FAgAAAAAAAMD/R+/a1w8pyR9ezsvdFMHjnucJabDYy93x"
        "EBEREREREbHf5EgHAAAAAAAAwIOLiH22v1f/X9D/R0RERERERKT/DwAAAAAAAAB9TTJ2Lb9e/f8k/X9ERERERERE+v8AAAAA"
        "AAAA0NcMhtcASO3Q/4++04/+PyIiIiIiIuLu7P+nwv3/fVpwHoDkQFvkU+mLyQPh/faA1ut7A3WRmxx+xXLqlthe1h4w7/t+"
        "wR+czTV5K3JH979YtEvmq26rEUtqD8woOdJ33v90IsqZs6za/TnLSo7c/vPla/eCnMPZJatYdtx4fFuJl0se+qz8fRD/2PjJ"
        "ljlnN4qxDJmzruTI6yRe++p8Nch54pGXKlaxWXe7N83Pu6rkyXMo1pNfvBeNZ7bQaJjzrYZdjG/fdSVHvuzH7vz9bpCTzyzV"
        "CzV12+KHbLZfg6AuR/efcKs117GcZiP+HGYnJ6r38RujfwbPMTm8eNZplpVxzCjx8s63H2XSUfwbbrFQUeKXlXjpk5OHjkRj"
        "mLUKTXUMbSVeLpvbNI5HNVlsvWXK16qrJkqOrMm9zLOPR6/tglUvthoN23Xi476q5Mh6rJqvfR6NY8EuxN8qshZKvKxF/uDp"
        "T6JxzBXqq121MOLx8pjZ739tbETrP1WrWXV1jhjx2kVjD2o3NbFoN1uFpjIEWQsjft1OyfPT536Jxj1fsB3z5Yrr1pU5YnRf"
        "6/PcrQ+vBznTDy9aRdcpdWdt1UXJk3dOt59pRHPrdbflrChzcV2J3/KF38I5PzUx70/5k/ZKuanOESVH1vFyei0f5BwZm3fr"
        "ju2siFhNlHhZww82Ut9F75XZll0pma3uOSLiObKOX3/zx0q0XQtWYdVcsqtdf7+UHFnLy+6I1pm7W89Tct9W3l8zovu6qolO"
        "PZ969JTTtJsVq2SecCutqhMb03Ln9zBeq3z561Snpmf9jGrVn8SCg9UAAAAADzhnkvnkrcSVxIXEm4l84ra4Ii6IJZEXXtbL"
        "3jZ+NC4aZ4xp467+s35JL+vH9LvaT9olv7X/dNDL9+Q6hsL/O9M79P+HOP8fERERERERkfP/AQAAAAAAAKCvyWjB52j3aL37"
        "/xn6/4iIiIiIiIj0/wEAAAAAAACgrxnWgmtijezQ/x+m/4+IiIiIiIhI/x8AAAAAAAAA+pqsFny/1ajWu/+fDZfT/0dERERE"
        "RETcnf3/0XD/fzy2/6+bWv7j7HPbxwMG/zt37Z/NpDh4KD95WEg4mAIAAAAAAADQZ+jh3v2Yb8p37w79/zHO/0dERERERETc"
        "tf3/fwGufvE5";

QByteArray rekordboxSample() {
    return qUncompress(QByteArray::fromBase64(QByteArray(kRekordboxEmptySample)));
}

quint32 u32At(const QByteArray& bytes, qsizetype offset) {
    return qFromLittleEndian<quint32>(bytes.constData() + offset);
}

/// The default My Tag set of the public sample, in the order of the file.
QList<LegacyTag> rekordboxDefaultTags() {
    struct Default {
        quint32 id;
        quint32 category;
        quint32 position;
        const char* name;
    };
    const Default rows[] = {
            {1u, 0, 0, "Genre"},
            {2179428034u, 1, 0, "Acid House"},
            {362712954u, 1, 1, "Deep House"},
            {4258818180u, 1, 2, "Techno"},
            {3211305494u, 1, 3, "Nu Disco"},
            {1837410776u, 1, 4, "Electro House"},
            {2309293472u, 1, 5, "Bass Music"},
            {2247489588u, 1, 6, "Trap"},
            {2u, 0, 1, "Components"},
            {4044416570u, 2, 0, "Synth"},
            {168531128u, 2, 1, "Vocal"},
            {656614702u, 2, 2, "Beat"},
            {973268804u, 2, 3, "Sub Bass"},
            {725093373u, 2, 4, "Percussion"},
            {2739544171u, 2, 5, "Piano"},
            {2572886564u, 2, 6, "Dark"},
            {3537040097u, 2, 7, "Upper"},
            {3u, 0, 2, "Situation"},
            {3464440893u, 3, 0, "Main Floor"},
            {3767726207u, 3, 1, "Second Floor"},
            {1932755035u, 3, 2, "Lounge"},
            {2178301443u, 3, 3, "Mid Night"},
            {612436637u, 3, 4, "Morning"},
            {3188249233u, 3, 5, "Build up"},
            {1743695786u, 3, 6, "Peak Time"},
            {946077u, 3, 7, "Build down"},
            {4u, 0, 3, "Untitled Column"},
            {701802348u, 4, 0, "My Comment"},
    };
    QList<LegacyTag> tags;
    for (const auto& row : rows) {
        tags.append(LegacyTag{row.id, row.category, row.position, QString::fromLatin1(row.name)});
    }
    return tags;
}

void expectSameTags(const QList<LegacyTag>& expected, const QList<LegacyTag>& actual) {
    ASSERT_EQ(expected.size(), actual.size());
    for (int i = 0; i < expected.size(); ++i) {
        SCOPED_TRACE(i);
        EXPECT_EQ(expected[i].id, actual[i].id);
        EXPECT_EQ(expected[i].categoryId, actual[i].categoryId);
        EXPECT_EQ(expected[i].position, actual[i].position);
        EXPECT_EQ(expected[i].name.toStdString(), actual[i].name.toStdString());
    }
}

/// The directory entry (type, empty candidate, first, last) of a table.
std::array<quint32, 4> tableOf(const QByteArray& bytes, quint32 type) {
    const quint32 count = u32At(bytes, 8);
    for (quint32 i = 0; i < count; ++i) {
        const auto at = 28 + 16 * i;
        if (u32At(bytes, at) == type) {
            return {type, u32At(bytes, at + 4), u32At(bytes, at + 8), u32At(bytes, at + 12)};
        }
    }
    ADD_FAILURE() << "no table " << type;
    return {};
}

TEST(LegacyExtPdb, ReadsTheRekordboxSample) {
    const QByteArray sample = rekordboxSample();
    ASSERT_EQ(18 * kPage, sample.size());
    QString error;
    const auto ext = legacyExtTagsFromPdb(sample, &error);
    ASSERT_TRUE(ext) << qPrintable(error);
    expectSameTags(rekordboxDefaultTags(), ext->tags);
    EXPECT_TRUE(ext->tagLinks.isEmpty());
}

TEST(LegacyExtPdb, DefaultTagSetHasTheBytesOfRekordbox) {
    LegacyLibrary library;
    library.tags = rekordboxDefaultTags();
    QString error;
    const QByteArray bytes = legacyExtPdbBytes(library, &error);
    const QByteArray sample = rekordboxSample();
    ASSERT_EQ(sample.size(), bytes.size()) << qPrintable(error);
    // All bytes except the file sequence at 0x14: rekordbox counts its own
    // edits there. It must be above every page sequence.
    int differences = 0;
    for (qsizetype i = 0; i < sample.size(); ++i) {
        if (i >= 0x14 && i < 0x18) {
            continue;
        }
        if (sample[i] != bytes[i] && ++differences <= 10) {
            ADD_FAILURE() << "byte 0x" << std::hex << i << ": 0x" << (sample[i] & 0xff)
                          << " expected, 0x" << (bytes[i] & 0xff) << " written";
        }
    }
    EXPECT_EQ(0, differences);
    quint32 maxSequence = 0;
    for (qsizetype page = 1; page < bytes.size() / kPage; ++page) {
        maxSequence = std::max(maxSequence, u32At(bytes, page * kPage + 16));
    }
    EXPECT_GT(u32At(bytes, 0x14), maxSequence);
}

TEST(LegacyExtPdb, EmptyTagSetHasAllTablesOfRekordbox) {
    QString error;
    const QByteArray bytes = legacyExtPdbBytes(LegacyLibrary{}, &error);
    ASSERT_FALSE(bytes.isEmpty()) << qPrintable(error);
    const QByteArray sample = rekordboxSample();
    EXPECT_EQ(9u, u32At(bytes, 8));
    for (quint32 type = 0; type < 9; ++type) {
        SCOPED_TRACE(type);
        const auto table = tableOf(bytes, type);
        EXPECT_EQ(1 + 2 * type, table[2]);
        if (type != 7) {
            EXPECT_EQ(table[2], table[3]) << "no rows";
        }
    }
    // Table 7 holds one fixed row in every rekordbox file seen.
    const auto table7 = tableOf(bytes, 7);
    ASSERT_NE(table7[2], table7[3]);
    const auto row = table7[3] * kPage + 40;
    EXPECT_EQ(sample.mid(16 * kPage + 40, 0x3c).toHex(' ').toStdString(),
            bytes.mid(row, 0x3c).toHex(' ').toStdString());
    const auto ext = legacyExtTagsFromPdb(bytes, &error);
    ASSERT_TRUE(ext) << qPrintable(error);
    EXPECT_TRUE(ext->tags.isEmpty());
    EXPECT_TRUE(ext->tagLinks.isEmpty());
}

TEST(LegacyExtPdb, RoundTripsTagsAndLinks) {
    LegacyLibrary library;
    const QString farName = QString(230, QChar('x'));
    library.tags = {
            LegacyTag{1, 0, 0, QStringLiteral("Genre")},
            LegacyTag{4020618460u, 1, 0, QStringLiteral("Techno")},
            LegacyTag{7, 1, 1, QStringLiteral("Deep House")},
            LegacyTag{2, 0, 1, QString::fromUtf8("Situ\xc3\xa4tion")},
            LegacyTag{3029741607u, 2, 0, farName},
    };
    library.tagLinks = {{1, 4020618460u}, {2, 7}, {2, 3029741607u}};
    QString error;
    const QByteArray bytes = legacyExtPdbBytes(library, &error);
    ASSERT_FALSE(bytes.isEmpty()) << qPrintable(error);
    const auto ext = legacyExtTagsFromPdb(bytes, &error);
    ASSERT_TRUE(ext) << qPrintable(error);
    expectSameTags(library.tags, ext->tags);
    ASSERT_EQ(3, ext->tagLinks.size());
    for (int i = 0; i < 3; ++i) {
        EXPECT_EQ(library.tagLinks[i].trackId, ext->tagLinks[i].trackId);
        EXPECT_EQ(library.tagLinks[i].tagId, ext->tagLinks[i].tagId);
    }
    // The links are in table 4: four zero bytes, track, tag, the number 3.
    const auto links = tableOf(bytes, 4);
    ASSERT_NE(links[2], links[3]);
    const auto row = links[2] * kPage + kPage + 40; // First data page follows the index.
    EXPECT_EQ(0u, u32At(bytes, row));
    EXPECT_EQ(1u, u32At(bytes, row + 4));
    EXPECT_EQ(4020618460u, u32At(bytes, row + 8));
    EXPECT_EQ(3u, u32At(bytes, row + 12));
    // The far name makes its row subtype 0x0684.
    const auto tags = tableOf(bytes, 3);
    bool farRow = false;
    for (qsizetype at = tags[3] * kPage + 40; at < tags[3] * kPage + kPage - 0x24; at += 4) {
        if (qFromLittleEndian<quint16>(bytes.constData() + at) == 0x0684 &&
                u32At(bytes, at + 0x14) == 3029741607u) {
            farRow = true;
        }
    }
    EXPECT_TRUE(farRow);
}

TEST(LegacyExtPdb, ManyLinksSpanPages) {
    LegacyLibrary library;
    library.tags = {LegacyTag{1, 0, 0, QStringLiteral("Genre")},
            LegacyTag{100, 1, 0, QStringLiteral("House")}};
    for (quint32 track = 1; track <= 2000; ++track) {
        library.tagLinks.append({track, 100});
    }
    QString error;
    const QByteArray bytes = legacyExtPdbBytes(library, &error);
    ASSERT_FALSE(bytes.isEmpty()) << qPrintable(error);
    const auto ext = legacyExtTagsFromPdb(bytes, &error);
    ASSERT_TRUE(ext) << qPrintable(error);
    ASSERT_EQ(2000, ext->tagLinks.size());
    EXPECT_EQ(2000u, ext->tagLinks.last().trackId);
}

TEST(LegacyExtPdb, RejectsTagsItCannotWrite) {
    const auto rejects = [](const LegacyLibrary& library) {
        QString error;
        const QByteArray bytes = legacyExtPdbBytes(library, &error);
        return bytes.isEmpty() && !error.isEmpty();
    };
    const LegacyTag genre{1, 0, 0, QStringLiteral("Genre")};
    LegacyLibrary library;
    library.tags = {genre, LegacyTag{0, 1, 0, QStringLiteral("zero")}};
    EXPECT_TRUE(rejects(library)) << "tag ID 0";
    library.tags = {genre, LegacyTag{1, 1, 0, QStringLiteral("twice")}};
    EXPECT_TRUE(rejects(library)) << "duplicate ID";
    library.tags = {genre, LegacyTag{9, 3, 0, QStringLiteral("orphan")}};
    EXPECT_TRUE(rejects(library)) << "missing category";
    library.tags = {LegacyTag{5, 0, 4, QStringLiteral("fifth")}};
    EXPECT_TRUE(rejects(library)) << "category ID above 4";
    library.tags = {genre, LegacyTag{9, 1, 0, QStringLiteral("House")}};
    library.tagLinks = {{1, 10}};
    EXPECT_TRUE(rejects(library)) << "link to no tag";
}

TEST(LegacyExtPdb, RefusesBytesThatAreNoFile) {
    QString error;
    EXPECT_FALSE(legacyExtTagsFromPdb(QByteArray("abc"), &error));
    EXPECT_FALSE(error.isEmpty());
    error.clear();
    EXPECT_FALSE(legacyExtTagsFromPdb(rekordboxSample().left(8 * kPage), &error));
    EXPECT_FALSE(error.isEmpty());
}

/// Opt-in: MIXTWO_EXT_REFERENCE=<path of a copy of exportExt.pdb> prints its
/// My Tag rows. Never point it at a stick: give a copy.
TEST(LegacyExtPdb, ReferenceFilePrintsTags) {
    const QString path = qEnvironmentVariable("MIXTWO_EXT_REFERENCE");
    if (path.isEmpty()) {
        GTEST_SKIP() << "MIXTWO_EXT_REFERENCE is not set";
    }
    QFile file(path);
    ASSERT_TRUE(file.open(QIODevice::ReadOnly));
    QString error;
    const auto ext = legacyExtTagsFromPdb(file.readAll(), &error);
    ASSERT_TRUE(ext) << qPrintable(error);
    for (const auto& tag : ext->tags) {
        std::printf("tag id %u category %u position %u name %s\n",
                tag.id,
                tag.categoryId,
                tag.position,
                qPrintable(tag.name));
    }
    std::printf("links %d\n", static_cast<int>(ext->tagLinks.size()));
}

} // namespace

// End of AI-generated text.
