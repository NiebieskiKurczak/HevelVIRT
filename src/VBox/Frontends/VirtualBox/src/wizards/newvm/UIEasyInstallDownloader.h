/** @file
 * HevelVIRT Qt GUI - Safe HTTPS ISO downloader with SHA-256 verification.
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

#ifndef FEQT_INCLUDED_SRC_wizards_newvm_UIEasyInstallDownloader_h
#define FEQT_INCLUDED_SRC_wizards_newvm_UIEasyInstallDownloader_h
#ifndef RT_WITHOUT_PRAGMA_ONCE
# pragma once
#endif

/* Qt includes: */
#include <QElapsedTimer>
#include <QFile>
#include <QObject>
#include <QStringList>
#include <QUrl>

/* Forward declarations: */
class QNetworkAccessManager;
class QNetworkReply;

/** Safe downloader: HTTPS only, strict redirect allowlist, .part atomic write, SHA-256 gate. */
class UIEasyInstallDownloader : public QObject
{
    Q_OBJECT;

public:
    enum class Stage
    {
        Idle,
        FetchingChecksum,
        CheckingTls,
        Downloading,
        Verifying,
        Done,
        Failed,
        Canceled
    };

    explicit UIEasyInstallDownloader(QObject *pParent = nullptr);
    ~UIEasyInstallDownloader() override;

    void startDownload(const QUrl &url,
                       const QString &strDestFilePath,
                       const QStringList &allowedHosts,
                       const QUrl &sha256SumsUrl = QUrl(),
                       const QString &strExpectedSha256 = QString(),
                       const QString &strChecksumFileName = QString());

    void cancel();
    bool isRunning() const;

signals:
    void sigStageChanged(UIEasyInstallDownloader::Stage enmStage, const QString &strMessage);
    void sigProgress(qint64 iReceived, qint64 iTotal, double dSpeedMBps);
    void sigCompleted(const QString &strFinalFilePath, const QString &strVerifiedSha256);
    void sigFailed(const QString &strError);
    void sigCanceled();

private slots:
    void sltChecksumFinished();
    void sltReadyRead();
    void sltDownloadProgress(qint64 iReceived, qint64 iTotal);
    void sltDownloadFinished();

private:
    bool validateUrl(const QUrl &url, QString *pstrError) const;
    void beginChecksumFetch();
    void beginFileDownload(const QUrl &url, int iRedirectCount);
    void verifyAndFinalize();
    void cleanupPartFile();
    void fail(const QString &strError, bool fRemovePart);

    QNetworkAccessManager *m_pNam;
    QNetworkReply *m_pReply;
    QFile m_partFile;
    QElapsedTimer m_speedTimer;

    QUrl m_targetUrl;
    QUrl m_sha256SumsUrl;
    QString m_strFinalPath;
    QString m_strPartPath;
    QString m_strExpectedSha256;
    QString m_strChecksumFileName;
    QStringList m_allowedHosts;
    qint64 m_iResumeOffset = 0;
    int m_iRedirectCount = 0;
    bool m_fRunning = false;
    bool m_fCancelRequested = false;
    bool m_fIgnoreWriteError = false;
};

#endif /* !FEQT_INCLUDED_SRC_wizards_newvm_UIEasyInstallDownloader_h */
