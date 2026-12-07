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
EventDetail parseEventDetail(const QByteArray& wpJson);
QVector<RankingDivision> parseRankingsHtml(const QString& html);
QVector<ResultEvent> parseResultsWpJson(const QByteArray& wpJson);
QHash<QString, QString> parseAthleteMediaJson(const QByteArray& wpJson);

} // namespace evw
