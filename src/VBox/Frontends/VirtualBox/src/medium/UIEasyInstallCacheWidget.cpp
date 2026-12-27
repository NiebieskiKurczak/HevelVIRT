/** @file
 * HevelVIRT Qt GUI - Cached Easy Install ISO manager widget implementation.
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
#include <QDesktopServices>
#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QHBoxLayout>
#include <QHeaderView>
#include <QLabel>
#include <QMessageBox>
#include <QPushButton>
#include <QSet>
#include <QTreeWidget>
#include <QUrl>
#include <QVBoxLayout>

/* GUI includes: */
#include "UIEasyInstallCacheWidget.h"
#include "UIEasyInstallCatalog.h"
#include "UIGlobalSession.h"

/* COM includes: */
#include "CMedium.h"
#include "CVirtualBox.h"

UIEasyInstallCacheWidget::UIEasyInstallCacheWidget(QWidget *pParent /* = nullptr */)
    : QWidget(pParent)
{
    QVBoxLayout *pMain = new QVBoxLayout(this);
    pMain->setSpacing(8);

    /* Top summary + toolbar row: */
    QHBoxLayout *pTopRow = new QHBoxLayout();
    m_pSummaryLabel = new QLabel(this);
    m_pSummaryLabel->setWordWrap(true);
    pTopRow->addWidget(m_pSummaryLabel, 1);

    m_pBtnRefresh = new QPushButton(tr("Odswiez"), this);
    m_pBtnOpenFolder = new QPushButton(tr("Otworz folder"), this);
    m_pBtnClearParts = new QPushButton(tr("Wyczysc .part"), this);
    m_pBtnDelete = new QPushButton(tr("Usun zaznaczony"), this);
    m_pBtnDelete->setEnabled(false);

    connect(m_pBtnRefresh, &QPushButton::clicked, this, &UIEasyInstallCacheWidget::refresh);
    connect(m_pBtnOpenFolder, &QPushButton::clicked, this, &UIEasyInstallCacheWidget::sltOpenFolder);
    connect(m_pBtnClearParts, &QPushButton::clicked, this, &UIEasyInstallCacheWidget::sltClearPartFiles);
    connect(m_pBtnDelete, &QPushButton::clicked, this, &UIEasyInstallCacheWidget::sltDeleteSelected);

    pTopRow->addWidget(m_pBtnRefresh);
    pTopRow->addWidget(m_pBtnOpenFolder);
    pTopRow->addWidget(m_pBtnClearParts);
    pTopRow->addWidget(m_pBtnDelete);
    pMain->addLayout(pTopRow);

    /* File table: */
    m_pTree = new QTreeWidget(this);
    m_pTree->setRootIsDecorated(false);
    m_pTree->setAlternatingRowColors(true);
    m_pTree->setSortingEnabled(true);
    m_pTree->setSelectionMode(QAbstractItemView::SingleSelection);
    m_pTree->setHeaderLabels({
        tr("Nazwa pliku"),
        tr("Typ"),
        tr("Rozmiar"),
        tr("Zmodyfikowano"),
        tr("Status")
    });
    m_pTree->header()->setSectionResizeMode(0, QHeaderView::Stretch);
    m_pTree->header()->setSectionResizeMode(1, QHeaderView::ResizeToContents);
    m_pTree->header()->setSectionResizeMode(2, QHeaderView::ResizeToContents);
    m_pTree->header()->setSectionResizeMode(3, QHeaderView::ResizeToContents);
    m_pTree->header()->setSectionResizeMode(4, QHeaderView::ResizeToContents);
    connect(m_pTree, &QTreeWidget::itemSelectionChanged,
            this, &UIEasyInstallCacheWidget::sltSelectionChanged);
    pMain->addWidget(m_pTree, 1);

    refresh();
}

QString UIEasyInstallCacheWidget::formatBytes(qint64 cbSize)
{
    if (cbSize >= 1024LL * 1024 * 1024)
        return QStringLiteral("%1 GB").arg(cbSize / (1024.0 * 1024.0 * 1024.0), 0, 'f', 2);
    if (cbSize >= 1024LL * 1024)
        return QStringLiteral("%1 MB").arg(cbSize / (1024.0 * 1024.0), 0, 'f', 1);
    if (cbSize >= 1024LL)
        return QStringLiteral("%1 KB").arg(cbSize / 1024.0, 0, 'f', 1);
    return QStringLiteral("%1 B").arg(cbSize);
}

void UIEasyInstallCacheWidget::refresh()
{
    const QString strDirPath = UIEasyInstallCatalog::cacheDirectory();
    QDir dir(strDirPath);
    const QFileInfoList files = dir.entryInfoList(QDir::Files | QDir::NoDotAndDotDot, QDir::Name);

    /* Collect DVD media paths currently registered in VirtualBox: */
    QSet<QString> registeredPaths;
    if (gpGlobalSession && gpGlobalSession->virtualBox().isNotNull())
    {
        const QVector<CMedium> dvds = gpGlobalSession->virtualBox().GetDVDImages();
        for (const CMedium &m : dvds)
        {
            if (m.isNotNull())
                registeredPaths.insert(QFileInfo(m.GetLocation()).absoluteFilePath());
        }
    }

    m_pTree->clear();
    qint64 cbTotal = 0;
    int cPartFiles = 0;

    for (const QFileInfo &fi : files)
    {
        const bool fIsPart = fi.fileName().endsWith(QStringLiteral(".part"), Qt::CaseInsensitive);
        const bool fIsIso = fi.fileName().endsWith(QStringLiteral(".iso"), Qt::CaseInsensitive);
        if (!fIsPart && !fIsIso)
            continue;

        cbTotal += fi.size();
        if (fIsPart)
            ++cPartFiles;

        const bool fInUse = registeredPaths.contains(fi.absoluteFilePath());
        QString strType = fIsPart ? tr("Tymczasowy (.part)") : tr("Obraz ISO");
        QString strStatus = fIsPart
                          ? tr("Niedokonczony")
                          : (fInUse ? tr("Zarejestrowany w VM") : tr("Nieuzywany"));

        QTreeWidgetItem *pItem = new QTreeWidgetItem(m_pTree);
        pItem->setText(0, fi.fileName());
        pItem->setText(1, strType);
        pItem->setText(2, formatBytes(fi.size()));
        pItem->setText(3, fi.lastModified().toString(QStringLiteral("yyyy-MM-dd HH:mm")));
        pItem->setText(4, strStatus);
        pItem->setData(0, Qt::UserRole, fi.absoluteFilePath());
        pItem->setData(0, Qt::UserRole + 1, fInUse);
    }

    m_pSummaryLabel->setText(
        tr("Cache: %1   ·   %2 plik(ow)   ·   %3")
            .arg(strDirPath)
            .arg(m_pTree->topLevelItemCount())
            .arg(formatBytes(cbTotal)));
    m_pBtnClearParts->setEnabled(cPartFiles > 0);
    sltSelectionChanged();
}

void UIEasyInstallCacheWidget::sltSelectionChanged()
{
    m_pBtnDelete->setEnabled(m_pTree->currentItem() != nullptr);
}

void UIEasyInstallCacheWidget::sltOpenFolder()
{
    QDesktopServices::openUrl(QUrl::fromLocalFile(UIEasyInstallCatalog::cacheDirectory()));
}

void UIEasyInstallCacheWidget::sltDeleteSelected()
{
    QTreeWidgetItem *pItem = m_pTree->currentItem();
    if (!pItem)
        return;

    const QString strPath = pItem->data(0, Qt::UserRole).toString();
    const bool fInUse = pItem->data(0, Qt::UserRole + 1).toBool();
    const QString strName = QFileInfo(strPath).fileName();

    QString strMsg = tr("Czy na pewno usunac plik z cache?\n\n%1").arg(strName);
    if (fInUse)
        strMsg += tr("\n\nUwaga: ten obraz jest zarejestrowany w co najmniej jednej VM. "
                     "Usuniecie pliku moze spowodowac ostrzezenie przy jej starcie.");

    if (QMessageBox::question(this, tr("Usun plik z cache"), strMsg,
                              QMessageBox::Yes | QMessageBox::No, QMessageBox::No) != QMessageBox::Yes)
        return;

    if (!QFile::remove(strPath))
    {
        QMessageBox::warning(this, tr("Blad usuwania"),
                             tr("Nie udalo sie usunac pliku:\n%1").arg(strPath));
    }
    refresh();
}

void UIEasyInstallCacheWidget::sltClearPartFiles()
{
    QDir dir(UIEasyInstallCatalog::cacheDirectory());
    const QFileInfoList files = dir.entryInfoList(QStringList() << "*.part", QDir::Files | QDir::NoDotAndDotDot);
    if (files.isEmpty())
        return;

    if (QMessageBox::question(this,
                              tr("Wyczysc pliki .part"),
                              tr("Usunac %1 niedokonczonych plikow .part z cache?").arg(files.size()),
                              QMessageBox::Yes | QMessageBox::No,
                              QMessageBox::No) != QMessageBox::Yes)
        return;

    for (const QFileInfo &fi : files)
        QFile::remove(fi.absoluteFilePath());
    refresh();
}
