#pragma once

#include "model/EvwModels.h"

#include <QJsonArray>
#include <QJsonObject>
#include <QString>
#include <algorithm>
#include <cmath>
#include <utility>

namespace evw {

inline PortalCatalog parsePortalCatalogJson(const QJsonObject& catObj, bool defaultLoading) {
    PortalCatalog cat;
    cat.loggedIn = catObj.value(QStringLiteral("loggedIn")).toBool();
    cat.authKnown = catObj.value(QStringLiteral("authKnown")).toBool();
    cat.hasSignInModal = catObj.value(QStringLiteral("hasSignInModal")).toBool();
    cat.loading = catObj.value(QStringLiteral("loading")).toBool(defaultLoading);
    for (const auto& sVal : catObj.value(QStringLiteral("sections")).toArray()) {
        const auto sObj = sVal.toObject();
        PortalSection sec;
        sec.title = sObj.value(QStringLiteral("title")).toString();
        for (const auto& tVal : sObj.value(QStringLiteral("tiles")).toArray()) {
            const auto tObj = tVal.toObject();
            PortalTile tile;
            tile.sectionIdx = tObj.value(QStringLiteral("sectionIdx")).toInt();
            tile.tileIdx = tObj.value(QStringLiteral("tileIdx")).toInt();
            tile.title = tObj.value(QStringLiteral("title")).toString();
            tile.subtitle = tObj.value(QStringLiteral("subtitle")).toString();
            tile.duration = tObj.value(QStringLiteral("duration")).toString();
            tile.thumbnailUrl = tObj.value(QStringLiteral("thumbnailUrl")).toString();
            tile.progress = tObj.value(QStringLiteral("progress")).toDouble();
            sec.tiles.append(std::move(tile));
        }
        cat.sections.append(std::move(sec));
    }
    return cat;
}

inline QString effectiveCatalogSignature(const PortalCatalog& cat) {
    QString sig;
    sig.reserve(512);
    sig += QString::number(cat.authKnown ? 1 : 0);
    sig += QLatin1Char('|');
    sig += QString::number(cat.loggedIn ? 1 : 0);
    sig += QLatin1Char('|');
    sig += QString::number(cat.loading ? 1 : 0);
    for (const auto& sec : cat.sections) {
        sig += QLatin1String("\nS:");
        sig += sec.title;
        for (const auto& t : sec.tiles) {
            sig += QLatin1String("\nT:");
            sig += t.title;
            sig += QLatin1Char('|');
            sig += t.subtitle;
            sig += QLatin1Char('|');
            sig += t.duration;
            sig += QLatin1Char('|');
            sig += t.thumbnailUrl;
            sig += QLatin1Char('|');
            sig += QString::number(static_cast<int>(std::lround(t.progress * 100.0)));
        }
    }
    return sig;
}

inline PortalDialogState parsePortalDialogJson(const QJsonObject& dObj) {
    PortalDialogState ds;
    ds.open = dObj.value(QStringLiteral("open")).toBool();
    ds.title = dObj.value(QStringLiteral("title")).toString();
    ds.description = dObj.value(QStringLiteral("description")).toString();
    ds.imageUrl = dObj.value(QStringLiteral("imageUrl")).toString();
    for (const auto& aVal : dObj.value(QStringLiteral("actions")).toArray()) {
        const auto aObj = aVal.toObject();
        PortalDialogAction act;
        act.index = aObj.value(QStringLiteral("index")).toInt();
        act.label = aObj.value(QStringLiteral("label")).toString();
        act.kind = aObj.value(QStringLiteral("kind")).toString();
        ds.actions.append(std::move(act));
    }
    return ds;
}

inline PlayerState parsePlayerStateJson(const QJsonObject& pObj) {
    PlayerState st;
    st.hasVideo = pObj.value(QStringLiteral("hasVideo")).toBool();
    st.paused = pObj.value(QStringLiteral("paused")).toBool(true);
    st.buffering = pObj.value(QStringLiteral("buffering")).toBool();
    st.currentTime = pObj.value(QStringLiteral("currentTime")).toDouble();
    st.duration = pObj.value(QStringLiteral("duration")).toDouble();
    st.isLive = pObj.value(QStringLiteral("isLive")).toBool();
    st.muted = pObj.value(QStringLiteral("muted")).toBool();
    st.volume = std::clamp(pObj.value(QStringLiteral("volume")).toDouble(1.0), 0.0, 1.0);
    st.playbackRate = pObj.value(QStringLiteral("playbackRate")).toDouble(1.0);
    st.videoHeight = pObj.value(QStringLiteral("videoHeight")).toInt();
    st.errorMessage = pObj.value(QStringLiteral("errorMessage")).toString();
    return st;
}

inline bool hasPlayerStateChanged(const PlayerState& a, const PlayerState& b) {
    return a.hasVideo != b.hasVideo ||
           a.paused != b.paused ||
           a.buffering != b.buffering ||
           static_cast<int>(a.currentTime * 4.0) != static_cast<int>(b.currentTime * 4.0) ||
           static_cast<int>(a.duration) != static_cast<int>(b.duration) ||
           a.isLive != b.isLive ||
           a.muted != b.muted ||
           static_cast<int>(a.volume * 100.0) != static_cast<int>(b.volume * 100.0) ||
           static_cast<int>(a.playbackRate * 100.0) != static_cast<int>(b.playbackRate * 100.0) ||
           a.videoHeight != b.videoHeight ||
           a.errorMessage != b.errorMessage;
}

} // namespace evw
