#pragma once

#include <QString>

namespace evw {

inline bool matchesHostOrSubdomain(const QString& lowerHost, QLatin1StringView domain) {
    return lowerHost == domain ||
           (lowerHost.size() > domain.size() &&
            lowerHost.endsWith(domain) &&
            lowerHost.at(lowerHost.size() - domain.size() - 1) == QLatin1Char('.'));
}

// Never block EVW, Kiswe, Stripe, or core auth/payment/video domains.
inline bool isProtectedPortalHost(const QString& rawHost) {
    const QString host = rawHost.trimmed().toLower();
    if (host.isEmpty()) return false;
    return matchesHostOrSubdomain(host, QLatin1StringView("evwsports.com")) ||
           matchesHostOrSubdomain(host, QLatin1StringView("kiswe.com")) ||
           matchesHostOrSubdomain(host, QLatin1StringView("stripe.com"));
}

inline bool isTrustedMediaPermissionHost(const QString& rawHost) {
    const QString host = rawHost.trimmed().toLower();
    if (host.isEmpty()) return false;
    return matchesHostOrSubdomain(host, QLatin1StringView("evwsports.com")) ||
           matchesHostOrSubdomain(host, QLatin1StringView("kiswe.com"));
}

inline bool isGoogleOAuthHost(const QString& rawHost) {
    const QString host = rawHost.trimmed().toLower();
    return matchesHostOrSubdomain(host, QLatin1StringView("accounts.google.com"));
}

inline bool shouldBlockTrackerHost(const QString& rawHost) {
    const QString host = rawHost.trimmed().toLower();
    if (host.isEmpty() || isProtectedPortalHost(host)) return false;

    static constexpr QLatin1StringView kBlockedHosts[] = {
        QLatin1StringView("tidio.co"),
        QLatin1StringView("google-analytics.com"),
        QLatin1StringView("googletagmanager.com"),
        QLatin1StringView("doubleclick.net"),
        QLatin1StringView("connect.facebook.net"),
        QLatin1StringView("hotjar.com"),
        QLatin1StringView("clarity.ms"),
        QLatin1StringView("zendesk.com"),
        QLatin1StringView("zdassets.com"),
        QLatin1StringView("zopim.com"),
        QLatin1StringView("cookie-script.com"),
        QLatin1StringView("sentry.io"),
        QLatin1StringView("intercom.io"),
        QLatin1StringView("segment.io"),
        QLatin1StringView("mixpanel.com"),
        QLatin1StringView("amplitude.com"),
        QLatin1StringView("hubspot.com"),
        QLatin1StringView("onesignal.com"),
        QLatin1StringView("fullstory.com"),
        QLatin1StringView("newrelic.com"),
    };

    for (const QLatin1StringView blocked : kBlockedHosts) {
        if (matchesHostOrSubdomain(host, blocked)) {
            return true;
        }
    }
    return false;
}

} // namespace evw
