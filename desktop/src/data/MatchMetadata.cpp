#include "data/MatchMetadata.h"
#include "data/EvwParsers.h"
#include "ui/UiFormatters.h"

#include <QRegularExpression>
#include <algorithm>
#include <cmath>

namespace evw {
namespace {

int boundedLevenshtein(QStringView a, QStringView b, int maxDist) {
    const int n = static_cast<int>(a.size());
    const int m = static_cast<int>(b.size());
    if (std::abs(n - m) > maxDist) return maxDist + 1;
    if (n == 0) return m;
    if (m == 0) return n;
    QVector<int> prev(m + 1), cur(m + 1);
    for (int j = 0; j <= m; ++j) prev[j] = j;
    for (int i = 1; i <= n; ++i) {
        cur[0] = i;
        int rowMin = cur[0];
        for (int j = 1; j <= m; ++j) {
            const int cost = (a[i - 1] == b[j - 1]) ? 0 : 1;
            cur[j] = std::min({prev[j] + 1, cur[j - 1] + 1, prev[j - 1] + cost});
            rowMin = std::min(rowMin, cur[j]);
        }
        if (rowMin > maxDist) return maxDist + 1;
        prev.swap(cur);
    }
    return prev[m];
}

QString foldToAsciiLower(const QString& raw) {
    QString stripped = raw;
    static const QRegularExpression nickRe(
        QStringLiteral(R"((?:["\x{201C}\x{201D}\x{00AB}][^"\x{201C}\x{201D}\x{00BB}]{1,40}["\x{201C}\x{201D}\x{00BB}]|\([^)]{1,40}\)|(?<=\s|^)'[^']{2,32}'(?=\s|$)))"));
    stripped.remove(nickRe);

    QString pre;
    pre.reserve(stripped.size() + 4);
    for (const QChar ch : stripped) {
        switch (ch.unicode()) {
        case 0x0141: case 0x0142: pre.append(QLatin1Char('l')); break;
        case 0x00D8: case 0x00F8: pre.append(QLatin1Char('o')); break;
        case 0x0110: case 0x0111: pre.append(QLatin1Char('d')); break;
        case 0x0131: case 0x0130: pre.append(QLatin1Char('i')); break;
        case 0x00DF: pre.append(QLatin1String("ss")); break;
        case 0x00C6: case 0x00E6: pre.append(QLatin1String("ae")); break;
        case 0x0152: case 0x0153: pre.append(QLatin1String("oe")); break;
        default: pre.append(ch); break;
        }
    }

    const QString nfd = pre.normalized(QString::NormalizationForm_D);
    QString out;
    out.reserve(nfd.size());
    bool lastSpace = true;
    for (const QChar ch : nfd) {
        if (ch.category() == QChar::Mark_NonSpacing || ch.category() == QChar::Mark_SpacingCombining) {
            continue;
        }
        const QChar low = ch.toLower();
        const ushort u = low.unicode();
        if ((u >= 'a' && u <= 'z') || (u >= '0' && u <= '9')) {
            out.append(low);
            lastSpace = false;
        } else if (!lastSpace) {
            out.append(QLatin1Char(' '));
            lastSpace = true;
        }
    }
    if (out.endsWith(QLatin1Char(' '))) out.chop(1);
    return out;
}

bool tokenMatchesFuzzy(QStringView a, QStringView b, bool isFirstName) {
    if (a == b) return true;
    const int minLen = static_cast<int>(std::min(a.size(), b.size()));
    if (minLen < 2) return false;
    if (isFirstName) {
        if (minLen >= 3 && (a.startsWith(b.left(3)) || b.startsWith(a.left(3)))) {
            if (boundedLevenshtein(a, b, 3) <= 3) return true;
        }
        const int maxD = (minLen >= 5) ? 2 : 1;
        return boundedLevenshtein(a, b, maxD) <= maxD;
    }
    if (minLen >= 5) {
        return boundedLevenshtein(a, b, 1) <= 1 ||
               (minLen >= 7 && boundedLevenshtein(a, b, 2) <= 2 && a.left(3) == b.left(3));
    }
    return a == b;
}

bool eventsRepresentSameCard(const QString& titleA, const QString& titleB) {
    bool isEvwA = false, isEvwB = false;
    int numA = 0, numB = 0;
    const bool okA = parseEventTitleOrSlug(titleA, isEvwA, numA);
    const bool okB = parseEventTitleOrSlug(titleB, isEvwB, numB);
    if (okA && okB) {
        return isEvwA == isEvwB && numA == numB;
    }
    const QString na = foldToAsciiLower(titleA);
    const QString nb = foldToAsciiLower(titleB);
    return !na.isEmpty() && na == nb;
}

QString lookupWeightLimitFallback(const QString& weightClass, bool isWomens) {
    const QString low = weightClass.toLower();
    if (low.isEmpty() || low.contains(QLatin1String("open")) ||
        low.contains(QLatin1String("supermatch")) || low.contains(QLatin1String("catchweight")) ||
        low == QLatin1String("cw")) {
        return {};
    }
    if (low.contains(QLatin1String("super heavyweight")) || low.contains(QLatin1String("superheavyweight"))) {
        return isWomens ? QStringLiteral("80+ kg") : QStringLiteral("115+ kg");
    }
    if (low.contains(QLatin1String("light heavyweight")) || low.contains(QLatin1String("lightheavyweight"))) {
        return isWomens ? QStringLiteral("75 kg") : QStringLiteral("105 kg");
    }
    if (low.contains(QLatin1String("heavyweight"))) {
        return isWomens ? QStringLiteral("80+ kg") : QStringLiteral("115 kg");
    }
    if (low.contains(QLatin1String("middleweight"))) {
        return isWomens ? QStringLiteral("70 kg") : QStringLiteral("95 kg");
    }
    if (low.contains(QLatin1String("welterweight"))) {
        return isWomens ? QStringLiteral("65 kg") : QStringLiteral("85 kg");
    }
    if (low.contains(QLatin1String("lightweight"))) {
        return isWomens ? QStringLiteral("60 kg") : QStringLiteral("77 kg");
    }
    if (low.contains(QLatin1String("featherweight"))) {
        return isWomens ? QStringLiteral("55 kg") : QStringLiteral("70 kg");
    }
    return {};
}

QString lookupWeightLimitFromMap(const QString& weightClass, bool isWomens,
                                 const QHash<QString, QString>& divisionWeights) {
    if (weightClass.isEmpty() || divisionWeights.isEmpty()) return {};
    const QString target = weightClass.toLower();
    QString best;
    qsizetype bestLen = 0;
    for (auto it = divisionWeights.cbegin(); it != divisionWeights.cend(); ++it) {
        const QString key = it.key();
        const bool keyWomens = key.contains(QLatin1String("women")) || key.contains(QLatin1String("female"));
        if (keyWomens != isWomens) continue;
        if (key.contains(target) || target.contains(key)) {
            if (key.size() > bestLen) {
                bestLen = key.size();
                best = it.value();
            }
        }
    }
    return best;
}

void enrichAthleteFromRankingsAndMedia(AthleteTapeInfo& info,
                                       const QString& matchArm,
                                       const MatchCrossRefContext& ctx) {
    if (info.displayName.isEmpty()) return;
    info.canonicalName = normalizeAthleteNameFuzzy(info.displayName);

    auto considerRanked = [&](const RankedAthlete& ra, const RankingDivision& div, bool isChamp) {
        if (!athletesMatchFuzzy(info.displayName, ra.name)) return;
        const int rank = isChamp ? 1 : (ra.rank > 0 ? ra.rank : 2);
        if (info.country.isEmpty() && !ra.country.isEmpty()) info.country = ra.country;
        if (info.photoUrl.isEmpty() && !ra.photoUrl.isEmpty()) info.photoUrl = ra.photoUrl;
        if (info.bestRank == 0 || rank < info.bestRank) {
            info.bestRank = rank;
            info.bestRankDivision = div.title;
            info.isChampion = isChamp || (rank == 1);
        }
        if (!matchArm.isEmpty() && div.arm.compare(matchArm, Qt::CaseInsensitive) == 0) {
            if (info.armRank == 0 || rank < info.armRank) {
                info.armRank = rank;
                info.armRankDivision = div.title;
                info.isArmChampion = isChamp || (rank == 1);
            }
        }
    };

    for (const auto& div : ctx.rankings) {
        if (!div.champion.name.isEmpty()) {
            considerRanked(div.champion, div, true);
        }
        for (const auto& ra : div.athletes) {
            considerRanked(ra, div, false);
        }
    }

    if (info.photoUrl.isEmpty() && !ctx.athleteMedia.isEmpty()) {
        const QString exactKey = normalizeAthleteName(info.displayName);
        if (auto it = ctx.athleteMedia.constFind(exactKey); it != ctx.athleteMedia.constEnd()) {
            info.photoUrl = it.value();
        } else if (auto it2 = ctx.athleteMedia.constFind(info.canonicalName); it2 != ctx.athleteMedia.constEnd()) {
            info.photoUrl = it2.value();
        } else {
            for (auto it3 = ctx.athleteMedia.cbegin(); it3 != ctx.athleteMedia.cend(); ++it3) {
                if (athletesMatchFuzzy(info.displayName, it3.key())) {
                    info.photoUrl = it3.value();
                    break;
                }
            }
        }
    }
}

void scanResultsForAthletes(ResolvedMatchMetadata& meta,
                            const QVector<ResultEvent>& allResults,
                            const QString& targetEventTitle,
                            bool fillCurrentResult) {
    const QString nameA = meta.athleteA.displayName;
    const QString nameB = meta.athleteB.displayName;
    if (nameA.isEmpty() && nameB.isEmpty()) return;

    struct CandidateResult {
        const ResultEvent* ev = nullptr;
        const MatchResult* match = nullptr;
        int scoreBonus = 0;
    };
    CandidateResult bestCurrent;

    for (const auto& rev : allResults) {
        const bool isTargetEv = !targetEventTitle.isEmpty() && eventsRepresentSameCard(rev.title, targetEventTitle);
        for (const auto& m : rev.matches) {
            const bool aIsWinner = !nameA.isEmpty() && athletesMatchFuzzy(nameA, m.winner);
            const bool aIsLoser = !nameA.isEmpty() && !aIsWinner && athletesMatchFuzzy(nameA, m.loser);
            const bool bIsWinner = !nameB.isEmpty() && athletesMatchFuzzy(nameB, m.winner);
            const bool bIsLoser = !nameB.isEmpty() && !bIsWinner && athletesMatchFuzzy(nameB, m.loser);

            if (aIsWinner) ++meta.athleteA.careerWins;
            else if (aIsLoser) ++meta.athleteA.careerLosses;

            if (bIsWinner) ++meta.athleteB.careerWins;
            else if (bIsLoser) ++meta.athleteB.careerLosses;

            const bool isPair = (aIsWinner && bIsLoser) || (bIsWinner && aIsLoser);
            if (!isPair) continue;

            HeadToHeadEntry h2h;
            h2h.eventTitle = rev.title;
            h2h.dateLocation = rev.dateLocation;
            h2h.winner = m.winner;
            h2h.loser = m.loser;
            h2h.score = m.score;
            h2h.division = m.division;
            h2h.isCurrentEvent = isTargetEv;
            meta.headToHead.append(std::move(h2h));
            if (aIsWinner) ++meta.winsA;
            else if (bIsWinner) ++meta.winsB;

            if (fillCurrentResult && isTargetEv) {
                int bonus = 1;
                if (!meta.arm.isEmpty()) {
                    QString rArm, rWc, rWl, rSt, rNotes;
                    bool rWom = false;
                    parseDivisionText(m.division, rArm, rWc, rWl, rSt, rNotes, rWom);
                    if (!rArm.isEmpty() && rArm.compare(meta.arm, Qt::CaseInsensitive) == 0) {
                        bonus += 10;
                    } else if (!rArm.isEmpty()) {
                        bonus = 0;
                    }
                }
                if (!bestCurrent.match || bonus > bestCurrent.scoreBonus) {
                    bestCurrent = {&rev, &m, bonus};
                }
            }
        }
    }

    if (fillCurrentResult && bestCurrent.match && bestCurrent.scoreBonus > 0) {
        meta.hasResult = true;
        meta.winner = bestCurrent.match->winner;
        meta.loser = bestCurrent.match->loser;
        meta.score = bestCurrent.match->score;
        meta.resultEventTitle = bestCurrent.ev->title;
        if (meta.rawDivision.isEmpty()) meta.rawDivision = bestCurrent.match->division;

        QString rArm, rWc, rWl, rSt, rNotes;
        bool rWom = false;
        parseDivisionText(bestCurrent.match->division, rArm, rWc, rWl, rSt, rNotes, rWom);
        if (meta.arm.isEmpty() && !rArm.isEmpty()) meta.arm = rArm;
        if (meta.weightClass.isEmpty() && !rWc.isEmpty()) meta.weightClass = rWc;
        if (meta.weightLimit.isEmpty() && !rWl.isEmpty()) meta.weightLimit = rWl;
        if (meta.stakes.isEmpty() && !rSt.isEmpty()) meta.stakes = rSt;
        if (meta.notes.isEmpty() && !rNotes.isEmpty()) meta.notes = rNotes;
        if (rWom) meta.isWomens = true;
    }
}

void finalizeWeightLimitAndGender(ResolvedMatchMetadata& meta, const MatchCrossRefContext& ctx) {
    if (!meta.isWomens) {
        auto divIsWomens = [](const QString& d) {
            return d.contains(QLatin1String("women"), Qt::CaseInsensitive) ||
                   d.contains(QLatin1String("female"), Qt::CaseInsensitive);
        };
        if (divIsWomens(meta.athleteA.armRankDivision) || divIsWomens(meta.athleteA.bestRankDivision) ||
            divIsWomens(meta.athleteB.armRankDivision) || divIsWomens(meta.athleteB.bestRankDivision)) {
            meta.isWomens = true;
        }
    }

    if (meta.weightLimit.isEmpty() && !meta.weightClass.isEmpty()) {
        const auto& weights = !ctx.divisionWeights.isEmpty()
            ? ctx.divisionWeights
            : buildDivisionWeightsMap(ctx.rankings);
        meta.weightLimit = lookupWeightLimitFromMap(meta.weightClass, meta.isWomens, weights);
        if (meta.weightLimit.isEmpty()) {
            meta.weightLimit = lookupWeightLimitFallback(meta.weightClass, meta.isWomens);
        }
    }
}

} // namespace

QString normalizeAthleteNameFuzzy(const QString& name) {
    return foldToAsciiLower(name);
}

bool athletesMatchFuzzy(const QString& nameA, const QString& nameB) {
    const QString a = foldToAsciiLower(nameA);
    const QString b = foldToAsciiLower(nameB);
    if (a.isEmpty() || b.isEmpty()) return false;
    if (a == b) return true;

    const QStringList tokA = a.split(QLatin1Char(' '), Qt::SkipEmptyParts);
    const QStringList tokB = b.split(QLatin1Char(' '), Qt::SkipEmptyParts);
    if (tokA.size() < 2 || tokB.size() < 2) {
        return tokA.size() == 1 && tokB.size() == 1 &&
               tokA[0].size() >= 5 && boundedLevenshtein(tokA[0], tokB[0], 1) <= 1;
    }

    if (tokenMatchesFuzzy(tokA.last(), tokB.last(), false) &&
        tokenMatchesFuzzy(tokA.first(), tokB.first(), true)) {
        return true;
    }
    if (tokA.size() == 2 && tokB.size() == 2 &&
        tokenMatchesFuzzy(tokA[0], tokB[1], false) &&
        tokenMatchesFuzzy(tokA[1], tokB[0], true)) {
        return true;
    }

    const QStringList& shorter = (tokA.size() <= tokB.size()) ? tokA : tokB;
    const QStringList& longer = (tokA.size() <= tokB.size()) ? tokB : tokA;
    if (shorter.size() >= 2 && longer.size() > shorter.size()) {
        if (!tokenMatchesFuzzy(shorter.last(), longer.last(), false)) return false;
        int matched = 1;
        for (int i = 0; i < shorter.size() - 1; ++i) {
            for (int j = 0; j < longer.size() - 1; ++j) {
                if (tokenMatchesFuzzy(shorter[i], longer[j], true)) {
                    ++matched;
                    break;
                }
            }
        }
        return matched == shorter.size();
    }
    return false;
}

bool splitMatchupAthletes(const QString& title, QString& outA, QString& outB) {
    static const QRegularExpression vsRe(
        QStringLiteral("\\s+(?:vs\\.?|v\\.)\\s+"),
        QRegularExpression::CaseInsensitiveOption);
    const auto m = vsRe.match(title);
    if (!m.hasMatch()) {
        outA = title.trimmed();
        outB.clear();
        return false;
    }
    outA = title.left(m.capturedStart()).trimmed();
    outB = title.mid(m.capturedEnd()).trimmed();
    return !outA.isEmpty() && !outB.isEmpty();
}

void parseDivisionText(const QString& text,
                       QString& arm,
                       QString& weightClass,
                       QString& weightLimit,
                       QString& stakes,
                       QString& notes,
                       bool& isWomens) {
    if (text.trimmed().isEmpty()) return;
    const QString work = text.simplified();

    static const QRegularExpression parenRe(QStringLiteral("\\(([^)]+)\\)"));
    auto pit = parenRe.globalMatch(work);
    QStringList weightParens;
    QStringList noteParens;
    while (pit.hasNext()) {
        const QString inner = pit.next().captured(1).trimmed();
        if (inner.contains(QLatin1String("kg"), Qt::CaseInsensitive) ||
            inner.contains(QLatin1String("lb"), Qt::CaseInsensitive)) {
            weightParens.append(inner);
        } else if (inner.size() >= 6) {
            noteParens.append(inner);
        }
    }
    if (weightLimit.isEmpty() && !weightParens.isEmpty()) {
        const QString rawW = weightParens.first();
        static const QRegularExpression kgRe(
            QStringLiteral("(\\d{2,3})\\s*(\\+)?\\s*kg(?:\\s*/\\s*\\d+\\s*lbs?)?(?:\\s*(PLUS|\\+))?"),
            QRegularExpression::CaseInsensitiveOption);
        if (const auto km = kgRe.match(rawW); km.hasMatch()) {
            const bool isPlus = !km.captured(2).isEmpty() || !km.captured(3).isEmpty();
            weightLimit = km.captured(1) + (isPlus ? QStringLiteral("+ kg") : QStringLiteral(" kg"));
        } else {
            weightLimit = rawW;
        }
    }
    if (notes.isEmpty() && !noteParens.isEmpty()) {
        notes = noteParens.join(QStringLiteral(" \u00B7 "));
    }

    if (weightLimit.isEmpty()) {
        static const QRegularExpression inlineKgRe(
            QStringLiteral("\\b(\\d{2,3})\\s*(\\+)?\\s*kg\\b"),
            QRegularExpression::CaseInsensitiveOption);
        if (const auto km = inlineKgRe.match(work); km.hasMatch()) {
            weightLimit = km.captured(1) + (!km.captured(2).isEmpty() ? QStringLiteral("+ kg") : QStringLiteral(" kg"));
        }
    }

    const QString low = work.toLower();
    if (low.contains(QLatin1String("women")) || low.contains(QLatin1String("female"))) {
        isWomens = true;
    }

    if (arm.isEmpty()) {
        static const QRegularExpression rightRe(
            QStringLiteral("\\b(?:right\\s*arm|right\\s*hand|right|rh)\\b"),
            QRegularExpression::CaseInsensitiveOption);
        static const QRegularExpression leftRe(
            QStringLiteral("\\b(?:left\\s*arm|left\\s*hand|left|lh)\\b"),
            QRegularExpression::CaseInsensitiveOption);
        if (rightRe.match(work).hasMatch()) {
            arm = QStringLiteral("Right");
        } else if (leftRe.match(work).hasMatch()) {
            arm = QStringLiteral("Left");
        }
    }

    if (stakes.isEmpty()) {
        if (low.contains(QLatin1String("interim")) && low.contains(QLatin1String("title"))) {
            stakes = QStringLiteral("Interim World Title");
        } else if (low.contains(QLatin1String("world title")) ||
                   low.contains(QLatin1String("world championship"))) {
            stakes = QStringLiteral("World Title");
        } else if (low.contains(QLatin1String("title match")) || low.contains(QLatin1String("title")) ||
                   low.contains(QLatin1String("championship"))) {
            stakes = QStringLiteral("Title Match");
        } else if (low.contains(QLatin1String("qualifier"))) {
            stakes = QStringLiteral("Qualifier");
        } else if (low.contains(QLatin1String("supermatch"))) {
            stakes = QStringLiteral("Supermatch");
        }
    }

    if (weightClass.isEmpty()) {
        static constexpr struct {
            QLatin1StringView needle;
            QLatin1StringView label;
        } kClasses[] = {
            {QLatin1StringView("super heavyweight"), QLatin1StringView("Super Heavyweight")},
            {QLatin1StringView("superheavyweight"),  QLatin1StringView("Super Heavyweight")},
            {QLatin1StringView("light heavyweight"), QLatin1StringView("Light Heavyweight")},
            {QLatin1StringView("lightheavyweight"),  QLatin1StringView("Light Heavyweight")},
            {QLatin1StringView("heavyweight"),       QLatin1StringView("Heavyweight")},
            {QLatin1StringView("middleweight"),      QLatin1StringView("Middleweight")},
            {QLatin1StringView("welterweight"),      QLatin1StringView("Welterweight")},
            {QLatin1StringView("lightweight"),       QLatin1StringView("Lightweight")},
            {QLatin1StringView("featherweight"),     QLatin1StringView("Featherweight")},
            {QLatin1StringView("open weight"),       QLatin1StringView("Open Weight")},
            {QLatin1StringView("openweight"),        QLatin1StringView("Open Weight")},
            {QLatin1StringView("catchweight"),       QLatin1StringView("Catchweight")},
        };
        for (const auto& c : kClasses) {
            if (low.contains(c.needle)) {
                weightClass = QString::fromLatin1(c.label);
                break;
            }
        }
        if (weightClass.isEmpty() && low.contains(QLatin1String("supermatch"))) {
            weightClass = QStringLiteral("Supermatch");
        } else if (weightClass.isEmpty() && !weightLimit.isEmpty()) {
            weightClass = weightLimit;
        }
    }
}

QHash<QString, QString> buildDivisionWeightsMap(const QVector<RankingDivision>& rankings) {
    QHash<QString, QString> map;
    for (const auto& d : rankings) {
        if (d.title.isEmpty() || d.weightSubtitle.isEmpty()) continue;
        map.insert(d.title.trimmed().toLower(), d.weightSubtitle.trimmed());
    }
    return map;
}

QString ResolvedMatchMetadata::armDisplayFr() const {
    if (arm.compare(QLatin1String("Right"), Qt::CaseInsensitive) == 0) return QStringLiteral("Bras droit");
    if (arm.compare(QLatin1String("Left"), Qt::CaseInsensitive) == 0) return QStringLiteral("Bras gauche");
    return {};
}

QString ResolvedMatchMetadata::weightDisplayFr() const {
    QString base = weightClass;
    if (isWomens && !base.isEmpty() && !base.contains(QLatin1String("Women"), Qt::CaseInsensitive) &&
        !base.contains(QLatin1String("Femmes"), Qt::CaseInsensitive)) {
        base = QStringLiteral("Femmes \u00B7 ") + base;
    }
    QString cleanedLimit = weightLimit.trimmed();
    static const QRegularExpression kParenPlusRe(QStringLiteral("^\\(([^()]+)\\)\\s*PLUS$"),
                                                 QRegularExpression::CaseInsensitiveOption);
    static const QRegularExpression kParenOnlyRe(QStringLiteral("^\\(([^()]+)\\)$"));
    if (const auto m = kParenPlusRe.match(cleanedLimit); m.hasMatch()) {
        cleanedLimit = m.captured(1).trimmed() + QLatin1Char('+');
    } else if (const auto m = kParenOnlyRe.match(cleanedLimit); m.hasMatch()) {
        cleanedLimit = m.captured(1).trimmed();
    }
    if (base.isEmpty()) return cleanedLimit;
    if (!cleanedLimit.isEmpty() && !base.contains(QLatin1String("kg"), Qt::CaseInsensitive)) {
        return QStringLiteral("%1 (%2)").arg(base, cleanedLimit);
    }
    return base;
}

QString ResolvedMatchMetadata::stakesDisplayFr() const {
    if (stakes.compare(QLatin1String("World Title"), Qt::CaseInsensitive) == 0) {
        return QStringLiteral("Titre Mondial");
    }
    if (stakes.compare(QLatin1String("Interim World Title"), Qt::CaseInsensitive) == 0) {
        return QStringLiteral("Titre Mondial Int\u00E9rimaire");
    }
    if (stakes.compare(QLatin1String("Title Match"), Qt::CaseInsensitive) == 0) {
        return QStringLiteral("Match pour le Titre");
    }
    if (stakes.compare(QLatin1String("Qualifier"), Qt::CaseInsensitive) == 0) {
        return QStringLiteral("Qualification");
    }
    return stakes;
}

QString ResolvedMatchMetadata::cardSubtitle() const {
    QStringList parts;
    const QString armFr = armDisplayFr();
    if (!armFr.isEmpty()) parts.append(armFr);
    const QString wFr = weightDisplayFr();
    if (!wFr.isEmpty()) parts.append(wFr);
    if (!stakes.isEmpty() && stakes.compare(weightClass, Qt::CaseInsensitive) != 0 &&
        stakes.compare(QLatin1String("Supermatch"), Qt::CaseInsensitive) != 0) {
        parts.append(stakesDisplayFr());
    }
    return parts.join(QStringLiteral(" \u00B7 "));
}

ResolvedMatchMetadata resolveMatchMetadata(const Matchup& matchup,
                                           const QString& eventTitle,
                                           const QString& eventDate,
                                           const MatchCrossRefContext& ctx) {
    ResolvedMatchMetadata meta;
    meta.eventTitle = eventTitle;
    meta.eventDate = eventDate;
    meta.title = matchup.title;
    meta.imageUrl = matchup.imageUrl;
    meta.section = matchup.section;
    meta.tier = matchTierFromText(matchup.section);
    meta.boutNumber = matchup.boutNumber;
    meta.arm = matchup.arm;
    meta.weightClass = matchup.weightClass;
    meta.stakes = matchup.stakes;
    meta.rawDivision = matchup.caption;

    if (!matchup.caption.isEmpty()) {
        parseDivisionText(matchup.caption, meta.arm, meta.weightClass, meta.weightLimit,
                          meta.stakes, meta.notes, meta.isWomens);
    }

    if (!matchup.athleteA.isEmpty()) {
        meta.athleteA.displayName = matchup.athleteA;
        meta.athleteB.displayName = matchup.athleteB;
    } else {
        splitMatchupAthletes(matchup.title, meta.athleteA.displayName, meta.athleteB.displayName);
    }

    QVector<ResultEvent> allResults;
    allResults.reserve(ctx.evwResults.size() + ctx.kottResults.size());
    allResults.append(ctx.evwResults);
    allResults.append(ctx.kottResults);
    scanResultsForAthletes(meta, allResults, eventTitle, true);

    enrichAthleteFromRankingsAndMedia(meta.athleteA, meta.arm, ctx);
    enrichAthleteFromRankingsAndMedia(meta.athleteB, meta.arm, ctx);

    finalizeWeightLimitAndGender(meta, ctx);
    return meta;
}

ResolvedMatchMetadata resolveResultMatchMetadata(const ResultEvent& resultEvent,
                                                 const MatchResult& match,
                                                 const MatchCrossRefContext& ctx,
                                                 const QString& posterUrl) {
    ResolvedMatchMetadata meta;
    meta.eventTitle = resultEvent.title;
    meta.eventDate = resultEvent.dateLocation;
    meta.imageUrl = posterUrl;
    meta.rawDivision = match.division;
    meta.hasResult = true;
    meta.winner = match.winner;
    meta.loser = match.loser;
    meta.score = match.score;
    meta.resultEventTitle = resultEvent.title;

    const auto [leftName, rightName] = spoilerSafeMatchOrder(match);
    meta.athleteA.displayName = leftName;
    meta.athleteB.displayName = rightName;
    meta.title = QStringLiteral("%1 vs %2").arg(leftName, rightName);

    parseDivisionText(match.division, meta.arm, meta.weightClass, meta.weightLimit,
                      meta.stakes, meta.notes, meta.isWomens);

    QVector<ResultEvent> allResults;
    allResults.reserve(ctx.evwResults.size() + ctx.kottResults.size());
    allResults.append(ctx.evwResults);
    allResults.append(ctx.kottResults);
    scanResultsForAthletes(meta, allResults, resultEvent.title, false);

    enrichAthleteFromRankingsAndMedia(meta.athleteA, meta.arm, ctx);
    enrichAthleteFromRankingsAndMedia(meta.athleteB, meta.arm, ctx);

    finalizeWeightLimitAndGender(meta, ctx);
    return meta;
}

} // namespace evw
