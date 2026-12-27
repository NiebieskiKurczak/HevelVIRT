/** @file
 * HevelVIRT Qt GUI - Cached Easy Install ISO manager widget declaration.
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

#ifndef FEQT_INCLUDED_SRC_medium_UIEasyInstallCacheWidget_h
#define FEQT_INCLUDED_SRC_medium_UIEasyInstallCacheWidget_h
#ifndef RT_WITHOUT_PRAGMA_ONCE
# pragma once
#endif

/* Qt includes: */
#include <QWidget>

/* Forward declarations: */
class QLabel;
class QPushButton;
class QTreeWidget;

/** Manages locally cached ISO and .part files downloaded by Easy Install. */
class UIEasyInstallCacheWidget : public QWidget
{
    Q_OBJECT;

public:
    explicit UIEasyInstallCacheWidget(QWidget *pParent = nullptr);

public slots:
    void refresh();

private slots:
    void sltSelectionChanged();
    void sltOpenFolder();
    void sltDeleteSelected();
    void sltClearPartFiles();

private:
    static QString formatBytes(qint64 cbSize);

    QLabel *m_pSummaryLabel = nullptr;
    QTreeWidget *m_pTree = nullptr;
    QPushButton *m_pBtnRefresh = nullptr;
    QPushButton *m_pBtnOpenFolder = nullptr;
    QPushButton *m_pBtnDelete = nullptr;
    QPushButton *m_pBtnClearParts = nullptr;
};

#endif /* !FEQT_INCLUDED_SRC_medium_UIEasyInstallCacheWidget_h */
