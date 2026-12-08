#pragma once

#include <QString>
#include <QStringList>

namespace evw {

inline bool matchesHostOrSubdomain(const QString& lowerHost, const QLatin1String& domain) {
    return lowerHost == domain ||
           (lowerHost.size() > domain.size() &&
            lowerHost.endsWith(domain) &&
            lowerHost.at(lowerHost.size() - domain.size() - 1) == QLatin1Char('.'));
}

// Never block EVW, Kiswe, Stripe, or core auth/payment/video domains.
inline bool isProtectedPortalHost(const QString& rawHost) {
    const QString host = rawHost.trimmed().toLower();
    if (host.isEmpty()) return false;
    return matchesHostOrSubdomain(host, QLatin1String("evwsports.com")) ||
           matchesHostOrSubdomain(host, QLatin1String("kiswe.com")) ||
           matchesHostOrSubdomain(host, QLatin1String("stripe.com"));
}

inline bool isTrustedMediaPermissionHost(const QString& rawHost) {
    const QString host = rawHost.trimmed().toLower();
    if (host.isEmpty()) return false;
    return matchesHostOrSubdomain(host, QLatin1String("evwsports.com")) ||
           matchesHostOrSubdomain(host, QLatin1String("kiswe.com"));
}

inline bool isGoogleOAuthHost(const QString& rawHost) {
    const QString host = rawHost.trimmed().toLower();
    return matchesHostOrSubdomain(host, QLatin1String("accounts.google.com"));
}

inline bool shouldBlockTrackerHost(const QString& rawHost) {
    const QString host = rawHost.trimmed().toLower();
    if (host.isEmpty() || isProtectedPortalHost(host)) return false;

    static const QStringList kBlockedHosts = {
        QStringLiteral("tidio.co"),
        QStringLiteral("google-analytics.com"),
        QStringLiteral("googletagmanager.com"),
        QStringLiteral("doubleclick.net"),
        QStringLiteral("connect.facebook.net"),
        QStringLiteral("hotjar.com"),
        QStringLiteral("clarity.ms"),
        QStringLiteral("zendesk.com"),
        QStringLiteral("zdassets.com"),
        QStringLiteral("zopim.com"),
        QStringLiteral("cookie-script.com"),
        QStringLiteral("sentry.io"),
        QStringLiteral("intercom.io"),
        QStringLiteral("segment.io"),
        QStringLiteral("mixpanel.com"),
        QStringLiteral("amplitude.com"),
        QStringLiteral("hubspot.com"),
        QStringLiteral("onesignal.com"),
        QStringLiteral("fullstory.com"),
        QStringLiteral("newrelic.com"),
    };

    for (const QString& blocked : kBlockedHosts) {
        if (host == blocked || host.endsWith(QLatin1Char('.') + blocked)) {
            return true;
        }
    }
    return false;
}

} // namespace evw
