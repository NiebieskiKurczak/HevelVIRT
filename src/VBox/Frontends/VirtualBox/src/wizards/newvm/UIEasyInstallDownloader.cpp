/** @file
 * HevelVIRT Qt GUI - Safe HTTPS ISO downloader implementation.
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
#include <QCryptographicHash>
#include <QDir>
#include <QFileInfo>
#include <QNetworkAccessManager>
#include <QNetworkReply>
#include <QNetworkRequest>

/* GUI includes: */
#include "UIEasyInstallCatalog.h"
#include "UIEasyInstallDownloader.h"

static constexpr int s_kMaxRedirects = 8;
static constexpr qint64 s_kMaxChecksumBytes = 2 * 1024 * 1024;
static constexpr qint64 s_kHashChunkBytes = 4 * 1024 * 1024;

UIEasyInstallDownloader::UIEasyInstallDownloader(QObject *pParent /* = nullptr */)
    : QObject(pParent)
    , m_pNam(new QNetworkAccessManager(this))
    , m_pReply(nullptr)
{
}

UIEasyInstallDownloader::~UIEasyInstallDownloader()
{
    cancel();
}

bool UIEasyInstallDownloader::isRunning() const
{
    return m_fRunning;
}

bool UIEasyInstallDownloader::validateUrl(const QUrl &url, QString *pstrError) const
{
    if (!url.isValid() || url.isEmpty())
    {
        if (pstrError)
            *pstrError = tr("Nieprawidlowy adres URL.");
        return false;
    }
    if (url.scheme().toLower() != QStringLiteral("https"))
    {
        if (pstrError)
            *pstrError = tr("Dozwolony jest wylacznie szyfrowany protokol HTTPS (odrzucono: %1).").arg(url.scheme());
        return false;
    }
    if (!UIEasyInstallCatalog::isHostAllowed(url.host(), m_allowedHosts))
    {
        if (pstrError)
            *pstrError = tr("Domena '%1' nie znajduje sie na allowliscie oficjalnych zrodel.").arg(url.host());
        return false;
    }
    return true;
}

void UIEasyInstallDownloader::startDownload(const QUrl &url,
                                            const QString &strDestFilePath,
                                            const QStringList &allowedHosts,
                                            const QUrl &sha256SumsUrl /* = QUrl() */,
                                            const QString &strExpectedSha256 /* = QString() */,
                                            const QString &strChecksumFileName /* = QString() */)
{
    if (m_fRunning)
        return;

    m_targetUrl = url;
    m_sha256SumsUrl = sha256SumsUrl;
    m_strFinalPath = strDestFilePath;
    m_strPartPath = strDestFilePath + ".part";
    m_strExpectedSha256 = strExpectedSha256.trimmed().toLower();
    m_strChecksumFileName = strChecksumFileName.isEmpty()
                          ? QFileInfo(strDestFilePath).fileName()
                          : strChecksumFileName;
    m_allowedHosts = allowedHosts;
    m_iResumeOffset = 0;
    m_iRedirectCount = 0;
    m_fRunning = true;
    m_fCancelRequested = false;
    m_fIgnoreWriteError = false;

    QString strErr;
    if (!validateUrl(m_targetUrl, &strErr))
    {
        fail(strErr, false);
        return;
    }

    QDir().mkpath(QFileInfo(m_strFinalPath).absolutePath());

    if (m_strExpectedSha256.isEmpty() && m_sha256SumsUrl.isValid() && !m_sha256SumsUrl.isEmpty())
        beginChecksumFetch();
    else
        beginFileDownload(m_targetUrl, 0);
}

void UIEasyInstallDownloader::cancel()
{
    if (!m_fRunning)
        return;
    m_fCancelRequested = true;
    if (m_pReply)
    {
        m_pReply->disconnect(this);
        m_pReply->abort();
        m_pReply->deleteLater();
        m_pReply = nullptr;
    }
    if (m_partFile.isOpen())
        m_partFile.close();
    m_fRunning = false;
    emit sigStageChanged(Stage::Canceled, tr("Anulowano przez uzytkownika."));
    emit sigCanceled();
}

void UIEasyInstallDownloader::beginChecksumFetch()
{
    QString strErr;
    if (!validateUrl(m_sha256SumsUrl, &strErr))
    {
        fail(tr("Niebezpieczny URL pliku SHA256SUMS: %1").arg(strErr), false);
        return;
    }

    emit sigStageChanged(Stage::FetchingChecksum, tr("Pobieranie oficjalnej sumy kontrolnej SHA-256..."));

    QNetworkRequest req(m_sha256SumsUrl);
    req.setAttribute(QNetworkRequest::RedirectPolicyAttribute, QNetworkRequest::ManualRedirectPolicy);
    req.setRawHeader("User-Agent", "HevelVIRT-EasyInstall/1.0");

    m_pReply = m_pNam->get(req);
    connect(m_pReply, &QNetworkReply::finished, this, &UIEasyInstallDownloader::sltChecksumFinished);
}

void UIEasyInstallDownloader::sltChecksumFinished()
{
    QNetworkReply *pReply = m_pReply;
    m_pReply = nullptr;
    if (!pReply || m_fCancelRequested)
    {
        if (pReply)
            pReply->deleteLater();
        return;
    }

    const int iStatus = pReply->attribute(QNetworkRequest::HttpStatusCodeAttribute).toInt();
    if (iStatus >= 300 && iStatus < 400)
    {
        const QUrl redirectTarget = pReply->url().resolved(
            pReply->attribute(QNetworkRequest::RedirectionTargetAttribute).toUrl());
        pReply->deleteLater();
        ++m_iRedirectCount;
        if (m_iRedirectCount > s_kMaxRedirects)
        {
            fail(tr("Przekroczono limit przekierowan podczas pobierania SHA256SUMS."), false);
            return;
        }
        m_sha256SumsUrl = redirectTarget;
        beginChecksumFetch();
        return;
    }

    if (pReply->error() != QNetworkReply::NoError)
    {
        const QString strErr = pReply->errorString();
        pReply->deleteLater();
        fail(tr("Nie udalo sie pobrac oficjalnego pliku SHA256SUMS: %1").arg(strErr), false);
        return;
    }

    const QByteArray data = pReply->read(s_kMaxChecksumBytes + 1);
    pReply->deleteLater();
    if (data.size() > s_kMaxChecksumBytes)
    {
        fail(tr("Plik SHA256SUMS jest podejrzanie duzy (>2 MB) — przerwano."), false);
        return;
    }

    const QString strHash = UIEasyInstallCatalog::parseSha256ForFile(data, m_strChecksumFileName);
    if (strHash.isEmpty())
    {
        fail(tr("Nie znaleziono sumy SHA-256 dla pliku '%1' w oficjalnym manifescie.").arg(m_strChecksumFileName), false);
        return;
    }

    m_strExpectedSha256 = strHash;
    m_iRedirectCount = 0;
    beginFileDownload(m_targetUrl, 0);
}

void UIEasyInstallDownloader::beginFileDownload(const QUrl &url, int iRedirectCount)
{
    QString strErr;
    if (!validateUrl(url, &strErr))
    {
        fail(tr("Zablokowano polaczenie/przekierowanie: %1").arg(strErr), false);
        return;
    }
    if (iRedirectCount > s_kMaxRedirects)
    {
        fail(tr("Przekroczono maksymalna liczbe przekierowan (%1).").arg(s_kMaxRedirects), false);
        return;
    }

    m_iRedirectCount = iRedirectCount;
    emit sigStageChanged(Stage::CheckingTls, tr("Weryfikacja TLS i domeny %1...").arg(url.host()));

    QFileInfo fi(m_strPartPath);
    m_iResumeOffset = (fi.exists() && fi.size() > 0) ? fi.size() : 0;

    QNetworkRequest req(url);
    req.setAttribute(QNetworkRequest::RedirectPolicyAttribute, QNetworkRequest::ManualRedirectPolicy);
    req.setRawHeader("User-Agent", "HevelVIRT-EasyInstall/1.0");
    if (m_iResumeOffset > 0)
        req.setRawHeader("Range", QByteArray("bytes=") + QByteArray::number(m_iResumeOffset) + "-");

    m_speedTimer.restart();
    m_pReply = m_pNam->get(req);
    connect(m_pReply, &QNetworkReply::readyRead, this, &UIEasyInstallDownloader::sltReadyRead);
    connect(m_pReply, &QNetworkReply::downloadProgress, this, &UIEasyInstallDownloader::sltDownloadProgress);
    connect(m_pReply, &QNetworkReply::finished, this, &UIEasyInstallDownloader::sltDownloadFinished);
}

void UIEasyInstallDownloader::sltReadyRead()
{
    if (!m_pReply || m_fCancelRequested || m_fIgnoreWriteError)
        return;

    const int iStatus = m_pReply->attribute(QNetworkRequest::HttpStatusCodeAttribute).toInt();
    if (iStatus >= 300 && iStatus < 400)
        return; /* Do not write redirect bodies to .part */

    if (!m_partFile.isOpen())
    {
        m_partFile.setFileName(m_strPartPath);
        QIODevice::OpenMode mode = QIODevice::WriteOnly;
        if (iStatus == 206 && m_iResumeOffset > 0)
            mode |= QIODevice::Append;
        else
            m_iResumeOffset = 0;

        if (!m_partFile.open(mode))
        {
            m_fIgnoreWriteError = true;
            fail(tr("Nie mozna zapisac pliku tymczasowego: %1").arg(m_partFile.errorString()), false);
            return;
        }
        emit sigStageChanged(Stage::Downloading, tr("Pobieranie obrazu do pliku .part..."));
    }

    const QByteArray chunk = m_pReply->readAll();
    if (!chunk.isEmpty() && m_partFile.write(chunk) != chunk.size())
    {
        m_fIgnoreWriteError = true;
        fail(tr("Blad zapisu na dysk: %1").arg(m_partFile.errorString()), false);
    }
}

void UIEasyInstallDownloader::sltDownloadProgress(qint64 iReceived, qint64 iTotal)
{
    if (!m_fRunning || m_fCancelRequested)
        return;
    const qint64 iTotalAdjusted = (iTotal > 0) ? (iTotal + m_iResumeOffset) : -1;
    const qint64 iReceivedAdjusted = iReceived + m_iResumeOffset;
    const double dSec = qMax(0.05, m_speedTimer.elapsed() / 1000.0);
    const double dSpeedMBps = (iReceived / (1024.0 * 1024.0)) / dSec;
    emit sigProgress(iReceivedAdjusted, iTotalAdjusted, dSpeedMBps);
}

void UIEasyInstallDownloader::sltDownloadFinished()
{
    QNetworkReply *pReply = m_pReply;
    m_pReply = nullptr;
    if (!pReply || m_fCancelRequested || m_fIgnoreWriteError)
    {
        if (pReply)
            pReply->deleteLater();
        return;
    }

    const int iStatus = pReply->attribute(QNetworkRequest::HttpStatusCodeAttribute).toInt();
    if (iStatus >= 300 && iStatus < 400)
    {
        const QUrl redirectTarget = pReply->url().resolved(
            pReply->attribute(QNetworkRequest::RedirectionTargetAttribute).toUrl());
        pReply->deleteLater();
        if (m_partFile.isOpen())
            m_partFile.close();
        beginFileDownload(redirectTarget, m_iRedirectCount + 1);
        return;
    }

    if (pReply->error() != QNetworkReply::NoError)
    {
        const QString strErr = pReply->errorString();
        pReply->deleteLater();
        if (m_partFile.isOpen())
            m_partFile.close();
        fail(tr("Blad pobierania: %1").arg(strErr), false);
        return;
    }

    /* Flush any trailing bytes. */
    sltReadyRead();
    pReply->deleteLater();
    if (m_partFile.isOpen())
    {
        m_partFile.flush();
        m_partFile.close();
    }

    verifyAndFinalize();
}

void UIEasyInstallDownloader::verifyAndFinalize()
{
    emit sigStageChanged(Stage::Verifying, tr("Strumieniowa weryfikacja sumy SHA-256..."));

    QFile file(m_strPartPath);
    if (!file.open(QIODevice::ReadOnly))
    {
        fail(tr("Nie mozna otworzyc pliku tymczasowego do weryfikacji: %1").arg(file.errorString()), false);
        return;
    }

    QCryptographicHash hasher(QCryptographicHash::Sha256);
    while (!file.atEnd())
    {
        const QByteArray buf = file.read(s_kHashChunkBytes);
        if (buf.isEmpty() && file.error() != QFile::NoError)
        {
            file.close();
            fail(tr("Blad odczytu podczas liczenia SHA-256."), true);
            return;
        }
        hasher.addData(buf);
    }
    file.close();

    const QString strActual = QString::fromLatin1(hasher.result().toHex()).toLower();
    if (!m_strExpectedSha256.isEmpty() && strActual != m_strExpectedSha256)
    {
        fail(tr("Niezgodnosc sumy SHA-256!\nOczekiwano: %1\nOtrzymano: %2\n\nPlik .part zostal usuniety.")
             .arg(m_strExpectedSha256, strActual), true);
        return;
    }

    if (QFile::exists(m_strFinalPath))
        QFile::remove(m_strFinalPath);

    if (!QFile::rename(m_strPartPath, m_strFinalPath))
    {
        fail(tr("Nie udalo sie przeniesc zweryfikowanego obrazu do cache."), false);
        return;
    }

    m_fRunning = false;
    emit sigStageChanged(Stage::Done, tr("Obraz zweryfikowany i zapisany w cache."));
    emit sigCompleted(m_strFinalPath, strActual);
}

void UIEasyInstallDownloader::cleanupPartFile()
{
    if (m_partFile.isOpen())
        m_partFile.close();
    if (!m_strPartPath.isEmpty() && QFile::exists(m_strPartPath))
        QFile::remove(m_strPartPath);
}

void UIEasyInstallDownloader::fail(const QString &strError, bool fRemovePart)
{
    if (m_pReply)
    {
        m_pReply->disconnect(this);
        m_pReply->abort();
        m_pReply->deleteLater();
        m_pReply = nullptr;
    }
    if (fRemovePart)
        cleanupPartFile();
    else if (m_partFile.isOpen())
        m_partFile.close();

    m_fRunning = false;
    emit sigStageChanged(Stage::Failed, strError);
    emit sigFailed(strError);
}
