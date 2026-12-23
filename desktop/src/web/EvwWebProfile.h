#pragma once

#include <QString>
#include <QWebEnginePage>
#include <QWebEngineProfile>
#include <QWebEngineUrlRequestInterceptor>

namespace evw {

class TrackerBlocker : public QWebEngineUrlRequestInterceptor {
    Q_OBJECT
public:
    explicit TrackerBlocker(QObject* parent = nullptr);
    void interceptRequest(QWebEngineUrlRequestInfo& info) override;
};

class EvwWebPage : public QWebEnginePage {
    Q_OBJECT
public:
    explicit EvwWebPage(QWebEngineProfile* profile, QObject* parent = nullptr);

signals:
    void googleOAuthBlocked(const QString& currentUrl);

protected:
    QWebEnginePage* createWindow(WebWindowType type) override;
    void javaScriptConsoleMessage(JavaScriptConsoleMessageLevel level,
                                  const QString& message,
                                  int lineNumber,
                                  const QString& sourceID) override;

private:
    QString m_lastConsoleMsg;
    qint64 m_lastConsoleMsgMs = 0;
    qint64 m_consoleWindowStartMs = 0;
    int m_consoleCountInWindow = 0;
};

void configureChromiumFlags();
QWebEngineProfile* createEvwWebProfile(QObject* parent = nullptr);
void openInDedicatedBrowser(const QString& url);

} // namespace evw
