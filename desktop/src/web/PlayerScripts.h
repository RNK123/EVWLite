#pragma once

#include "web/PlayerScriptsBridge.h"
#include "web/PlayerScriptsScrapers.h"

#include <QString>
#include <QWebEngineScript>

namespace evw {

inline QString playerEnhancerSourceCode() {
    return playerEnhancerScrapersJs() + playerEnhancerBridgeJs();
}

inline QWebEngineScript makePlayerEnhancerScript() {
    QWebEngineScript script;
    script.setName(QStringLiteral("evwlite-player-enhancer"));
    script.setInjectionPoint(QWebEngineScript::DocumentReady);
    script.setWorldId(QWebEngineScript::MainWorld);
    script.setRunsOnSubFrames(true);
    script.setSourceCode(playerEnhancerSourceCode());
    return script;
}

} // namespace evw
