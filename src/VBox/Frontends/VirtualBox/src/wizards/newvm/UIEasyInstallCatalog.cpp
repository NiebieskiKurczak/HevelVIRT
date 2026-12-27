/** @file
 * HevelVIRT Qt GUI - Easy Install OS catalog implementation.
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
#include <QDateTime>
#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QRegularExpression>
#include <QStandardPaths>

/* GUI includes: */
#include "UIEasyInstallCatalog.h"

/* Microsoft session links stay valid for about 24 h; caching them avoids re-hitting Sentinel. */
static const qint64 s_kSessionLinkTtlSec = 24LL * 60LL * 60LL;
static const int s_kSessionLinksMaxBytes = 64 * 1024;

/** Path of the plain-text session-link cache (one entry per line: id\turl\tepoch). */
static QString sessionLinksFilePath()
{
    return QDir(UIEasyInstallCatalog::cacheDirectory()).filePath(QStringLiteral("session-links.txt"));
}

QVector<UIEasyInstallEntry> UIEasyInstallCatalog::entries()
{
    QVector<UIEasyInstallEntry> list;

    /* Linux distributions (direct HTTPS + official SHA-256 sums): */
    {
        UIEasyInstallEntry e;
        e.id = "alpine-321";
        e.family = UIEasyInstallFamily::Linux;
        e.name = "Alpine Linux 3.21";
        e.subtitle = "Minimalny · idealny do szybkich testow KVM";
        e.guestOsTypeId = "Linux26_64";
        e.fileName = "alpine-virt-3.21.3-x86_64.iso";
        e.downloadUrl = "https://dl-cdn.alpinelinux.org/alpine/v3.21/releases/x86_64/alpine-virt-3.21.3-x86_64.iso";
        e.sha256SumsUrl = "https://dl-cdn.alpinelinux.org/alpine/v3.21/releases/x86_64/alpine-virt-3.21.3-x86_64.iso.sha256";
        e.signatureInfo = ".sha256 (oficjalny)";
        e.allowedHosts = QStringList() << "dl-cdn.alpinelinux.org";
        e.sizeLabel = "62 MB";
        e.estimatedBytes = 65LL * 1024 * 1024;
        e.defaultRamMB = 1024;
        e.defaultCpuCount = 2;
        e.defaultDiskGB = 8;
        e.efi = true;
        e.supportsUnattended = false;
        list.append(e);
    }
    {
        UIEasyInstallEntry e;
        e.id = "ubuntu-2404-server";
        e.family = UIEasyInstallFamily::Linux;
        e.name = "Ubuntu 24.04.2 LTS Server";
        e.subtitle = "amd64 · dlugie wsparcie · Unattended";
        e.guestOsTypeId = "Ubuntu_64";
        e.fileName = "ubuntu-24.04.2-live-server-amd64.iso";
        e.downloadUrl = "https://releases.ubuntu.com/24.04.2/ubuntu-24.04.2-live-server-amd64.iso";
        e.sha256SumsUrl = "https://releases.ubuntu.com/24.04.2/SHA256SUMS";
        e.signatureInfo = "SHA256SUMS (releases.ubuntu.com)";
        e.allowedHosts = QStringList() << "releases.ubuntu.com";
        e.sizeLabel = "3.0 GB";
        e.estimatedBytes = 3150LL * 1024 * 1024;
        e.defaultRamMB = 4096;
        e.defaultCpuCount = 2;
        e.defaultDiskGB = 32;
        e.efi = true;
        e.supportsUnattended = true;
        list.append(e);
    }
    {
        UIEasyInstallEntry e;
        e.id = "debian-12-netinst";
        e.family = UIEasyInstallFamily::Linux;
        e.name = "Debian 12 (Bookworm)";
        e.subtitle = "Stabilny netinst · amd64 · Preseed";
        e.guestOsTypeId = "Debian_64";
        e.fileName = "debian-12.10.0-amd64-netinst.iso";
        e.downloadUrl = "https://cdimage.debian.org/debian-cd/current/amd64/iso-cd/debian-12.10.0-amd64-netinst.iso";
        e.sha256SumsUrl = "https://cdimage.debian.org/debian-cd/current/amd64/iso-cd/SHA256SUMS";
        e.signatureInfo = "SHA256SUMS (cdimage.debian.org)";
        e.allowedHosts = QStringList() << "cdimage.debian.org" << "laotzu.ftp.acc.umu.se" << "chuangtzu.ftp.acc.umu.se";
        e.sizeLabel = "630 MB";
        e.estimatedBytes = 660LL * 1024 * 1024;
        e.defaultRamMB = 2048;
        e.defaultCpuCount = 2;
        e.defaultDiskGB = 24;
        e.efi = true;
        e.supportsUnattended = true;
        list.append(e);
    }
    {
        UIEasyInstallEntry e;
        e.id = "arch-latest";
        e.family = UIEasyInstallFamily::Linux;
        e.name = "Arch Linux";
        e.subtitle = "Rolling release · amd64";
        e.guestOsTypeId = "ArchLinux_64";
        e.fileName = "archlinux-x86_64.iso";
        e.downloadUrl = "https://geo.mirror.pkgbuild.com/iso/latest/archlinux-x86_64.iso";
        e.sha256SumsUrl = "https://archlinux.org/iso/latest/sha256sums.txt";
        e.signatureInfo = "sha256sums.txt (archlinux.org)";
        e.allowedHosts = QStringList() << "geo.mirror.pkgbuild.com" << "mirror.pkgbuild.com" << "archlinux.org";
        e.sizeLabel = "1.2 GB";
        e.estimatedBytes = 1250LL * 1024 * 1024;
        e.defaultRamMB = 4096;
        e.defaultCpuCount = 2;
        e.defaultDiskGB = 32;
        e.efi = true;
        e.supportsUnattended = false;
        list.append(e);
    }
    {
        UIEasyInstallEntry e;
        e.id = "fedora-42";
        e.family = UIEasyInstallFamily::Linux;
        e.name = "Fedora Workstation 42";
        e.subtitle = "x86_64 · Kickstart · GNOME";
        e.guestOsTypeId = "Fedora_64";
        e.fileName = "Fedora-Workstation-Live-42-1.1.x86_64.iso";
        e.downloadUrl = "https://download.fedoraproject.org/pub/fedora/linux/releases/42/Workstation/x86_64/iso/Fedora-Workstation-Live-42-1.1.x86_64.iso";
        e.sha256SumsUrl = "https://download.fedoraproject.org/pub/fedora/linux/releases/42/Workstation/x86_64/iso/Fedora-Workstation-42-1.1-x86_64-CHECKSUM";
        e.signatureInfo = "CHECKSUM (fedoraproject.org)";
        e.allowedHosts = QStringList() << "download.fedoraproject.org" << "download-ib01.fedoraproject.org" << "mirror.math.princeton.edu";
        e.sizeLabel = "2.3 GB";
        e.estimatedBytes = 2400LL * 1024 * 1024;
        e.defaultRamMB = 4096;
        e.defaultCpuCount = 4;
        e.defaultDiskGB = 40;
        e.efi = true;
        e.supportsUnattended = true;
        list.append(e);
    }
    {
        UIEasyInstallEntry e;
        e.id = "opensuse-tw";
        e.family = UIEasyInstallFamily::Linux;
        e.name = "openSUSE Tumbleweed";
        e.subtitle = "Rolling · x86_64 · YaST";
        e.guestOsTypeId = "OpenSUSE_64";
        e.fileName = "openSUSE-Tumbleweed-DVD-x86_64-Current.iso";
        e.downloadUrl = "https://download.opensuse.org/tumbleweed/iso/openSUSE-Tumbleweed-DVD-x86_64-Current.iso";
        e.sha256SumsUrl = "https://download.opensuse.org/tumbleweed/iso/openSUSE-Tumbleweed-DVD-x86_64-Current.iso.sha256";
        e.signatureInfo = ".sha256 (opensuse.org)";
        e.allowedHosts = QStringList() << "download.opensuse.org" << "ftp.gwdg.de" << "mirror.opensuse.org";
        e.sizeLabel = "4.3 GB";
        e.estimatedBytes = 4600LL * 1024 * 1024;
        e.defaultRamMB = 4096;
        e.defaultCpuCount = 2;
        e.defaultDiskGB = 40;
        e.efi = true;
        e.supportsUnattended = true;
        list.append(e);
    }

    /* Windows entries (official Microsoft HTTPS allowlist): */
    {
        UIEasyInstallEntry e;
        e.id = "win11-24h2";
        e.family = UIEasyInstallFamily::Windows;
        e.name = "Windows 11 (24H2)";
        e.subtitle = "x64 · wymaga UEFI + TPM 2.0";
        e.guestOsTypeId = "Windows11_64";
        e.fileName = "Win11_24H2_x64.iso";
        e.downloadUrl = QString();
        e.portalUrl = "https://www.microsoft.com/software-download/windows11";
        e.signatureInfo = "Microsoft SHA-256";
        e.allowedHosts = QStringList() << "software.download.microsoft.com" << "software.download.prss.microsoft.com" << "software-static.download.prss.microsoft.com" << "download.prss.microsoft.com";
        e.sizeLabel = "5.4 GB";
        e.estimatedBytes = 5800LL * 1024 * 1024;
        e.defaultRamMB = 8192;
        e.defaultCpuCount = 4;
        e.defaultDiskGB = 64;
        e.efi = true;
        e.tpm2 = true;
        e.supportsUnattended = true;
        e.requiresManualPortalUrl = true;
        list.append(e);
    }
    {
        UIEasyInstallEntry e;
        e.id = "win10-22h2";
        e.family = UIEasyInstallFamily::Windows;
        e.name = "Windows 10 (22H2)";
        e.subtitle = "x64 · profil UEFI / BIOS";
        e.guestOsTypeId = "Windows10_64";
        e.fileName = "Win10_22H2_x64.iso";
        e.downloadUrl = QString();
        e.portalUrl = "https://www.microsoft.com/software-download/windows10ISO";
        e.signatureInfo = "Microsoft SHA-256";
        e.allowedHosts = QStringList() << "software.download.microsoft.com" << "software.download.prss.microsoft.com" << "software-static.download.prss.microsoft.com" << "download.prss.microsoft.com";
        e.sizeLabel = "5.7 GB";
        e.estimatedBytes = 6100LL * 1024 * 1024;
        e.defaultRamMB = 4096;
        e.defaultCpuCount = 2;
        e.defaultDiskGB = 48;
        e.efi = true;
        e.supportsUnattended = true;
        e.requiresManualPortalUrl = true;
        list.append(e);
    }
    {
        UIEasyInstallEntry e;
        e.id = "win-server-2025";
        e.family = UIEasyInstallFamily::Windows;
        e.name = "Windows Server 2025";
        e.subtitle = "Evaluation · x64 · 180 dni";
        e.guestOsTypeId = "Windows2025_64";
        e.fileName = "SERVER_EVAL_x64FRE_en-us.iso";
        e.downloadUrl = QString();
        e.portalUrl = "https://www.microsoft.com/en-us/evalcenter/evaluate-windows-server-2025";
        e.signatureInfo = "Microsoft Eval Center";
        /* download.microsoft.com serves the Eval Center ISOs directly. */
        e.allowedHosts = QStringList() << "software-static.download.prss.microsoft.com" << "software.download.prss.microsoft.com" << "download.prss.microsoft.com" << "software.download.microsoft.com" << "download.microsoft.com";
        e.sizeLabel = "4.9 GB";
        e.estimatedBytes = 5200LL * 1024 * 1024;
        e.defaultRamMB = 8192;
        e.defaultCpuCount = 4;
        e.defaultDiskGB = 64;
        e.efi = true;
        e.tpm2 = true;
        e.supportsUnattended = true;
        e.requiresManualPortalUrl = true;
        list.append(e);
    }

    return list;
}

QVector<UIEasyInstallEntry> UIEasyInstallCatalog::entriesForFamily(UIEasyInstallFamily enmFamily)
{
    QVector<UIEasyInstallEntry> out;
    const QVector<UIEasyInstallEntry> all = entries();
    for (const UIEasyInstallEntry &e : all)
    {
        if (e.family == enmFamily)
            out.append(e);
    }
    return out;
}

QString UIEasyInstallCatalog::cacheDirectory()
{
    const QString strBase = QStandardPaths::writableLocation(QStandardPaths::GenericCacheLocation);
    const QString strPath = QDir(strBase.isEmpty() ? QDir::homePath() + "/.cache" : strBase).filePath("hevelvirt/isos");
    QDir().mkpath(strPath);
    return strPath;
}

QString UIEasyInstallCatalog::sanitizeFileName(const QString &strFileName)
{
    QString strClean = QFileInfo(strFileName).fileName();
    strClean.replace(QRegularExpression("[^A-Za-z0-9._-]"), "_");
    if (strClean.isEmpty() || strClean == "." || strClean == ".." || strClean.contains(".."))
        return QStringLiteral("image.iso");
    return strClean;
}

QString UIEasyInstallCatalog::localPathForEntry(const UIEasyInstallEntry &entry)
{
    return QDir(cacheDirectory()).filePath(sanitizeFileName(entry.fileName));
}

QString UIEasyInstallCatalog::partPathForEntry(const UIEasyInstallEntry &entry)
{
    return localPathForEntry(entry) + ".part";
}

bool UIEasyInstallCatalog::isCached(const UIEasyInstallEntry &entry)
{
    const QFileInfo fi(localPathForEntry(entry));
    return fi.exists() && fi.isFile() && fi.size() > 1024;
}

bool UIEasyInstallCatalog::isHostAllowed(const QString &strHost, const QStringList &allowedHosts)
{
    const QString strNormalized = strHost.trimmed().toLower();
    if (strNormalized.isEmpty())
        return false;
    for (const QString &strAllowedRaw : allowedHosts)
    {
        const QString strAllowed = strAllowedRaw.trimmed().toLower();
        if (strAllowed.isEmpty())
            continue;
        if (strNormalized == strAllowed)
            return true;
        if (strNormalized.endsWith("." + strAllowed))
            return true;
    }
    return false;
}

QString UIEasyInstallCatalog::readCachedSessionLink(const QString &strEntryId)
{
    if (strEntryId.isEmpty())
        return QString();

    QFile file(sessionLinksFilePath());
    if (!file.open(QIODevice::ReadOnly))
        return QString();
    const QByteArray data = file.read(s_kSessionLinksMaxBytes);
    file.close();

    const qint64 nowSec = QDateTime::currentSecsSinceEpoch();
    const QList<QByteArray> lines = data.split('\n');
    for (const QByteArray &line : lines)
    {
        const QList<QByteArray> parts = line.split('\t');
        if (parts.size() != 3 || parts.at(0) != strEntryId.toUtf8())
            continue;
        const qint64 savedSec = parts.at(2).toLongLong();
        if (savedSec <= 0 || nowSec - savedSec > s_kSessionLinkTtlSec || savedSec > nowSec)
            continue;
        const QString strUrl = QString::fromUtf8(parts.at(1));
        if (!strUrl.isEmpty())
            return strUrl;
    }
    return QString();
}

void UIEasyInstallCatalog::saveCachedSessionLink(const QString &strEntryId, const QString &strUrl)
{
    if (strEntryId.isEmpty() || strUrl.isEmpty())
        return;

    QFile file(sessionLinksFilePath());
    QByteArray data;
    if (file.open(QIODevice::ReadOnly))
    {
        data = file.read(s_kSessionLinksMaxBytes);
        file.close();

        /* Drop any stale entry for the same id, keep everything else. */
        const QList<QByteArray> lines = data.split('\n');
        QList<QByteArray> kept;
        for (const QByteArray &line : lines)
        {
            if (line.isEmpty())
                continue;
            const QList<QByteArray> parts = line.split('\t');
            if (parts.size() == 3 && parts.at(0) == strEntryId.toUtf8())
                continue;
            kept.append(line);
        }
        data = kept.join('\n');
        if (!data.isEmpty())
            data += '\n';
    }

    data += strEntryId.toUtf8() + '\t' + strUrl.toUtf8() + '\t'
            + QByteArray::number(QDateTime::currentSecsSinceEpoch()) + '\n';

    if (file.open(QIODevice::WriteOnly))
    {
        file.write(data);
        file.close();
    }
}

QString UIEasyInstallCatalog::parseSha256ForFile(const QByteArray &data, const QString &strFileName)
{
    const QString strTarget = sanitizeFileName(strFileName);
    const QString strText = QString::fromUtf8(data);
    const QStringList lines = strText.split('\n', Qt::SkipEmptyParts);

    static const QRegularExpression reStandard("^\\s*([0-9a-fA-F]{64})\\s+[* ]?([^\\s]+)\\s*$");
    static const QRegularExpression reBsd("^\\s*SHA256\\s*\\(([^)]+)\\)\\s*=\\s*([0-9a-fA-F]{64})\\s*$");

    for (const QString &strLine : lines)
    {
        const QRegularExpressionMatch m1 = reStandard.match(strLine);
        if (m1.hasMatch())
        {
            const QString strHash = m1.captured(1).toLower();
            const QString strListed = QFileInfo(m1.captured(2)).fileName();
            if (lines.size() == 1 || strListed == strTarget)
                return strHash;
        }
        const QRegularExpressionMatch m2 = reBsd.match(strLine);
        if (m2.hasMatch())
        {
            const QString strListed = QFileInfo(m2.captured(1)).fileName();
            if (strListed == strTarget)
                return m2.captured(2).toLower();
        }
    }
    return QString();
}
