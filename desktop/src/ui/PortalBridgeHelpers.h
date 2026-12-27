#pragma once

#include "model/EvwModels.h"

#include <QJsonArray>
#include <QJsonObject>
#include <QString>
#include <algorithm>
#include <cmath>
#include <utility>

namespace evw {

namespace detail {
inline void appendIntAscii(QString& out, int value) {
    char buf[16];
    char* p = buf + sizeof(buf);
    unsigned int v = 0;
    if (value < 0) {
        out.append(QLatin1Char('-'));
        v = static_cast<unsigned int>(-(value + 1)) + 1u;
    } else {
        v = static_cast<unsigned int>(value);
    }
    do {
        *--p = static_cast<char>('0' + (v % 10u));
        v /= 10u;
    } while (v != 0u);
    out.append(QLatin1StringView(p, static_cast<qsizetype>((buf + sizeof(buf)) - p)));
}
} // namespace detail

inline PortalCatalog parsePortalCatalogJson(const QJsonObject& catObj, bool defaultLoading) {
    PortalCatalog cat;
    cat.loggedIn = catObj.value(QLatin1StringView("loggedIn")).toBool();
    cat.authKnown = catObj.value(QLatin1StringView("authKnown")).toBool();
    cat.hasSignInModal = catObj.value(QLatin1StringView("hasSignInModal")).toBool();
    cat.loading = catObj.value(QLatin1StringView("loading")).toBool(defaultLoading);
    const QJsonArray sectionsArr = catObj.value(QLatin1StringView("sections")).toArray();
    cat.sections.reserve(sectionsArr.size());
    for (const auto& sVal : sectionsArr) {
        const auto sObj = sVal.toObject();
        PortalSection sec;
        sec.title = sObj.value(QLatin1StringView("title")).toString();
        const QJsonArray tilesArr = sObj.value(QLatin1StringView("tiles")).toArray();
        sec.tiles.reserve(tilesArr.size());
        for (const auto& tVal : tilesArr) {
            const auto tObj = tVal.toObject();
            PortalTile tile;
            tile.sectionIdx = tObj.value(QLatin1StringView("sectionIdx")).toInt();
            tile.tileIdx = tObj.value(QLatin1StringView("tileIdx")).toInt();
            tile.title = tObj.value(QLatin1StringView("title")).toString();
            tile.subtitle = tObj.value(QLatin1StringView("subtitle")).toString();
            tile.duration = tObj.value(QLatin1StringView("duration")).toString();
            tile.thumbnailUrl = tObj.value(QLatin1StringView("thumbnailUrl")).toString();
            const double rawProgress = tObj.value(QLatin1StringView("progress")).toDouble();
            tile.progress = std::isfinite(rawProgress) ? std::clamp(rawProgress, 0.0, 1.0) : 0.0;
            sec.tiles.append(std::move(tile));
        }
        cat.sections.append(std::move(sec));
    }
    return cat;
}

inline QString effectiveCatalogSignature(const PortalCatalog& cat) {
    qsizetype est = 8;
    for (const auto& sec : cat.sections) {
        est += 3 + sec.title.size();
        for (const auto& t : sec.tiles) {
            est += 10 + t.title.size() + t.subtitle.size() + t.duration.size() + t.thumbnailUrl.size();
        }
    }
    QString sig;
    sig.reserve(est);
    sig.append(cat.authKnown ? QLatin1Char('1') : QLatin1Char('0'));
    sig.append(QLatin1Char('|'));
    sig.append(cat.loggedIn ? QLatin1Char('1') : QLatin1Char('0'));
    sig.append(QLatin1Char('|'));
    sig.append(cat.hasSignInModal ? QLatin1Char('1') : QLatin1Char('0'));
    sig.append(QLatin1Char('|'));
    sig.append(cat.loading ? QLatin1Char('1') : QLatin1Char('0'));
    for (const auto& sec : cat.sections) {
        sig.append(QLatin1StringView("\nS:"));
        sig.append(sec.title);
        for (const auto& t : sec.tiles) {
            sig.append(QLatin1StringView("\nT:"));
            sig.append(t.title);
            sig.append(QLatin1Char('|'));
            sig.append(t.subtitle);
            sig.append(QLatin1Char('|'));
            sig.append(t.duration);
            sig.append(QLatin1Char('|'));
            sig.append(t.thumbnailUrl);
            sig.append(QLatin1Char('|'));
            detail::appendIntAscii(sig, static_cast<int>(std::lround(t.progress * 100.0)));
        }
    }
    return sig;
}

inline bool hasPortalDialogChanged(const PortalDialogState& a, const PortalDialogState& b) {
    if (a.open != b.open ||
        a.title != b.title ||
        a.description != b.description ||
        a.imageUrl != b.imageUrl ||
        a.actions.size() != b.actions.size()) {
        return true;
    }
    for (qsizetype i = 0; i < a.actions.size(); ++i) {
        const PortalDialogAction& aa = a.actions.at(i);
        const PortalDialogAction& ba = b.actions.at(i);
        if (aa.index != ba.index || aa.label != ba.label || aa.kind != ba.kind) {
            return true;
        }
    }
    return false;
}

inline PortalDialogState parsePortalDialogJson(const QJsonObject& dObj) {
    PortalDialogState ds;
    ds.open = dObj.value(QLatin1StringView("open")).toBool();
    ds.title = dObj.value(QLatin1StringView("title")).toString();
    ds.description = dObj.value(QLatin1StringView("description")).toString();
    ds.imageUrl = dObj.value(QLatin1StringView("imageUrl")).toString();
    const QJsonArray actionsArr = dObj.value(QLatin1StringView("actions")).toArray();
    ds.actions.reserve(actionsArr.size());
    for (const auto& aVal : actionsArr) {
        const auto aObj = aVal.toObject();
        PortalDialogAction act;
        act.index = aObj.value(QLatin1StringView("index")).toInt();
        act.label = aObj.value(QLatin1StringView("label")).toString();
        act.kind = aObj.value(QLatin1StringView("kind")).toString();
        ds.actions.append(std::move(act));
    }
    return ds;
}

inline PlayerState parsePlayerStateJson(const QJsonObject& pObj) {
    PlayerState st;
    st.hasVideo = pObj.value(QLatin1StringView("hasVideo")).toBool();
    st.paused = pObj.value(QLatin1StringView("paused")).toBool(true);
    st.buffering = pObj.value(QLatin1StringView("buffering")).toBool();
    const double cur = pObj.value(QLatin1StringView("currentTime")).toDouble();
    st.currentTime = std::isfinite(cur) && cur > 0.0 ? cur : 0.0;
    const double dur = pObj.value(QLatin1StringView("duration")).toDouble();
    st.duration = std::isfinite(dur) && dur > 0.0 ? dur : 0.0;
    st.isLive = pObj.value(QLatin1StringView("isLive")).toBool();
    st.muted = pObj.value(QLatin1StringView("muted")).toBool();
    const double vol = pObj.value(QLatin1StringView("volume")).toDouble(1.0);
    st.volume = std::clamp(std::isfinite(vol) ? vol : 1.0, 0.0, 1.0);
    const double rate = pObj.value(QLatin1StringView("playbackRate")).toDouble(1.0);
    st.playbackRate = std::isfinite(rate) && rate > 0.0 ? rate : 1.0;
    const int vh = pObj.value(QLatin1StringView("videoHeight")).toInt();
    st.videoHeight = vh > 0 ? vh : 0;
    st.errorMessage = pObj.value(QLatin1StringView("errorMessage")).toString();
    return st;
}

inline bool hasPlayerStateChanged(const PlayerState& a, const PlayerState& b) {
    const bool videoHeightChanged =
        ((a.videoHeight == 0) != (b.videoHeight == 0)) ||
        (std::abs(a.videoHeight - b.videoHeight) >= 16);
    return a.hasVideo != b.hasVideo ||
           a.paused != b.paused ||
           a.buffering != b.buffering ||
           static_cast<int>(a.currentTime * 4.0) != static_cast<int>(b.currentTime * 4.0) ||
           static_cast<int>(a.duration) != static_cast<int>(b.duration) ||
           a.isLive != b.isLive ||
           a.muted != b.muted ||
           static_cast<int>(a.volume * 100.0) != static_cast<int>(b.volume * 100.0) ||
           static_cast<int>(a.playbackRate * 100.0) != static_cast<int>(b.playbackRate * 100.0) ||
           videoHeightChanged ||
           a.errorMessage != b.errorMessage;
}

} // namespace evw
