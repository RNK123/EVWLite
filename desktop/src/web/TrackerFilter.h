#pragma once

#include <QString>
#include <algorithm>
#include <array>
#include <string_view>

namespace evw {

namespace detail {

inline bool isAsciiSpace(char16_t ch) noexcept {
    return ch == u' ' || ch == u'\t' || ch == u'\n' || ch == u'\r' || ch == u'\f' || ch == u'\v';
}

// Normalizes a hostname (trim + ASCII lowercase) into a caller-provided stack buffer.
// Returns false if the host exceeds bufSize or contains non-ASCII characters.
inline bool normalizeHostAscii(const QString& rawHost, char* buf, size_t bufSize, std::string_view& out) noexcept {
    qsizetype start = 0;
    qsizetype end = rawHost.size();
    while (start < end && isAsciiSpace(rawHost[start].unicode())) ++start;
    while (end > start && isAsciiSpace(rawHost[end - 1].unicode())) --end;
    const qsizetype len = end - start;
    if (len < 0 || static_cast<size_t>(len) > bufSize) return false;
    for (qsizetype i = 0; i < len; ++i) {
        const char16_t u = rawHost[start + i].unicode();
        if (u > 0x7F) return false;
        buf[i] = (u >= u'A' && u <= u'Z') ? static_cast<char>(u + 32) : static_cast<char>(u);
    }
    out = std::string_view(buf, static_cast<size_t>(len));
    return true;
}

inline bool matchesHostOrSubdomainSv(std::string_view lowerHost, std::string_view domain) noexcept {
    return lowerHost == domain ||
           (lowerHost.size() > domain.size() &&
            lowerHost.ends_with(domain) &&
            lowerHost[lowerHost.size() - domain.size() - 1] == '.');
}

inline bool isProtectedPortalHostSv(std::string_view host) noexcept {
    if (host.empty()) return false;
    return matchesHostOrSubdomainSv(host, "evwsports.com") ||
           matchesHostOrSubdomainSv(host, "kiswe.com") ||
           matchesHostOrSubdomainSv(host, "stripe.com") ||
           matchesHostOrSubdomainSv(host, "accounts.google.com");
}

inline bool isTrustedMediaPermissionHostSv(std::string_view host) noexcept {
    if (host.empty()) return false;
    return matchesHostOrSubdomainSv(host, "evwsports.com") ||
           matchesHostOrSubdomainSv(host, "kiswe.com");
}

inline bool isGoogleOAuthHostSv(std::string_view host) noexcept {
    return matchesHostOrSubdomainSv(host, "accounts.google.com");
}

inline bool isBlockedHostSv(std::string_view host) noexcept {
    // Sorted lexicographically for binary search on dot-bounded suffixes.
    static constexpr std::array<std::string_view, 20> kBlockedHosts = {
        "amplitude.com",
        "clarity.ms",
        "connect.facebook.net",
        "cookie-script.com",
        "doubleclick.net",
        "fullstory.com",
        "google-analytics.com",
        "googletagmanager.com",
        "hotjar.com",
        "hubspot.com",
        "intercom.io",
        "mixpanel.com",
        "newrelic.com",
        "onesignal.com",
        "segment.io",
        "sentry.io",
        "tidio.co",
        "zdassets.com",
        "zendesk.com",
        "zopim.com",
    };

    // Check exact host and each parent domain suffix (at most 3 labels from the right covers all entries).
    std::string_view candidate = host;
    int checkedLabels = 0;
    while (!candidate.empty() && checkedLabels < 4) {
        if (std::binary_search(kBlockedHosts.begin(), kBlockedHosts.end(), candidate)) {
            return true;
        }
        const size_t dot = candidate.find('.');
        if (dot == std::string_view::npos) break;
        candidate.remove_prefix(dot + 1);
        ++checkedLabels;
    }
    // Deep subdomains (e.g. a.b.c.d.sentry.io): continue checking remaining right-hand suffixes.
    while (!candidate.empty()) {
        if (std::binary_search(kBlockedHosts.begin(), kBlockedHosts.end(), candidate)) {
            return true;
        }
        const size_t dot = candidate.find('.');
        if (dot == std::string_view::npos) break;
        candidate.remove_prefix(dot + 1);
    }
    return false;
}

} // namespace detail

inline bool matchesHostOrSubdomain(const QString& lowerHost, QLatin1StringView domain) {
    return lowerHost == domain ||
           (lowerHost.size() > domain.size() &&
            lowerHost.endsWith(domain) &&
            lowerHost.at(lowerHost.size() - domain.size() - 1) == QLatin1Char('.'));
}

// Never block EVW, Kiswe, Stripe, Google OAuth, or core auth/payment/video domains.
inline bool isProtectedPortalHost(const QString& rawHost) {
    char buf[256];
    std::string_view host;
    if (detail::normalizeHostAscii(rawHost, buf, sizeof(buf), host)) {
        return detail::isProtectedPortalHostSv(host);
    }
    const QString fallback = rawHost.trimmed().toLower();
    if (fallback.isEmpty()) return false;
    return matchesHostOrSubdomain(fallback, QLatin1StringView("evwsports.com")) ||
           matchesHostOrSubdomain(fallback, QLatin1StringView("kiswe.com")) ||
           matchesHostOrSubdomain(fallback, QLatin1StringView("stripe.com")) ||
           matchesHostOrSubdomain(fallback, QLatin1StringView("accounts.google.com"));
}

inline bool isTrustedMediaPermissionHost(const QString& rawHost) {
    char buf[256];
    std::string_view host;
    if (detail::normalizeHostAscii(rawHost, buf, sizeof(buf), host)) {
        return detail::isTrustedMediaPermissionHostSv(host);
    }
    const QString fallback = rawHost.trimmed().toLower();
    if (fallback.isEmpty()) return false;
    return matchesHostOrSubdomain(fallback, QLatin1StringView("evwsports.com")) ||
           matchesHostOrSubdomain(fallback, QLatin1StringView("kiswe.com"));
}

inline bool isGoogleOAuthHost(const QString& rawHost) {
    char buf[256];
    std::string_view host;
    if (detail::normalizeHostAscii(rawHost, buf, sizeof(buf), host)) {
        return detail::isGoogleOAuthHostSv(host);
    }
    const QString fallback = rawHost.trimmed().toLower();
    return matchesHostOrSubdomain(fallback, QLatin1StringView("accounts.google.com"));
}

inline bool shouldBlockTrackerHost(const QString& rawHost) {
    char buf[256];
    std::string_view host;
    if (detail::normalizeHostAscii(rawHost, buf, sizeof(buf), host)) {
        if (host.empty() || detail::isProtectedPortalHostSv(host)) return false;
        return detail::isBlockedHostSv(host);
    }
    const QString fallback = rawHost.trimmed().toLower();
    if (fallback.isEmpty() || isProtectedPortalHost(fallback)) return false;
    const QByteArray utf8 = fallback.toUtf8();
    return detail::isBlockedHostSv(std::string_view(utf8.constData(), static_cast<size_t>(utf8.size())));
}

} // namespace evw
