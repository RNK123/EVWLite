#pragma once

#include "model/EvwModels.h"
#include <QHash>
#include <QString>
#include <QVector>

namespace evw {

struct AthleteTapeInfo {
    QString displayName;
    QString canonicalName;
    QString country;
    QString photoUrl;
    int bestRank = 0;
    QString bestRankDivision;
    bool isChampion = false;
    int armRank = 0;
    QString armRankDivision;
    bool isArmChampion = false;
    int careerWins = 0;
    int careerLosses = 0;
};

struct HeadToHeadEntry {
    QString eventTitle;
    QString dateLocation;
    QString winner;
    QString loser;
    QString score;
    QString division;
    bool isCurrentEvent = false;
};

struct ResolvedMatchMetadata {
    QString eventTitle;
    QString eventDate;
    QString title;
    QString imageUrl;
    QString section;
    MatchTier tier = MatchTier::Other;
    int boutNumber = 0;
    QString arm;
    QString weightClass;
    QString weightLimit;
    QString stakes;
    QString rawDivision;
    QString notes;
    bool isWomens = false;
    AthleteTapeInfo athleteA;
    AthleteTapeInfo athleteB;
    bool hasResult = false;
    QString winner;
    QString loser;
    QString score;
    QString resultEventTitle;
    QVector<HeadToHeadEntry> headToHead;
    int winsA = 0;
    int winsB = 0;

    QString armDisplayFr() const;
    QString weightDisplayFr() const;
    QString stakesDisplayFr() const;
    QString cardSubtitle() const;
};

struct MatchCrossRefContext {
    QVector<RankingDivision> rankings;
    QVector<ResultEvent> evwResults;
    QVector<ResultEvent> kottResults;
    QHash<QString, QString> athleteMedia;
    QHash<QString, QString> divisionWeights;
};

QString normalizeAthleteNameFuzzy(const QString& name);
bool athletesMatchFuzzy(const QString& nameA, const QString& nameB);
bool splitMatchupAthletes(const QString& title, QString& outA, QString& outB);
void parseDivisionText(const QString& text, QString& arm, QString& weightClass, QString& weightLimit, QString& stakes, QString& notes, bool& isWomens);
QHash<QString, QString> buildDivisionWeightsMap(const QVector<RankingDivision>& rankings);
ResolvedMatchMetadata resolveMatchMetadata(const Matchup& matchup, const QString& eventTitle, const QString& eventDate, const MatchCrossRefContext& ctx);
ResolvedMatchMetadata resolveResultMatchMetadata(const ResultEvent& resultEvent, const MatchResult& match, const MatchCrossRefContext& ctx, const QString& posterUrl = {});

} // namespace evw
