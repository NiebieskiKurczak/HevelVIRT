/** @file
 * HevelVIRT Qt GUI - Official Microsoft software-download link resolver implementation.
 */

/*
 * Copyright (C) 2026 HevelVIRT Contributors
 *
 * This file is part of HevelVIRT (forked from VirtualBox).
 *
 * This program is free software; you can redistribute it and/or
 * modify it under the terms of the GNU General Public License
 * as published by the Free Software Foundation, in version 3 of the
 * License.
 *
 * This program is distributed in the hope that it will be useful, but
 * WITHOUT ANY WARRANTY; without even the implied warranty of
 * MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the GNU
 * General Public License for more details.
 *
 * You should have received a copy of the GNU General Public License
 * along with this program; if not, see <https://www.gnu.org/licenses>.
 *
 * SPDX-License-Identifier: GPL-3.0-only
 */

/* Qt includes: */
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QNetworkAccessManager>
#include <QNetworkCookieJar>
#include <QNetworkReply>
#include <QNetworkRequest>
#include <QRegularExpression>
#include <QUrl>
#include <QUrlQuery>
#include <QUuid>

/* GUI includes: */
#include "UIWindowsIsoResolver.h"

static constexpr const char *s_kConnectorProfile = "606624d44113";
static constexpr const char *s_kOrgId = "y6jn8c31";
static constexpr const char *s_kUserAgent =
    "Mozilla/5.0 (X11; Linux x86_64) AppleWebKit/537.36 (KHTML, like Gecko) Chrome/131.0.0.0 Safari/537.36";
/* Client hints consistent with s_kUserAgent — Sentinel fingerprints mismatched header sets. */
static constexpr const char *s_kSecChUa = "\"Google Chrome\";v=\"131\", \"Chromium\";v=\"131\", \"Not_A Brand\";v=\"24\"";
static constexpr const char *s_kSecChUaMobile = "?0";
static constexpr const char *s_kSecChUaPlatform = "\"Linux\"";

/** Applies the full Chrome header set (plus Sec-Fetch_* context) to one resolver request. */
static void applyBrowserHeaders(QNetworkRequest &req, const char *pszAccept,
                                const char *pszFetchSite, const char *pszFetchMode, const char *pszFetchDest)
{
    req.setRawHeader("User-Agent", s_kUserAgent);
    req.setRawHeader("Accept", pszAccept);
    req.setRawHeader("Accept-Language", "en-US,en;q=0.9");
    req.setRawHeader("sec-ch-ua", s_kSecChUa);
    req.setRawHeader("sec-ch-ua-mobile", s_kSecChUaMobile);
    req.setRawHeader("sec-ch-ua-platform", s_kSecChUaPlatform);
    req.setRawHeader("Sec-Fetch-Site", pszFetchSite);
    req.setRawHeader("Sec-Fetch-Mode", pszFetchMode);
    req.setRawHeader("Sec-Fetch-Dest", pszFetchDest);
}

static QJsonObject parseMicrosoftJson(const QByteArray &raw)
{
    QJsonDocument doc = QJsonDocument::fromJson(raw);
    if (doc.isObject())
        return doc.object();

    /* Microsoft software-download-connector frequently returns a double-encoded JSON string. */
    const QJsonDocument wrapped = QJsonDocument::fromJson(QByteArray("{\"v\":") + raw + QByteArray("}"));
    if (wrapped.isObject())
    {
        const QString strInner = wrapped.object().value(QStringLiteral("v")).toString();
        if (!strInner.isEmpty())
        {
            const QJsonDocument innerDoc = QJsonDocument::fromJson(strInner.toUtf8());
            if (innerDoc.isObject())
                return innerDoc.object();
        }
    }
    return QJsonObject();
}

UIWindowsIsoResolver::UIWindowsIsoResolver(QObject *pParent /* = nullptr */)
    : QObject(pParent)
    , m_pNam(new QNetworkAccessManager(this))
{
    /* Explicit cookie jar: Sentinel/Akamai session cookies must persist across all resolver steps. */
    m_pNam->setCookieJar(new QNetworkCookieJar);
}

UIWindowsIsoResolver::~UIWindowsIsoResolver()
{
    cancel();
}

void UIWindowsIsoResolver::abortActiveReply()
{
    if (m_pReply)
    {
        m_pReply->disconnect(this);
        m_pReply->abort();
        m_pReply->deleteLater();
        m_pReply = nullptr;
    }
}

void UIWindowsIsoResolver::cancel()
{
    abortActiveReply();
    m_fRunning = false;
}

void UIWindowsIsoResolver::fail(const QString &strError)
{
    abortActiveReply();
    m_fRunning = false;
    emit sigFailed(strError);
}

void UIWindowsIsoResolver::resolve(const QString &strPortalUrl, const QString &strPreferredLanguage)
{
    cancel();
    m_strPortalUrl = strPortalUrl.trimmed();
    m_strPreferredLanguage = strPreferredLanguage.trimmed();
    m_strSessionId = QUuid::createUuid().toString(QUuid::WithoutBraces);
    m_strProductEditionId.clear();
    m_strSkuId.clear();
    m_strResolvedLanguage.clear();

    const QUrl portalUrl(m_strPortalUrl);
    if (!portalUrl.isValid() || portalUrl.scheme().toLower() != QStringLiteral("https"))
    {
        fail(tr("Nieprawidlowy adres portalu Microsoft (wymagany HTTPS)."));
        return;
    }

    m_fRunning = true;
    emit sigStatus(tr("1/4 Pobieranie aktualnego productEditionId ze strony Microsoft..."));

    /* Navigation request: full top-level browser context. */
    QNetworkRequest req(portalUrl);
    applyBrowserHeaders(req,
                        "text/html,application/xhtml+xml,application/xml;q=0.9,image/avif,image/webp,image/apng,*/*;q=0.8,application/signed-exchange;v=b3;q=0.7",
                        "none", "navigate", "document");
    req.setRawHeader("Upgrade-Insecure-Requests", "1");
    req.setRawHeader("Sec-Fetch-User", "?1");
    m_pReply = m_pNam->get(req);
    connect(m_pReply, &QNetworkReply::finished, this, &UIWindowsIsoResolver::sltPortalPageFinished);
}

void UIWindowsIsoResolver::sltPortalPageFinished()
{
    QNetworkReply *pReply = m_pReply;
    m_pReply = nullptr;
    if (!pReply || !m_fRunning)
    {
        if (pReply)
            pReply->deleteLater();
        return;
    }

    if (pReply->error() != QNetworkReply::NoError)
    {
        const QString strErr = pReply->errorString();
        pReply->deleteLater();
        fail(tr("Nie udalo sie odczytac strony Microsoft: %1\nUzyj przycisku 'Otworz strone Microsoft' i wklej link recznie.")
                 .arg(strErr));
        return;
    }

    const QString strHtml = QString::fromUtf8(pReply->readAll());
    pReply->deleteLater();

    /* Extract numeric productEditionId from dropdown options (matches Fido/quickget approach). */
    static const QRegularExpression reEdition(
        QStringLiteral("<option\\s+value=\"(\\d{3,6})\"[^>]*>([^<]+)</option>"),
        QRegularExpression::CaseInsensitiveOption);
    QRegularExpressionMatchIterator it = reEdition.globalMatch(strHtml);
    QString strFallbackId;
    while (it.hasNext())
    {
        const QRegularExpressionMatch m = it.next();
        const QString strId = m.captured(1);
        const QString strLabel = m.captured(2);
        if (strFallbackId.isEmpty())
            strFallbackId = strId;
        if (strLabel.contains(QStringLiteral("multi-edition"), Qt::CaseInsensitive)
            || strLabel.contains(QStringLiteral("x64"), Qt::CaseInsensitive))
        {
            m_strProductEditionId = strId;
            break;
        }
    }
    if (m_strProductEditionId.isEmpty())
        m_strProductEditionId = strFallbackId;

    if (m_strProductEditionId.isEmpty())
    {
        fail(tr("Nie znaleziono productEditionId na stronie Microsoft (mozliwa zmiana strony lub blokada anti-bot).\n"
                "Uzyj przycisku 'Otworz strone Microsoft' i wklej link recznie."));
        return;
    }

    emit sigStatus(tr("2/4 Rejestracja sesji Microsoft (productEditionId=%1)...").arg(m_strProductEditionId));

    QUrl tagUrl(QStringLiteral("https://vlscppe.microsoft.com/tags"));
    QUrlQuery q;
    q.addQueryItem(QStringLiteral("org_id"), QString::fromLatin1(s_kOrgId));
    q.addQueryItem(QStringLiteral("session_id"), m_strSessionId);
    tagUrl.setQuery(q);

    /* Session registration: browsers issue this as a cross-site image beacon. */
    QNetworkRequest req(tagUrl);
    applyBrowserHeaders(req, "image/avif,image/webp,image/apng,image/svg+xml,image/*,*/*;q=0.8",
                        "cross-site", "no-cors", "image");
    req.setRawHeader("Referer", m_strPortalUrl.toUtf8());
    m_pReply = m_pNam->get(req);
    connect(m_pReply, &QNetworkReply::finished, this, &UIWindowsIsoResolver::sltSessionTagFinished);
}

void UIWindowsIsoResolver::sltSessionTagFinished()
{
    QNetworkReply *pReply = m_pReply;
    m_pReply = nullptr;
    if (pReply)
        pReply->deleteLater();
    if (!m_fRunning)
        return;

    emit sigStatus(tr("3/4 Pobieranie listy jezykow (SKU) z Microsoft API..."));

    QUrl url(QStringLiteral("https://www.microsoft.com/software-download-connector/api/getskuinformationbyproductedition"));
    QUrlQuery q;
    q.addQueryItem(QStringLiteral("profile"), QString::fromLatin1(s_kConnectorProfile));
    q.addQueryItem(QStringLiteral("productEditionId"), m_strProductEditionId);
    q.addQueryItem(QStringLiteral("SKU"), QStringLiteral("undefined"));
    q.addQueryItem(QStringLiteral("friendlyFileName"), QStringLiteral("undefined"));
    q.addQueryItem(QStringLiteral("Locale"), QStringLiteral("en-US"));
    q.addQueryItem(QStringLiteral("sessionID"), m_strSessionId);
    url.setQuery(q);

    /* SKU list: same-origin fetch/XHR context. */
    QNetworkRequest req(url);
    applyBrowserHeaders(req, "application/json,text/plain,*/*", "same-origin", "cors", "empty");
    req.setRawHeader("Referer", m_strPortalUrl.toUtf8());
    m_pReply = m_pNam->get(req);
    connect(m_pReply, &QNetworkReply::finished, this, &UIWindowsIsoResolver::sltSkusFinished);
}

void UIWindowsIsoResolver::sltSkusFinished()
{
    QNetworkReply *pReply = m_pReply;
    m_pReply = nullptr;
    if (!pReply || !m_fRunning)
    {
        if (pReply)
            pReply->deleteLater();
        return;
    }

    if (pReply->error() != QNetworkReply::NoError)
    {
        const QString strErr = pReply->errorString();
        pReply->deleteLater();
        fail(tr("Blad API Microsoft (SKU): %1\nUzyj przycisku 'Otworz strone Microsoft' i wklej link recznie.")
                 .arg(strErr));
        return;
    }

    const QJsonObject root = parseMicrosoftJson(pReply->readAll());
    pReply->deleteLater();

    const QJsonArray skus = root.value(QStringLiteral("Skus")).toArray();
    if (skus.isEmpty())
    {
        const QJsonArray errors = root.value(QStringLiteral("Errors")).toArray();
        QString strApiErr;
        if (!errors.isEmpty())
            strApiErr = errors.at(0).toObject().value(QStringLiteral("Value")).toString();
        fail(tr("Microsoft API nie zwrocilo listy jezykow.%1\nUzyj przycisku 'Otworz strone Microsoft' i wklej link recznie.")
                 .arg(strApiErr.isEmpty() ? QString() : QStringLiteral(" (%1)").arg(strApiErr)));
        return;
    }

    QString strFallbackId;
    QString strFallbackLang;
    for (const QJsonValue &v : skus)
    {
        const QJsonObject o = v.toObject();
        const QString strId = o.value(QStringLiteral("Id")).toString();
        const QString strLang = o.value(QStringLiteral("Language")).toString();
        if (strFallbackId.isEmpty() && !strId.isEmpty())
        {
            strFallbackId = strId;
            strFallbackLang = strLang;
        }
        if (!m_strPreferredLanguage.isEmpty()
            && strLang.contains(m_strPreferredLanguage, Qt::CaseInsensitive))
        {
            m_strSkuId = strId;
            m_strResolvedLanguage = strLang;
            break;
        }
    }
    if (m_strSkuId.isEmpty())
    {
        m_strSkuId = strFallbackId;
        m_strResolvedLanguage = strFallbackLang;
    }

    if (m_strSkuId.isEmpty())
    {
        fail(tr("Nie udalo sie wybrac SKU jezykowego."));
        return;
    }

    emit sigStatus(tr("4/4 Generowanie oficjalnego linku pobierania (%1)...").arg(m_strResolvedLanguage));

    QUrl url(QStringLiteral("https://www.microsoft.com/software-download-connector/api/GetProductDownloadLinksBySku"));
    QUrlQuery q;
    q.addQueryItem(QStringLiteral("profile"), QString::fromLatin1(s_kConnectorProfile));
    q.addQueryItem(QStringLiteral("productEditionId"), QStringLiteral("undefined"));
    q.addQueryItem(QStringLiteral("SKU"), m_strSkuId);
    q.addQueryItem(QStringLiteral("friendlyFileName"), QStringLiteral("undefined"));
    q.addQueryItem(QStringLiteral("Locale"), QStringLiteral("en-US"));
    q.addQueryItem(QStringLiteral("sessionID"), m_strSessionId);
    url.setQuery(q);

    /* Download links: same-origin fetch/XHR context (the call Sentinel guards). */
    QNetworkRequest req(url);
    applyBrowserHeaders(req, "application/json,text/plain,*/*", "same-origin", "cors", "empty");
    req.setRawHeader("Referer", m_strPortalUrl.toUtf8());
    m_pReply = m_pNam->get(req);
    connect(m_pReply, &QNetworkReply::finished, this, &UIWindowsIsoResolver::sltLinksFinished);
}

void UIWindowsIsoResolver::sltLinksFinished()
{
    QNetworkReply *pReply = m_pReply;
    m_pReply = nullptr;
    if (!pReply || !m_fRunning)
    {
        if (pReply)
            pReply->deleteLater();
        return;
    }

    if (pReply->error() != QNetworkReply::NoError)
    {
        const QString strErr = pReply->errorString();
        pReply->deleteLater();
        fail(tr("Blad API Microsoft (linki): %1\nUzyj przycisku 'Otworz strone Microsoft' i wklej link recznie.")
                 .arg(strErr));
        return;
    }

    const QJsonObject root = parseMicrosoftJson(pReply->readAll());
    pReply->deleteLater();

    const QJsonArray options = root.value(QStringLiteral("ProductDownloadOptions")).toArray();
    QString strBestUri;
    for (const QJsonValue &v : options)
    {
        const QJsonObject o = v.toObject();
        const QString strUri = o.value(QStringLiteral("Uri")).toString();
        const int iType = o.value(QStringLiteral("DownloadType")).toInt();
        if (strUri.isEmpty())
            continue;
        if (strBestUri.isEmpty() || iType == 1) /* Prefer 64-bit ISO */
            strBestUri = strUri;
    }

    if (strBestUri.isEmpty())
    {
        const QJsonArray errors = root.value(QStringLiteral("Errors")).toArray();
        QString strApiErr;
        if (!errors.isEmpty())
            strApiErr = errors.at(0).toObject().value(QStringLiteral("Value")).toString();
        if (strApiErr.contains(QStringLiteral("Sentinel"), Qt::CaseInsensitive))
        {
            fail(tr("Microsoft Sentinel zablokowal automatyczne wygenerowanie linku spoza przegladarki.\n"
                    "Kliknij 'Otworz strone Microsoft', wygeneruj link w przegladarce i wklej go w pole 'Link z sesji'."));
        }
        else
        {
            fail(tr("Microsoft API nie zwrocilo linku pobierania.%1\n"
                    "Uzyj przycisku 'Otworz strone Microsoft' i wklej link recznie.")
                     .arg(strApiErr.isEmpty() ? QString() : QStringLiteral(" (%1)").arg(strApiErr)));
        }
        return;
    }

    m_fRunning = false;
    emit sigResolved(strBestUri, m_strResolvedLanguage);
}
