/** @file
 * HevelVIRT Qt GUI - Easy Install OS catalog declaration.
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

#ifndef FEQT_INCLUDED_SRC_wizards_newvm_UIEasyInstallCatalog_h
#define FEQT_INCLUDED_SRC_wizards_newvm_UIEasyInstallCatalog_h
#ifndef RT_WITHOUT_PRAGMA_ONCE
# pragma once
#endif

/* Qt includes: */
#include <QString>
#include <QStringList>
#include <QVector>

/** Supported OS families in the Easy Install catalog. */
enum class UIEasyInstallFamily
{
    Linux,
    Windows,
    MacOS
};

/** Metadata record for one downloadable OS image. */
struct UIEasyInstallEntry
{
    QString id;
    UIEasyInstallFamily family = UIEasyInstallFamily::Linux;
    QString name;
    QString subtitle;
    QString guestOsTypeId;
    QString fileName;
    QString downloadUrl;
    QString sha256SumsUrl;
    QString sha256Expected;
    QString signatureInfo;
    QStringList allowedHosts;
    QString sizeLabel;
    qint64 estimatedBytes = 0;
    int defaultRamMB = 4096;
    int defaultCpuCount = 2;
    int defaultDiskGB = 32;
    bool efi = true;
    bool tpm2 = false;
    bool supportsUnattended = false;
    bool requiresManualPortalUrl = false;
    QString portalUrl;
};

/** Read-only catalog and cache helpers for Easy Install. */
class UIEasyInstallCatalog
{
public:
    static QVector<UIEasyInstallEntry> entries();
    static QVector<UIEasyInstallEntry> entriesForFamily(UIEasyInstallFamily enmFamily);
    static QString cacheDirectory();
    static QString sanitizeFileName(const QString &strFileName);
    static QString localPathForEntry(const UIEasyInstallEntry &entry);
    static QString partPathForEntry(const UIEasyInstallEntry &entry);
    static bool isCached(const UIEasyInstallEntry &entry);
    static bool isHostAllowed(const QString &strHost, const QStringList &allowedHosts);
    static QString parseSha256ForFile(const QByteArray &data, const QString &strFileName);

    /** Cached Microsoft session links (valid 24 h) so the resolver/Sentinel is bypassed on reuse. */
    static QString readCachedSessionLink(const QString &strEntryId);
    static void saveCachedSessionLink(const QString &strEntryId, const QString &strUrl);
};

#endif /* !FEQT_INCLUDED_SRC_wizards_newvm_UIEasyInstallCatalog_h */
