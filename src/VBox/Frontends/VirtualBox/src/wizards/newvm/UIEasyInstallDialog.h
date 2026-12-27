/** @file
 * HevelVIRT Qt GUI - Easy Install 4-step dialog declaration.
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

#ifndef FEQT_INCLUDED_SRC_wizards_newvm_UIEasyInstallDialog_h
#define FEQT_INCLUDED_SRC_wizards_newvm_UIEasyInstallDialog_h
#ifndef RT_WITHOUT_PRAGMA_ONCE
# pragma once
#endif

/* Qt includes: */
#include <QDialog>

/* GUI includes: */
#include "UIEasyInstallCatalog.h"
#include "UIEasyInstallDownloader.h"
#include "UIWindowsIsoResolver.h"

/* Forward declarations: */
class QCheckBox;
class QComboBox;
class QLabel;
class QLineEdit;
class QListWidget;
class QProgressBar;
class QPushButton;
class QSlider;
class QStackedWidget;
class QTabBar;
class QTimer;

/** 4-step Easy Install wizard with mandatory URL/SHA-256 consent gate. */
class UIEasyInstallDialog : public QDialog
{
    Q_OBJECT;

public:
    explicit UIEasyInstallDialog(QWidget *pParent = nullptr,
                                 const QString &strMachineGroup = QString());

    QString createdMachineId() const { return m_strCreatedMachineId; }

private slots:
    void sltFamilyChanged(int iIndex);
    void sltSearchChanged(const QString &strText);
    void sltEntrySelectionChanged();
    void sltPickCustomIso();
    void sltBack();
    void sltNext();
    void sltCopyUrl();
    void sltOpenPortalUrl();
    void sltResolveWindowsUrl();
    void sltWinResolveStatus(const QString &strMessage);
    void sltWinResolveSucceeded(const QString &strDownloadUrl, const QString &strResolvedLanguage);
    void sltWinResolveFailed(const QString &strError);
    void sltConsentToggled(bool fChecked);
    void sltCustomDownloadUrlChanged(const QString &strUrl);
    void sltSlidersChanged();
    void sltClipboardPoll();

    void sltDownloadStage(UIEasyInstallDownloader::Stage enmStage, const QString &strMessage);
    void sltDownloadProgress(qint64 iReceived, qint64 iTotal, double dSpeedMBps);
    void sltDownloadCompleted(const QString &strFinalPath, const QString &strVerifiedSha256);
    void sltDownloadFailed(const QString &strError);
    void sltDownloadCanceled();

private:
    void buildUi();
    QWidget *buildStepSystem();
    QWidget *buildStepConfig();
    QWidget *buildStepSecurityGate();
    QWidget *buildStepDownload();

    void populateCatalogList();
    void applySelectedEntryDefaults();
    void updateSecurityGate();
    void updateNavigation();
    void setStep(int iStep);
    void setStageLabelState(int iStageIndex, const QString &strState);
    bool createVmWithIso(const QString &strIsoPath, QString *pstrError);

    QString m_strMachineGroup;
    QString m_strCreatedMachineId;
    QString m_strCustomIsoPath;
    QString m_strVerifiedIsoPath;
    QVector<UIEasyInstallEntry> m_visibleEntries;
    UIEasyInstallEntry m_selectedEntry;
    UIEasyInstallFamily m_enmFamily = UIEasyInstallFamily::Linux;
    UIEasyInstallDownloader *m_pDownloader = nullptr;
    UIWindowsIsoResolver *m_pWinResolver = nullptr;
    int m_iCurrentStep = 0;
    bool m_fDownloadSucceeded = false;

    /* Clipboard auto-detection for the manual Microsoft portal fallback: */
    QTimer *m_pClipboardTimer = nullptr;
    QString m_strClipboardSnapshot;
    bool m_fAwaitingClipboardLink = false;

    /* Chrome: */
    QList<QLabel*> m_stepLabels;
    QStackedWidget *m_pStack = nullptr;
    QLabel *m_pFooterHint = nullptr;
    QPushButton *m_pBtnBack = nullptr;
    QPushButton *m_pBtnNext = nullptr;

    /* Step 1: System */
    QTabBar *m_pFamilyTabs = nullptr;
    QLineEdit *m_pSearchEdit = nullptr;
    QListWidget *m_pCatalogList = nullptr;
    QLabel *m_pMacNotice = nullptr;
    QLabel *m_pCustomIsoLabel = nullptr;

    /* Step 2: Config */
    QLabel *m_pConfigSubtitle = nullptr;
    QLineEdit *m_pVmNameEdit = nullptr;
    QLineEdit *m_pUserEdit = nullptr;
    QLineEdit *m_pPassEdit = nullptr;
    QCheckBox *m_pWinLocalAccountCheck = nullptr;
    QCheckBox *m_pEfiCheck = nullptr;
    QCheckBox *m_pTpmCheck = nullptr;
    QSlider *m_pRamSlider = nullptr;
    QSlider *m_pCpuSlider = nullptr;
    QSlider *m_pDiskSlider = nullptr;
    QLabel *m_pRamVal = nullptr;
    QLabel *m_pCpuVal = nullptr;
    QLabel *m_pDiskVal = nullptr;

    /* Step 3: Security Gate */
    QLabel *m_pSecImageLabel = nullptr;
    QLabel *m_pSecUrlLabel = nullptr;
    QLineEdit *m_pSecManualUrlEdit = nullptr;
    QComboBox *m_pSecWinLangCombo = nullptr;
    QPushButton *m_pSecResolveWinBtn = nullptr;
    QPushButton *m_pSecOpenPortalBtn = nullptr;
    QLabel *m_pSecResolveStatusLabel = nullptr;
    QLineEdit *m_pSecExpectedShaEdit = nullptr;
    QLabel *m_pSecHostsLabel = nullptr;
    QLabel *m_pSecShaSourceLabel = nullptr;
    QLabel *m_pSecDestLabel = nullptr;
    QCheckBox *m_pConsentCheck = nullptr;

    /* Step 4: Download & verify */
    QLabel *m_pDlFileLabel = nullptr;
    QProgressBar *m_pDlBar = nullptr;
    QLabel *m_pDlStatsLabel = nullptr;
    QLabel *m_pDlStatusBanner = nullptr;
    QList<QLabel*> m_dlStageStates;
};

#endif /* !FEQT_INCLUDED_SRC_wizards_newvm_UIEasyInstallDialog_h */
