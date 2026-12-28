#pragma once

#include "model/EvwModels.h"
#include <QByteArray>
#include <QHash>
#include <QString>
#include <QVector>

namespace evw {

QString decodeHtmlEntities(QString text);
QString stripHtmlTags(const QString& html);

QVector<EventSummary> parseEventsList(const QByteArray& wpJson);
QVector<EventSummary> parseTribeEventsJson(const QByteArray& tribeJson, qint64 nowUtcMs = 0);
QString extractAviaHeroCssUrl(const QString& html);
QString extractHeroBgFromAviaCss(const QString& css, const QString& sectionClass);
EventSummary parseHomeHeroEvent(const QString& html, const QString& cssOpt = {}, qint64 nowUtcMs = 0);
void mergeHeroEventIntoList(QVector<EventSummary>& events, const EventSummary& hero, qint64 nowUtcMs = 0);
void mergeTribeEventsIntoList(QVector<EventSummary>& events, const QVector<EventSummary>& tribeEvents, qint64 nowUtcMs = 0);
bool parseEventSlug(QStringView slug, bool& isEvw, int& num) noexcept;
bool parseEventTitleOrSlug(QStringView text, bool& isEvw, int& num) noexcept;
void parseMatchCaptionAndUrl(Matchup& mu);
void sortEventsList(QVector<EventSummary>& list);
EventDetail parseEventDetail(const QByteArray& wpJson);
QVector<RankingDivision> parseRankingsHtml(const QString& html);
QVector<ResultEvent> parseResultsWpJson(const QByteArray& wpJson);
QHash<QString, QString> parseAthleteMediaJson(const QByteArray& wpJson);

} // namespace evw
