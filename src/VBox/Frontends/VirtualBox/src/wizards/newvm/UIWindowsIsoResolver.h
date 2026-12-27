/** @file
 * HevelVIRT Qt GUI - Official Microsoft software-download link resolver.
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

#ifndef FEQT_INCLUDED_SRC_wizards_newvm_UIWindowsIsoResolver_h
#define FEQT_INCLUDED_SRC_wizards_newvm_UIWindowsIsoResolver_h
#ifndef RT_WITHOUT_PRAGMA_ONCE
# pragma once
#endif

/* Qt includes: */
#include <QObject>
#include <QString>

/* Forward declarations: */
class QNetworkAccessManager;
class QNetworkReply;

/** Resolves a temporary official Microsoft HTTPS ISO link (never downloads the ISO itself). */
class UIWindowsIsoResolver : public QObject
{
    Q_OBJECT;

public:
    explicit UIWindowsIsoResolver(QObject *pParent = nullptr);
    ~UIWindowsIsoResolver() override;

    void resolve(const QString &strPortalUrl, const QString &strPreferredLanguage);
    void cancel();
    bool isRunning() const { return m_fRunning; }

signals:
    void sigStatus(const QString &strMessage);
    void sigResolved(const QString &strDownloadUrl, const QString &strResolvedLanguage);
    void sigFailed(const QString &strError);

private slots:
    void sltPortalPageFinished();
    void sltSessionTagFinished();
    void sltSkusFinished();
    void sltLinksFinished();

private:
    void fail(const QString &strError);
    void abortActiveReply();

    QNetworkAccessManager *m_pNam = nullptr;
    QNetworkReply *m_pReply = nullptr;
    QString m_strPortalUrl;
    QString m_strPreferredLanguage;
    QString m_strSessionId;
    QString m_strProductEditionId;
    QString m_strSkuId;
    QString m_strResolvedLanguage;
    bool m_fRunning = false;
};

#endif /* !FEQT_INCLUDED_SRC_wizards_newvm_UIWindowsIsoResolver_h */
