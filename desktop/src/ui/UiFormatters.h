#pragma once

#include <QHash>
#include <QRegularExpression>
#include <QString>
#include <QStringList>

namespace evw {

// ── Pure formatting helpers (testable without QtWidgets / QApplication) ──

inline QString cleanDateSubtitle(const QString& raw) {
    QString s = raw.simplified();
    if (s.isEmpty()) return {};

    static const QRegularExpression edgeSepRe(
        QStringLiteral("^[\\s·\\-–—|•,]+|[\\s·\\-–—|•,]+$"));
    static const QRegularExpression inlineIsoZRe(
        QStringLiteral("(\\d{1,2}:\\d{2}(?::\\d{2})?)\\s*[zZ](?=$|[\\s,·•|\\-–—])"));
    static const QRegularExpression inlineTzRe(
        QStringLiteral("(\\d{1,2}:\\d{2}(?::\\d{2})?)\\s+(?:UTC|GMT)(?=$|[\\s,·•|\\-–—])"),
        QRegularExpression::CaseInsensitiveOption);
    static const QRegularExpression trailingTzRe(
        QStringLiteral("(?:[\\s·\\-–—|•,]+(?:z|utc|gmt))+$"),
        QRegularExpression::CaseInsensitiveOption);
    static const QRegularExpression dupSepRe(
        QStringLiteral("\\s*[·•|]\\s*(?:[·•|]\\s*)+"));

    s.replace(inlineIsoZRe, QStringLiteral("\\1"));
    s.replace(inlineTzRe, QStringLiteral("\\1"));
    s.remove(edgeSepRe);
    s.remove(trailingTzRe);
    s.replace(dupSepRe, QStringLiteral(" · "));
    s.remove(edgeSepRe);
    s.remove(trailingTzRe);
    s.remove(edgeSepRe);
    return s.simplified();
}

inline QString normalizeAthleteName(const QString& name) {
    const QString decomp = name.normalized(QString::NormalizationForm_KD);
    QString out;
    out.reserve(decomp.size());
    for (const QChar c : decomp) {
        if (c.isLetterOrNumber() || c.isSpace()) {
            out.append(c.toLower());
        }
    }
    return out.simplified();
}

inline QString athleteInitials(const QString& name) {
    const QStringList rawParts = name.simplified().split(QLatin1Char(' '), Qt::SkipEmptyParts);
    if (rawParts.isEmpty()) return QStringLiteral("?");

    auto stripPunct = [](const QString& token) {
        QString clean;
        clean.reserve(token.size());
        for (const QChar c : token) {
            if (c.isLetterOrNumber()) clean.append(c);
        }
        return clean;
    };

    QStringList allTokens;
    QStringList unquotedTokens;
    allTokens.reserve(rawParts.size());
    unquotedTokens.reserve(rawParts.size());
    bool inQuote = false;
    for (const QString& raw : rawParts) {
        const bool startsQ = raw.startsWith(QLatin1Char('"')) || raw.startsWith(QChar(0x00AB)) || raw.startsWith(QChar(0x201C));
        const bool endsQ = raw.endsWith(QLatin1Char('"')) || raw.endsWith(QChar(0x00BB)) || raw.endsWith(QChar(0x201D));
        const bool quoted = inQuote || startsQ;
        if (startsQ && !endsQ) inQuote = true;
        else if (inQuote && endsQ) inQuote = false;

        const QString clean = stripPunct(raw);
        if (clean.isEmpty()) continue;
        allTokens.append(clean);
        if (!quoted) unquotedTokens.append(clean);
    }

    const QStringList& parts = (unquotedTokens.size() >= 2) ? unquotedTokens : allTokens;
    if (parts.isEmpty()) return QStringLiteral("?");
    if (parts.size() == 1) return parts.first().left(2).toUpper();
    return (parts.first().left(1) + parts.last().left(1)).toUpper();
}

inline QString formatDivisionWithWeight(const QString& division,
                                        const QHash<QString, QString>& divisionWeights = {}) {
    QString trimmed = division.simplified();
    if (trimmed.isEmpty()) return {};
    const QString low = trimmed.toLower();
    if (low.contains(QLatin1String("kg")) || low.contains(QLatin1String("lb"))) {
        return trimmed;
    }

    // Exact match first, then longest matching key (tie-break lexicographically) for deterministic results
    if (const auto exact = divisionWeights.constFind(low);
        exact != divisionWeights.constEnd() && !exact.value().trimmed().isEmpty()) {
        return QStringLiteral("%1 · %2").arg(trimmed, exact.value().trimmed());
    }
    QString bestKey;
    QString bestVal;
    for (auto it = divisionWeights.cbegin(); it != divisionWeights.cend(); ++it) {
        const QString k = it.key().trimmed().toLower();
        const QString v = it.value().trimmed();
        if (k.isEmpty() || v.isEmpty()) continue;
        if (low == k) {
            return QStringLiteral("%1 · %2").arg(trimmed, v);
        }
        if (low.contains(k) || k.contains(low)) {
            if (k.size() > bestKey.size() || (k.size() == bestKey.size() && k < bestKey)) {
                bestKey = k;
                bestVal = v;
            }
        }
    }
    if (!bestVal.isEmpty()) {
        return QStringLiteral("%1 · %2").arg(trimmed, bestVal);
    }

    const bool isWomen = low.contains(QLatin1String("women")) || low.contains(QLatin1String("femme"));
    QString weight;
    if (low.contains(QLatin1String("super heavyweight"))) weight = isWomen ? QStringLiteral("80+ kg") : QStringLiteral("115+ kg");
    else if (low.contains(QLatin1String("light heavyweight"))) weight = QStringLiteral("105 kg");
    else if (low.contains(QLatin1String("heavyweight"))) weight = isWomen ? QStringLiteral("80+ kg") : QStringLiteral("115 kg");
    else if (low.contains(QLatin1String("middleweight"))) weight = isWomen ? QStringLiteral("70 kg") : QStringLiteral("95 kg");
    else if (low.contains(QLatin1String("welterweight"))) weight = QStringLiteral("85 kg");
    else if (low.contains(QLatin1String("lightweight"))) weight = isWomen ? QStringLiteral("60 kg") : QStringLiteral("77 kg");
    else if (low.contains(QLatin1String("featherweight"))) weight = QStringLiteral("70 kg");
    return weight.isEmpty() ? trimmed : QStringLiteral("%1 · %2").arg(trimmed, weight);
}

inline QString localizePortalActionLabel(const QString& rawLabel, const QString& kind) {
    QString trimmed = rawLabel.simplified();
    const QString low = trimmed.toLower();
    if (kind == QLatin1String("buy") ||
        low == QLatin1String("buy ticket") ||
        low == QLatin1String("buy tickets") ||
        low == QLatin1String("buy ppv") ||
        low == QLatin1String("buy now") ||
        low == QLatin1String("purchase")) {
        return QStringLiteral("Acheter le PPV");
    }
    if (kind == QLatin1String("signin") ||
        low == QLatin1String("sign in") ||
        low == QLatin1String("log in") ||
        low == QLatin1String("login")) {
        return QStringLiteral("Se connecter");
    }
    if (low == QLatin1String("watch now") ||
        low == QLatin1String("watch") ||
        low == QLatin1String("watch live") ||
        low == QLatin1String("play") ||
        low == QLatin1String("enter stream")) {
        return QStringLiteral("Regarder");
    }
    if (low == QLatin1String("resume") ||
        low == QLatin1String("continue") ||
        low == QLatin1String("continue watching")) {
        return QStringLiteral("Reprendre");
    }
    if (low == QLatin1String("rewatch") || low == QLatin1String("watch replay")) {
        return QStringLiteral("Regarder le replay");
    }
    if (low == QLatin1String("sign up") || low == QLatin1String("register") || low == QLatin1String("create account")) {
        return QStringLiteral("Créer un compte");
    }
    if (low == QLatin1String("subscribe")) {
        return QStringLiteral("S'abonner");
    }
    if (low == QLatin1String("share")) {
        return QStringLiteral("Partager");
    }
    if (low == QLatin1String("read more")) {
        return QStringLiteral("Lire plus");
    }
    if (low == QLatin1String("read less")) {
        return QStringLiteral("Lire moins");
    }
    if (kind == QLatin1String("watch") && trimmed.isEmpty()) {
        return QStringLiteral("Regarder");
    }
    return trimmed;
}

} // namespace evw
