/** @file
 * HevelVIRT Qt GUI - Easy Install 4-step dialog implementation.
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
#include <QApplication>
#include <QCheckBox>
#include <QComboBox>
#include <QClipboard>
#include <QDesktopServices>
#include <QDir>
#include <QFileDialog>
#include <QFileInfo>
#include <QFormLayout>
#include <QFrame>
#include <QGridLayout>
#include <QGroupBox>
#include <QHBoxLayout>
#include <QLabel>
#include <QLineEdit>
#include <QListWidget>
#include <QMessageBox>
#include <QProgressBar>
#include <QPushButton>
#include <QRegularExpression>
#include <QSlider>
#include <QStackedWidget>
#include <QTabBar>
#include <QTimer>
#include <QUrl>
#include <QVBoxLayout>

/* GUI includes: */
#include "UIEasyInstallDialog.h"
#include "UIGlobalSession.h"
#include "UIGuestOSType.h"
#include "UIMediumTools.h"

/* COM includes: */
#include "CFirmwareSettings.h"
#include "CGraphicsAdapter.h"
#include "CMachine.h"
#include "CMedium.h"
#include "CMediumFormat.h"
#include "CProgress.h"
#include "CSession.h"
#include "CStorageController.h"
#include "CSystemProperties.h"
#include "CTrustedPlatformModule.h"
#include "CVirtualBox.h"
#include <VBox/com/VirtualBox.h> /* For CLSID_Session. */

UIEasyInstallDialog::UIEasyInstallDialog(QWidget *pParent /* = nullptr */,
                                         const QString &strMachineGroup /* = QString() */)
    : QDialog(pParent)
    , m_strMachineGroup(strMachineGroup)
    , m_pDownloader(new UIEasyInstallDownloader(this))
    , m_pWinResolver(new UIWindowsIsoResolver(this))
{
    setWindowTitle(tr("HevelVIRT — Easy Install"));
    resize(920, 620);
    setMinimumSize(780, 540);

    connect(m_pDownloader, &UIEasyInstallDownloader::sigStageChanged,
            this, &UIEasyInstallDialog::sltDownloadStage);
    connect(m_pDownloader, &UIEasyInstallDownloader::sigProgress,
            this, &UIEasyInstallDialog::sltDownloadProgress);
    connect(m_pDownloader, &UIEasyInstallDownloader::sigCompleted,
            this, &UIEasyInstallDialog::sltDownloadCompleted);
    connect(m_pDownloader, &UIEasyInstallDownloader::sigFailed,
            this, &UIEasyInstallDialog::sltDownloadFailed);
    connect(m_pDownloader, &UIEasyInstallDownloader::sigCanceled,
            this, &UIEasyInstallDialog::sltDownloadCanceled);

    connect(m_pWinResolver, &UIWindowsIsoResolver::sigStatus,
            this, &UIEasyInstallDialog::sltWinResolveStatus);
    connect(m_pWinResolver, &UIWindowsIsoResolver::sigResolved,
            this, &UIEasyInstallDialog::sltWinResolveSucceeded);
    connect(m_pWinResolver, &UIWindowsIsoResolver::sigFailed,
            this, &UIEasyInstallDialog::sltWinResolveFailed);

    /* Clipboard watcher for the manual Microsoft fallback; stopped when the dialog closes. */
    m_pClipboardTimer = new QTimer(this);
    m_pClipboardTimer->setInterval(700);
    connect(m_pClipboardTimer, &QTimer::timeout, this, &UIEasyInstallDialog::sltClipboardPoll);
    connect(this, &QDialog::finished, m_pClipboardTimer, &QTimer::stop);

    buildUi();
    populateCatalogList();
    setStep(0);
}

void UIEasyInstallDialog::buildUi()
{
    QHBoxLayout *pRoot = new QHBoxLayout(this);
    pRoot->setContentsMargins(0, 0, 0, 0);
    pRoot->setSpacing(0);

    /* Left rail: */
    QFrame *pRail = new QFrame(this);
    pRail->setFixedWidth(215);
    pRail->setFrameShape(QFrame::StyledPanel);
    pRail->setAutoFillBackground(true);
    QPalette railPal = pRail->palette();
    railPal.setColor(QPalette::Window, palette().color(QPalette::AlternateBase));
    pRail->setPalette(railPal);

    QVBoxLayout *pRailLayout = new QVBoxLayout(pRail);
    pRailLayout->setContentsMargins(16, 20, 16, 16);
    pRailLayout->setSpacing(8);

    QLabel *pBrand = new QLabel(QStringLiteral("HevelVIRT"), pRail);
    QFont brandFont = pBrand->font();
    brandFont.setPointSize(brandFont.pointSize() + 5);
    brandFont.setBold(true);
    pBrand->setFont(brandFont);
    pRailLayout->addWidget(pBrand);

    QLabel *pSub = new QLabel(tr("NEW VM · EASY INSTALL"), pRail);
    QFont subFont = pSub->font();
    subFont.setPointSize(qMax(7, subFont.pointSize() - 2));
    pSub->setFont(subFont);
    pRailLayout->addWidget(pSub);
    pRailLayout->addSpacing(12);

    const QStringList stepTitles = {
        tr("1.  System"),
        tr("2.  Konfiguracja"),
        tr("3.  Zatwierdzenie"),
        tr("4.  Pobieranie")
    };
    for (const QString &strTitle : stepTitles)
    {
        QLabel *pStep = new QLabel(strTitle, pRail);
        pStep->setContentsMargins(8, 6, 8, 6);
        m_stepLabels.append(pStep);
        pRailLayout->addWidget(pStep);
    }

    pRailLayout->addStretch(1);

    QLabel *pEngineBadge = new QLabel(tr("Native KVM (domyslny)\nHTTPS + SHA-256"), pRail);
    pEngineBadge->setWordWrap(true);
    QFont badgeFont = pEngineBadge->font();
    badgeFont.setPointSize(qMax(7, badgeFont.pointSize() - 1));
    pEngineBadge->setFont(badgeFont);
    pRailLayout->addWidget(pEngineBadge);

    pRoot->addWidget(pRail);

    /* Right main column: */
    QWidget *pRight = new QWidget(this);
    QVBoxLayout *pRightLayout = new QVBoxLayout(pRight);
    pRightLayout->setContentsMargins(0, 0, 0, 0);
    pRightLayout->setSpacing(0);

    m_pStack = new QStackedWidget(pRight);
    m_pStack->addWidget(buildStepSystem());
    m_pStack->addWidget(buildStepConfig());
    m_pStack->addWidget(buildStepSecurityGate());
    m_pStack->addWidget(buildStepDownload());
    pRightLayout->addWidget(m_pStack, 1);

    /* Footer bar: */
    QFrame *pFooter = new QFrame(pRight);
    pFooter->setFrameShape(QFrame::HLine);
    pRightLayout->addWidget(pFooter);

    QWidget *pFooterRow = new QWidget(pRight);
    QHBoxLayout *pFooterLayout = new QHBoxLayout(pFooterRow);
    pFooterLayout->setContentsMargins(20, 10, 20, 12);

    m_pFooterHint = new QLabel(pFooterRow);
    pFooterLayout->addWidget(m_pFooterHint, 1);

    m_pBtnBack = new QPushButton(tr("Wstecz"), pFooterRow);
    m_pBtnNext = new QPushButton(tr("Dalej"), pFooterRow);
    m_pBtnNext->setDefault(true);

    connect(m_pBtnBack, &QPushButton::clicked, this, &UIEasyInstallDialog::sltBack);
    connect(m_pBtnNext, &QPushButton::clicked, this, &UIEasyInstallDialog::sltNext);

    pFooterLayout->addWidget(m_pBtnBack);
    pFooterLayout->addWidget(m_pBtnNext);
    pRightLayout->addWidget(pFooterRow);

    pRoot->addWidget(pRight, 1);
}

QWidget *UIEasyInstallDialog::buildStepSystem()
{
    QWidget *pPage = new QWidget(this);
    QVBoxLayout *pLayout = new QVBoxLayout(pPage);
    pLayout->setContentsMargins(24, 20, 24, 14);
    pLayout->setSpacing(10);

    QLabel *pTitle = new QLabel(tr("Wybierz system operacyjny"), pPage);
    QFont f = pTitle->font();
    f.setPointSize(f.pointSize() + 6);
    f.setBold(true);
    pTitle->setFont(f);
    pLayout->addWidget(pTitle);

    QLabel *pDesc = new QLabel(tr("HevelVIRT pobierze oficjalny obraz dopiero po Twoim zatwierdzeniu linku i sumy SHA-256 w kroku 3."), pPage);
    pDesc->setWordWrap(true);
    pLayout->addWidget(pDesc);

    QHBoxLayout *pFilterRow = new QHBoxLayout();
    m_pFamilyTabs = new QTabBar(pPage);
    m_pFamilyTabs->setExpanding(false);
    m_pFamilyTabs->addTab(tr("Linux"));
    m_pFamilyTabs->addTab(tr("Windows"));
    m_pFamilyTabs->addTab(tr("macOS (planowane)"));
    connect(m_pFamilyTabs, &QTabBar::currentChanged, this, &UIEasyInstallDialog::sltFamilyChanged);

    m_pSearchEdit = new QLineEdit(pPage);
    m_pSearchEdit->setPlaceholderText(tr("Szukaj dystrybucji lub wersji..."));
    m_pSearchEdit->setFixedWidth(220);
    connect(m_pSearchEdit, &QLineEdit::textChanged, this, &UIEasyInstallDialog::sltSearchChanged);

    pFilterRow->addWidget(m_pFamilyTabs);
    pFilterRow->addStretch(1);
    pFilterRow->addWidget(m_pSearchEdit);
    pLayout->addLayout(pFilterRow);

    m_pCatalogList = new QListWidget(pPage);
    m_pCatalogList->setAlternatingRowColors(false);
    m_pCatalogList->setSpacing(2);
    connect(m_pCatalogList, &QListWidget::currentRowChanged, this, &UIEasyInstallDialog::sltEntrySelectionChanged);
    pLayout->addWidget(m_pCatalogList, 1);

    m_pMacNotice = new QLabel(
        tr("Modul macOS jest zaplanowany na pozniejszy etap.\n"
           "Architektura katalogu jest gotowa na profil 'bring your own Recovery/ISO' "
           "bez dystrybucji plikow Apple. Uwaga: EULA Apple ogranicza wirtualizacje macOS do sprzetu Apple."),
        pPage);
    m_pMacNotice->setWordWrap(true);
    m_pMacNotice->setVisible(false);
    pLayout->addWidget(m_pMacNotice, 1);

    QHBoxLayout *pCustomRow = new QHBoxLayout();
    m_pCustomIsoLabel = new QLabel(tr("Masz juz obraz na dysku? (opcjonalnie)"), pPage);
    QPushButton *pPickBtn = new QPushButton(tr("Uzyj wlasnego pliku ISO..."), pPage);
    connect(pPickBtn, &QPushButton::clicked, this, &UIEasyInstallDialog::sltPickCustomIso);
    pCustomRow->addWidget(m_pCustomIsoLabel, 1);
    pCustomRow->addWidget(pPickBtn);
    pLayout->addLayout(pCustomRow);

    return pPage;
}

QWidget *UIEasyInstallDialog::buildStepConfig()
{
    QWidget *pPage = new QWidget(this);
    QVBoxLayout *pLayout = new QVBoxLayout(pPage);
    pLayout->setContentsMargins(24, 20, 24, 14);
    pLayout->setSpacing(12);

    QLabel *pTitle = new QLabel(tr("Konfiguracja maszyny"), pPage);
    QFont f = pTitle->font();
    f.setPointSize(f.pointSize() + 6);
    f.setBold(true);
    pTitle->setFont(f);
    pLayout->addWidget(pTitle);

    m_pConfigSubtitle = new QLabel(pPage);
    pLayout->addWidget(m_pConfigSubtitle);

    QFormLayout *pForm = new QFormLayout();
    m_pVmNameEdit = new QLineEdit(pPage);
    pForm->addRow(tr("Nazwa maszyny:"), m_pVmNameEdit);
    pLayout->addLayout(pForm);

    QGroupBox *pAccountBox = new QGroupBox(tr("Profil instalacji (Unattended — opcjonalny)"), pPage);
    QGridLayout *pAccGrid = new QGridLayout(pAccountBox);
    m_pUserEdit = new QLineEdit(QStringLiteral("hevel"), pAccountBox);
    m_pPassEdit = new QLineEdit(pAccountBox);
    m_pPassEdit->setEchoMode(QLineEdit::Password);
    m_pPassEdit->setPlaceholderText(tr("Haslo lokalne (opcjonalne)"));
    pAccGrid->addWidget(new QLabel(tr("Uzytkownik:"), pAccountBox), 0, 0);
    pAccGrid->addWidget(m_pUserEdit, 0, 1);
    pAccGrid->addWidget(new QLabel(tr("Haslo:"), pAccountBox), 0, 2);
    pAccGrid->addWidget(m_pPassEdit, 0, 3);

    m_pWinLocalAccountCheck = new QCheckBox(tr("Windows: konto lokalne bez wymuszania konta Microsoft"), pAccountBox);
    m_pWinLocalAccountCheck->setChecked(true);
    pAccGrid->addWidget(m_pWinLocalAccountCheck, 1, 0, 1, 4);
    pLayout->addWidget(pAccountBox);

    QGroupBox *pHwBox = new QGroupBox(tr("Zasoby i firmware (Native KVM)"), pPage);
    QGridLayout *pHwGrid = new QGridLayout(pHwBox);

    m_pRamSlider = new QSlider(Qt::Horizontal, pHwBox);
    m_pRamSlider->setRange(1, 16);
    m_pRamVal = new QLabel(pHwBox);

    m_pCpuSlider = new QSlider(Qt::Horizontal, pHwBox);
    m_pCpuSlider->setRange(1, 8);
    m_pCpuVal = new QLabel(pHwBox);

    m_pDiskSlider = new QSlider(Qt::Horizontal, pHwBox);
    m_pDiskSlider->setRange(8, 128);
    m_pDiskVal = new QLabel(pHwBox);

    connect(m_pRamSlider, &QSlider::valueChanged, this, &UIEasyInstallDialog::sltSlidersChanged);
    connect(m_pCpuSlider, &QSlider::valueChanged, this, &UIEasyInstallDialog::sltSlidersChanged);
    connect(m_pDiskSlider, &QSlider::valueChanged, this, &UIEasyInstallDialog::sltSlidersChanged);

    pHwGrid->addWidget(new QLabel(tr("RAM:"), pHwBox), 0, 0);
    pHwGrid->addWidget(m_pRamSlider, 0, 1);
    pHwGrid->addWidget(m_pRamVal, 0, 2);

    pHwGrid->addWidget(new QLabel(tr("vCPU:"), pHwBox), 1, 0);
    pHwGrid->addWidget(m_pCpuSlider, 1, 1);
    pHwGrid->addWidget(m_pCpuVal, 1, 2);

    pHwGrid->addWidget(new QLabel(tr("Dysk:"), pHwBox), 2, 0);
    pHwGrid->addWidget(m_pDiskSlider, 2, 1);
    pHwGrid->addWidget(m_pDiskVal, 2, 2);

    m_pEfiCheck = new QCheckBox(tr("Wlacz UEFI (zalecane dla KVM)"), pHwBox);
    m_pTpmCheck = new QCheckBox(tr("Wlacz TPM 2.0 (wymagane przez Windows 11)"), pHwBox);
    pHwGrid->addWidget(m_pEfiCheck, 3, 0, 1, 3);
    pHwGrid->addWidget(m_pTpmCheck, 4, 0, 1, 3);

    pLayout->addWidget(pHwBox);
    pLayout->addStretch(1);
    return pPage;
}

QWidget *UIEasyInstallDialog::buildStepSecurityGate()
{
    QWidget *pPage = new QWidget(this);
    QVBoxLayout *pLayout = new QVBoxLayout(pPage);
    pLayout->setContentsMargins(24, 20, 24, 14);
    pLayout->setSpacing(10);

    QLabel *pTitle = new QLabel(tr("Zatwierdz zrodlo pobierania"), pPage);
    QFont f = pTitle->font();
    f.setPointSize(f.pointSize() + 6);
    f.setBold(true);
    pTitle->setFont(f);
    pLayout->addWidget(pTitle);

    QLabel *pDesc = new QLabel(tr("Zadna komunikacja sieciowa po ISO nie rozpocznie sie przed Twoim potwierdzeniem."), pPage);
    pDesc->setWordWrap(true);
    pLayout->addWidget(pDesc);

    QGroupBox *pSpecBox = new QGroupBox(tr("Szczegoly transferu"), pPage);
    QFormLayout *pSpec = new QFormLayout(pSpecBox);

    m_pSecImageLabel = new QLabel(pSpecBox);
    m_pSecImageLabel->setWordWrap(true);
    pSpec->addRow(tr("Obraz:"), m_pSecImageLabel);

    QHBoxLayout *pUrlRow = new QHBoxLayout();
    m_pSecUrlLabel = new QLabel(pSpecBox);
    m_pSecUrlLabel->setWordWrap(true);
    m_pSecUrlLabel->setTextInteractionFlags(Qt::TextSelectableByMouse);
    QPushButton *pCopyBtn = new QPushButton(tr("Kopiuj"), pSpecBox);
    connect(pCopyBtn, &QPushButton::clicked, this, &UIEasyInstallDialog::sltCopyUrl);
    pUrlRow->addWidget(m_pSecUrlLabel, 1);
    pUrlRow->addWidget(pCopyBtn);
    pSpec->addRow(tr("Bezposredni URL:"), pUrlRow);

    QHBoxLayout *pResolveRow = new QHBoxLayout();
    m_pSecWinLangCombo = new QComboBox(pSpecBox);
    m_pSecWinLangCombo->addItem(tr("Polski (Polish)"), QStringLiteral("Polish"));
    m_pSecWinLangCombo->addItem(tr("English (United States)"), QStringLiteral("English (United States)"));
    m_pSecWinLangCombo->addItem(tr("English International"), QStringLiteral("English International"));
    m_pSecWinLangCombo->addItem(tr("Deutsch (German)"), QStringLiteral("German"));
    m_pSecResolveWinBtn = new QPushButton(tr("Pobierz swiezy link Microsoft"), pSpecBox);
    connect(m_pSecResolveWinBtn, &QPushButton::clicked, this, &UIEasyInstallDialog::sltResolveWindowsUrl);
    m_pSecOpenPortalBtn = new QPushButton(tr("Otworz strone Microsoft"), pSpecBox);
    connect(m_pSecOpenPortalBtn, &QPushButton::clicked, this, &UIEasyInstallDialog::sltOpenPortalUrl);
    pResolveRow->addWidget(m_pSecWinLangCombo);
    pResolveRow->addWidget(m_pSecResolveWinBtn);
    pResolveRow->addWidget(m_pSecOpenPortalBtn);
    pSpec->addRow(tr("Generator MS:"), pResolveRow);

    m_pSecManualUrlEdit = new QLineEdit(pSpecBox);
    m_pSecManualUrlEdit->setPlaceholderText(tr("https://software.download.prss.microsoft.com/... (wygeneruje sie wyzej lub wklej recznie)"));
    connect(m_pSecManualUrlEdit, &QLineEdit::textChanged, this, &UIEasyInstallDialog::sltCustomDownloadUrlChanged);
    pSpec->addRow(tr("Link z sesji:"), m_pSecManualUrlEdit);

    m_pSecResolveStatusLabel = new QLabel(pSpecBox);
    m_pSecResolveStatusLabel->setWordWrap(true);
    pSpec->addRow(QString(), m_pSecResolveStatusLabel);

    m_pSecHostsLabel = new QLabel(pSpecBox);
    m_pSecHostsLabel->setWordWrap(true);
    pSpec->addRow(tr("Allowlista domen:"), m_pSecHostsLabel);

    m_pSecShaSourceLabel = new QLabel(pSpecBox);
    m_pSecShaSourceLabel->setWordWrap(true);
    pSpec->addRow(tr("Weryfikacja:"), m_pSecShaSourceLabel);

    m_pSecExpectedShaEdit = new QLineEdit(pSpecBox);
    m_pSecExpectedShaEdit->setPlaceholderText(tr("Opcjonalnie wklej oficjalne SHA-256 (64 znaki hex)"));
    pSpec->addRow(tr("Oczekiwany SHA-256:"), m_pSecExpectedShaEdit);

    m_pSecDestLabel = new QLabel(pSpecBox);
    m_pSecDestLabel->setWordWrap(true);
    pSpec->addRow(tr("Zapis lokalny:"), m_pSecDestLabel);

    pLayout->addWidget(pSpecBox);

    QGroupBox *pGuardBox = new QGroupBox(tr("Zabezpieczenia"), pPage);
    QGridLayout *pGuards = new QGridLayout(pGuardBox);
    pGuards->addWidget(new QLabel(tr("✓ Tylko HTTPS (blokada HTTP)"), pGuardBox), 0, 0);
    pGuards->addWidget(new QLabel(tr("✓ Allowlista domen przy przekierowaniach 30x"), pGuardBox), 0, 1);
    pGuards->addWidget(new QLabel(tr("✓ Zapis atomowy do pliku .part"), pGuardBox), 1, 0);
    pGuards->addWidget(new QLabel(tr("✓ Automatyczne usuniecie przy bledzie SHA-256"), pGuardBox), 1, 1);
    pLayout->addWidget(pGuardBox);

    m_pConsentCheck = new QCheckBox(
        tr("Potwierdzam, ze chce pobrac obraz z powyzszego adresu HTTPS i zweryfikowac jego sume SHA-256."), pPage);
    connect(m_pConsentCheck, &QCheckBox::toggled, this, &UIEasyInstallDialog::sltConsentToggled);
    pLayout->addWidget(m_pConsentCheck);

    pLayout->addStretch(1);
    return pPage;
}

QWidget *UIEasyInstallDialog::buildStepDownload()
{
    QWidget *pPage = new QWidget(this);
    QVBoxLayout *pLayout = new QVBoxLayout(pPage);
    pLayout->setContentsMargins(24, 20, 24, 14);
    pLayout->setSpacing(12);

    QLabel *pTitle = new QLabel(tr("Pobieranie i weryfikacja"), pPage);
    QFont f = pTitle->font();
    f.setPointSize(f.pointSize() + 6);
    f.setBold(true);
    pTitle->setFont(f);
    pLayout->addWidget(pTitle);

    m_pDlFileLabel = new QLabel(pPage);
    m_pDlFileLabel->setWordWrap(true);
    pLayout->addWidget(m_pDlFileLabel);

    m_pDlBar = new QProgressBar(pPage);
    m_pDlBar->setRange(0, 100);
    m_pDlBar->setValue(0);
    pLayout->addWidget(m_pDlBar);

    m_pDlStatsLabel = new QLabel(tr("Oczekiwanie na start..."), pPage);
    pLayout->addWidget(m_pDlStatsLabel);

    QGroupBox *pStages = new QGroupBox(tr("Etapy bezpieczenstwa"), pPage);
    QFormLayout *pStageLayout = new QFormLayout(pStages);
    const QStringList stageNames = {
        tr("1. Manifest SHA-256"),
        tr("2. TLS i allowlista domen"),
        tr("3. Pobieranie do .part"),
        tr("4. Weryfikacja SHA-256 i cache")
    };
    for (const QString &strName : stageNames)
    {
        QLabel *pState = new QLabel(tr("Oczekuje"), pStages);
        m_dlStageStates.append(pState);
        pStageLayout->addRow(strName, pState);
    }
    pLayout->addWidget(pStages);

    m_pDlStatusBanner = new QLabel(pPage);
    m_pDlStatusBanner->setWordWrap(true);
    pLayout->addWidget(m_pDlStatusBanner);

    pLayout->addStretch(1);
    return pPage;
}

void UIEasyInstallDialog::populateCatalogList()
{
    m_pCatalogList->clear();
    m_visibleEntries.clear();

    const bool fIsMac = (m_enmFamily == UIEasyInstallFamily::MacOS);
    m_pCatalogList->setVisible(!fIsMac);
    m_pMacNotice->setVisible(fIsMac);
    if (fIsMac)
    {
        updateNavigation();
        return;
    }

    const QString strFilter = m_pSearchEdit->text().trimmed().toLower();
    const QVector<UIEasyInstallEntry> all = UIEasyInstallCatalog::entriesForFamily(m_enmFamily);
    for (const UIEasyInstallEntry &e : all)
    {
        if (!strFilter.isEmpty()
            && !e.name.toLower().contains(strFilter)
            && !e.subtitle.toLower().contains(strFilter))
            continue;

        m_visibleEntries.append(e);
        const QString strBadge = UIEasyInstallCatalog::isCached(e) ? tr("[Pobrane lokalnie]") : e.sizeLabel;
        QListWidgetItem *pItem = new QListWidgetItem(
            QStringLiteral("%1   —   %2\n%3   ·   %4 MB RAM / %5 vCPU / %6 GB")
                .arg(e.name, strBadge, e.subtitle)
                .arg(e.defaultRamMB)
                .arg(e.defaultCpuCount)
                .arg(e.defaultDiskGB),
            m_pCatalogList);
        pItem->setSizeHint(QSize(0, 50));
    }

    if (m_pCatalogList->count() > 0)
        m_pCatalogList->setCurrentRow(0);
    updateNavigation();
}

void UIEasyInstallDialog::applySelectedEntryDefaults()
{
    const int iRow = m_pCatalogList->currentRow();
    if (iRow < 0 || iRow >= m_visibleEntries.size())
        return;

    m_selectedEntry = m_visibleEntries[iRow];
    m_strCustomIsoPath.clear();
    m_pCustomIsoLabel->setText(tr("Masz juz obraz na dysku? (opcjonalnie)"));

    QString strDefaultName = m_selectedEntry.id;
    strDefaultName.replace('-', '_');
    m_pVmNameEdit->setText(strDefaultName);
    m_pRamSlider->setValue(qBound(1, m_selectedEntry.defaultRamMB / 1024, 16));
    m_pCpuSlider->setValue(qBound(1, m_selectedEntry.defaultCpuCount, 8));
    m_pDiskSlider->setValue(qBound(8, m_selectedEntry.defaultDiskGB, 128));
    m_pEfiCheck->setChecked(m_selectedEntry.efi);
    m_pTpmCheck->setChecked(m_selectedEntry.tpm2);
    m_pWinLocalAccountCheck->setVisible(m_selectedEntry.family == UIEasyInstallFamily::Windows);
    m_pConfigSubtitle->setText(tr("%1 · profil Native KVM").arg(m_selectedEntry.name));
    sltSlidersChanged();
}

void UIEasyInstallDialog::updateSecurityGate()
{
    m_pSecImageLabel->setText(QStringLiteral("%1 — %2 (%3)")
                                  .arg(m_selectedEntry.name, m_selectedEntry.fileName, m_selectedEntry.sizeLabel));
    const bool fManual = m_selectedEntry.requiresManualPortalUrl;
    m_pSecUrlLabel->setVisible(!fManual);
    m_pSecWinLangCombo->setVisible(fManual);
    m_pSecResolveWinBtn->setVisible(fManual);
    m_pSecManualUrlEdit->setVisible(fManual);
    m_pSecOpenPortalBtn->setVisible(fManual);
    m_pSecResolveStatusLabel->setVisible(fManual);
    m_pSecExpectedShaEdit->setVisible(fManual);
    m_pSecExpectedShaEdit->clear();
    m_pSecResolveStatusLabel->clear();
    if (!fManual)
        m_pSecUrlLabel->setText(m_selectedEntry.downloadUrl);

    /* Reuse a fresh cached Microsoft session link when available (bypasses Sentinel for 24 h). */
    if (fManual && m_pSecManualUrlEdit->text().trimmed().isEmpty())
    {
        const QString strCachedLink = UIEasyInstallCatalog::readCachedSessionLink(m_selectedEntry.id);
        if (!strCachedLink.isEmpty()
            && UIEasyInstallCatalog::isHostAllowed(QUrl(strCachedLink).host(), m_selectedEntry.allowedHosts))
        {
            m_pSecManualUrlEdit->setText(strCachedLink);
            m_pSecResolveStatusLabel->setText(
                tr("Uzyto zapamietanego linku sesji Microsoft (waznosc: 24 h). "
                   "Mozesz wygenerowac swiezy link przyciskiem Generator MS."));
        }
    }

    m_pSecHostsLabel->setText(m_selectedEntry.allowedHosts.join(QStringLiteral(", ")));
    m_pSecShaSourceLabel->setText(
        m_selectedEntry.sha256SumsUrl.isEmpty()
            ? tr("Brak automatycznego manifestu SHA256SUMS od Microsoftu — mozesz wkleic sume ponizej.")
            : QStringLiteral("%1\n%2").arg(m_selectedEntry.signatureInfo, m_selectedEntry.sha256SumsUrl));
    m_pSecDestLabel->setText(UIEasyInstallCatalog::partPathForEntry(m_selectedEntry));
    m_pConsentCheck->setChecked(false);
}

void UIEasyInstallDialog::setStep(int iStep)
{
    m_iCurrentStep = iStep;
    m_pStack->setCurrentIndex(iStep);

    for (int i = 0; i < m_stepLabels.size(); ++i)
    {
        QFont f = m_stepLabels[i]->font();
        f.setBold(i == iStep);
        m_stepLabels[i]->setFont(f);
        m_stepLabels[i]->setEnabled(i <= iStep);
    }

    if (iStep == 2)
        updateSecurityGate();

    updateNavigation();
}

void UIEasyInstallDialog::updateNavigation()
{
    m_pBtnBack->setEnabled(m_iCurrentStep > 0 && !m_pDownloader->isRunning());

    if (m_iCurrentStep == 0)
    {
        const bool fHasCustom = !m_strCustomIsoPath.isEmpty();
        const bool fCanNext = fHasCustom
                           || (m_enmFamily != UIEasyInstallFamily::MacOS && m_pCatalogList->currentRow() >= 0);
        m_pBtnNext->setText(tr("Dalej"));
        m_pBtnNext->setEnabled(fCanNext);
        m_pFooterHint->setText(fHasCustom
                                   ? tr("Krok 1 z 4 · Wybrano wlasne ISO")
                                   : tr("Krok 1 z 4 · Wybierz system z katalogu"));
    }
    else if (m_iCurrentStep == 1)
    {
        const bool fSkipDownload = !m_strCustomIsoPath.isEmpty() || UIEasyInstallCatalog::isCached(m_selectedEntry);
        m_pBtnNext->setText(fSkipDownload ? tr("Utworz VM") : tr("Przejdz do zatwierdzenia"));
        m_pBtnNext->setEnabled(!m_pVmNameEdit->text().trimmed().isEmpty());
        m_pFooterHint->setText(fSkipDownload
                                   ? tr("Krok 2 z 4 · Obraz jest juz gotowy lokalnie")
                                   : tr("Krok 2 z 4 · Ustawienia maszyny (Native KVM)"));
    }
    else if (m_iCurrentStep == 2)
    {
        const QString strUrl = m_selectedEntry.requiresManualPortalUrl
                             ? m_pSecManualUrlEdit->text().trimmed()
                             : m_selectedEntry.downloadUrl;
        const QUrl url(strUrl);
        const bool fUrlOk = !strUrl.isEmpty()
                         && url.scheme().toLower() == QStringLiteral("https")
                         && (!m_selectedEntry.requiresManualPortalUrl
                             || UIEasyInstallCatalog::isHostAllowed(url.host(), m_selectedEntry.allowedHosts));
        m_pBtnNext->setText(tr("Zatwierdz i pobierz"));
        m_pBtnNext->setEnabled(m_pConsentCheck->isChecked() && fUrlOk);
        m_pFooterHint->setText(tr("Krok 3 z 4 · Wymagane potwierdzenie URL HTTPS i SHA-256"));
    }
    else
    {
        if (m_pDownloader->isRunning())
        {
            m_pBtnNext->setText(tr("Anuluj pobieranie"));
            m_pBtnNext->setEnabled(true);
            m_pFooterHint->setText(tr("Krok 4 z 4 · Pobieranie w toku..."));
        }
        else if (m_fDownloadSucceeded)
        {
            m_pBtnNext->setText(tr("Utworz VM i zakoncz"));
            m_pBtnNext->setEnabled(true);
            m_pFooterHint->setText(tr("Krok 4 z 4 · Obraz zweryfikowany SHA-256"));
        }
        else
        {
            m_pBtnNext->setText(tr("Zamknij"));
            m_pBtnNext->setEnabled(true);
            m_pFooterHint->setText(tr("Krok 4 z 4 · Pobieranie przerwane"));
        }
    }
}

void UIEasyInstallDialog::sltFamilyChanged(int iIndex)
{
    if (iIndex == 0)
        m_enmFamily = UIEasyInstallFamily::Linux;
    else if (iIndex == 1)
        m_enmFamily = UIEasyInstallFamily::Windows;
    else
        m_enmFamily = UIEasyInstallFamily::MacOS;
    populateCatalogList();
}

void UIEasyInstallDialog::sltSearchChanged(const QString &)
{
    populateCatalogList();
}

void UIEasyInstallDialog::sltEntrySelectionChanged()
{
    applySelectedEntryDefaults();
    updateNavigation();
}

void UIEasyInstallDialog::sltPickCustomIso()
{
    const QString strFile = QFileDialog::getOpenFileName(
        this,
        tr("Wybierz lokalny obraz ISO"),
        QDir::homePath(),
        tr("Obrazy ISO (*.iso);;Wszystkie pliki (*)"));
    if (strFile.isEmpty())
        return;
    m_strCustomIsoPath = strFile;
    m_pCustomIsoLabel->setText(tr("Wybrano wlasne ISO: %1").arg(QFileInfo(strFile).fileName()));
    if (m_selectedEntry.guestOsTypeId.isEmpty())
        m_selectedEntry.guestOsTypeId = QStringLiteral("Other_64");
    updateNavigation();
}

void UIEasyInstallDialog::sltBack()
{
    if (m_iCurrentStep > 0 && !m_pDownloader->isRunning())
        setStep(m_iCurrentStep - 1);
}

void UIEasyInstallDialog::sltNext()
{
    if (m_iCurrentStep == 0)
    {
        setStep(1);
    }
    else if (m_iCurrentStep == 1)
    {
        const QString strLocalIso = !m_strCustomIsoPath.isEmpty()
                                  ? m_strCustomIsoPath
                                  : (UIEasyInstallCatalog::isCached(m_selectedEntry)
                                         ? UIEasyInstallCatalog::localPathForEntry(m_selectedEntry)
                                         : QString());
        if (!strLocalIso.isEmpty())
        {
            QString strErr;
            if (createVmWithIso(strLocalIso, &strErr))
                accept();
            else
                QMessageBox::critical(this, tr("Nie udalo sie utworzyc VM"), strErr);
            return;
        }
        setStep(2);
    }
    else if (m_iCurrentStep == 2)
    {
        const QString strUrl = m_selectedEntry.requiresManualPortalUrl
                             ? m_pSecManualUrlEdit->text().trimmed()
                             : m_selectedEntry.downloadUrl;
        m_fDownloadSucceeded = false;
        m_pDlBar->setValue(0);
        m_pDlStatusBanner->clear();
        m_pDlFileLabel->setText(UIEasyInstallCatalog::partPathForEntry(m_selectedEntry));
        for (int i = 0; i < m_dlStageStates.size(); ++i)
            setStageLabelState(i, tr("Oczekuje"));
        setStep(3);

        const QString strExpectedSha = m_selectedEntry.requiresManualPortalUrl
                                     ? m_pSecExpectedShaEdit->text().trimmed().toLower()
                                     : m_selectedEntry.sha256Expected;
        m_pDownloader->startDownload(
            QUrl(strUrl),
            UIEasyInstallCatalog::localPathForEntry(m_selectedEntry),
            m_selectedEntry.allowedHosts,
            QUrl(m_selectedEntry.sha256SumsUrl),
            strExpectedSha,
            m_selectedEntry.fileName);
        updateNavigation();
    }
    else
    {
        if (m_pDownloader->isRunning())
        {
            m_pDownloader->cancel();
        }
        else if (m_fDownloadSucceeded)
        {
            QString strErr;
            if (createVmWithIso(m_strVerifiedIsoPath, &strErr))
                accept();
            else
                QMessageBox::critical(this, tr("Nie udalo sie utworzyc VM"), strErr);
        }
        else
        {
            reject();
        }
    }
}

void UIEasyInstallDialog::sltCopyUrl()
{
    const QString strUrl = m_selectedEntry.requiresManualPortalUrl
                         ? m_pSecManualUrlEdit->text().trimmed()
                         : m_selectedEntry.downloadUrl;
    if (QClipboard *pClip = QApplication::clipboard())
        pClip->setText(strUrl);
}

void UIEasyInstallDialog::sltOpenPortalUrl()
{
    if (m_selectedEntry.portalUrl.isEmpty())
        return;

    /* Remember the clipboard so we can detect the link the user copies from the browser. */
    if (QClipboard *pClip = QApplication::clipboard())
        m_strClipboardSnapshot = pClip->text();
    m_fAwaitingClipboardLink = true;
    m_pClipboardTimer->start();

    m_pSecResolveStatusLabel->setText(
        tr("Otwieram strone Microsoft. Wygeneruj link, kliknij na niego prawym przyciskiem myszy "
           "i wybierz 'Kopiuj adres linku' (lub Ctrl+C) — HevelVIRT wykry go i wklei automatycznie."));

    QDesktopServices::openUrl(QUrl(m_selectedEntry.portalUrl));
}

void UIEasyInstallDialog::sltClipboardPoll()
{
    if (!m_fAwaitingClipboardLink || m_iCurrentStep != 2)
        return;
    if (m_pWinResolver->isRunning())
        return;

    QClipboard *pClip = QApplication::clipboard();
    if (!pClip)
        return;
    const QString strText = pClip->text().trimmed();
    if (strText.isEmpty() || strText == m_strClipboardSnapshot)
        return;

    /* The clipboard may carry surrounding text; pick the first https URL in it. */
    static const QRegularExpression reUrl(QStringLiteral("https://\\S+"));
    const QRegularExpressionMatch m = reUrl.match(strText);
    if (!m.hasMatch())
        return;

    const QUrl url(m.captured(0));
    if (!UIEasyInstallCatalog::isHostAllowed(url.host(), m_selectedEntry.allowedHosts))
        return; /* Keep waiting for the actual download link. */

    m_fAwaitingClipboardLink = false;
    m_pClipboardTimer->stop();
    m_pSecManualUrlEdit->setText(url.toString());
    m_pSecResolveStatusLabel->setText(
        tr("Wykryto link z przegladarki i wkleil automatycznie. "
           "Sprawdz go, zaznacz zgode i kliknij 'Zatwierdz i pobierz'."));
    updateNavigation();
}

void UIEasyInstallDialog::sltResolveWindowsUrl()
{
    if (m_selectedEntry.portalUrl.isEmpty())
        return;
    m_pSecResolveWinBtn->setEnabled(false);
    m_pSecResolveStatusLabel->setText(tr("Laczenie z Microsoft API..."));
    m_pWinResolver->resolve(m_selectedEntry.portalUrl,
                            m_pSecWinLangCombo->currentData().toString());
}

void UIEasyInstallDialog::sltWinResolveStatus(const QString &strMessage)
{
    m_pSecResolveStatusLabel->setText(strMessage);
}

void UIEasyInstallDialog::sltWinResolveSucceeded(const QString &strDownloadUrl, const QString &strResolvedLanguage)
{
    m_pSecResolveWinBtn->setEnabled(true);
    m_pSecManualUrlEdit->setText(strDownloadUrl);

    /* Stop clipboard watching and remember the link for 24 h (bypasses Sentinel on reuse). */
    m_fAwaitingClipboardLink = false;
    m_pClipboardTimer->stop();
    UIEasyInstallCatalog::saveCachedSessionLink(m_selectedEntry.id, strDownloadUrl);

    m_pSecResolveStatusLabel->setText(
        tr("Gotowe (%1). Link zapamietany na 24 h. "
           "Sprawdz ponizszy link, zaznacz zgode i kliknij 'Zatwierdz i pobierz'.")
            .arg(strResolvedLanguage));
    updateNavigation();
}

void UIEasyInstallDialog::sltWinResolveFailed(const QString &strError)
{
    m_pSecResolveWinBtn->setEnabled(true);
    m_pSecResolveStatusLabel->setText(strError);
}

void UIEasyInstallDialog::sltConsentToggled(bool)
{
    updateNavigation();
}

void UIEasyInstallDialog::sltCustomDownloadUrlChanged(const QString &)
{
    updateNavigation();
}

void UIEasyInstallDialog::sltSlidersChanged()
{
    m_pRamVal->setText(QStringLiteral("%1 GB").arg(m_pRamSlider->value()));
    m_pCpuVal->setText(QStringLiteral("%1 vCPU").arg(m_pCpuSlider->value()));
    m_pDiskVal->setText(QStringLiteral("%1 GB").arg(m_pDiskSlider->value()));
}

void UIEasyInstallDialog::setStageLabelState(int iStageIndex, const QString &strState)
{
    if (iStageIndex >= 0 && iStageIndex < m_dlStageStates.size())
        m_dlStageStates[iStageIndex]->setText(strState);
}

void UIEasyInstallDialog::sltDownloadStage(UIEasyInstallDownloader::Stage enmStage, const QString &strMessage)
{
    m_pDlStatsLabel->setText(strMessage);
    switch (enmStage)
    {
        case UIEasyInstallDownloader::Stage::FetchingChecksum:
            setStageLabelState(0, tr("W toku..."));
            break;
        case UIEasyInstallDownloader::Stage::CheckingTls:
            setStageLabelState(0, tr("OK"));
            setStageLabelState(1, tr("W toku..."));
            break;
        case UIEasyInstallDownloader::Stage::Downloading:
            setStageLabelState(1, tr("OK"));
            setStageLabelState(2, tr("W toku..."));
            break;
        case UIEasyInstallDownloader::Stage::Verifying:
            setStageLabelState(2, tr("Zakonczono"));
            setStageLabelState(3, tr("Liczenie SHA-256..."));
            m_pDlBar->setRange(0, 0);
            break;
        case UIEasyInstallDownloader::Stage::Done:
            m_pDlBar->setRange(0, 100);
            m_pDlBar->setValue(100);
            setStageLabelState(3, tr("Zgodna"));
            break;
        case UIEasyInstallDownloader::Stage::Failed:
            m_pDlBar->setRange(0, 100);
            setStageLabelState(3, tr("BLAD"));
            break;
        default:
            break;
    }
    updateNavigation();
}

void UIEasyInstallDialog::sltDownloadProgress(qint64 iReceived, qint64 iTotal, double dSpeedMBps)
{
    if (iTotal > 0)
    {
        m_pDlBar->setRange(0, 100);
        m_pDlBar->setValue(qBound(0, static_cast<int>((iReceived * 100) / iTotal), 100));
        m_pDlStatsLabel->setText(QStringLiteral("%1 MB / %2 MB  (%3 MB/s)")
                                     .arg(iReceived / (1024 * 1024))
                                     .arg(iTotal / (1024 * 1024))
                                     .arg(dSpeedMBps, 0, 'f', 1));
    }
    else
    {
        m_pDlBar->setRange(0, 0);
        m_pDlStatsLabel->setText(QStringLiteral("%1 MB  (%2 MB/s)")
                                     .arg(iReceived / (1024 * 1024))
                                     .arg(dSpeedMBps, 0, 'f', 1));
    }
}

void UIEasyInstallDialog::sltDownloadCompleted(const QString &strFinalPath, const QString &strVerifiedSha256)
{
    m_fDownloadSucceeded = true;
    m_strVerifiedIsoPath = strFinalPath;
    m_pDlFileLabel->setText(strFinalPath);
    m_pDlStatusBanner->setText(
        tr("Zweryfikowano SHA-256: %1\nKliknij 'Utworz VM i zakoncz', aby podpiac obraz do nowej maszyny.")
            .arg(strVerifiedSha256));
    updateNavigation();
}

void UIEasyInstallDialog::sltDownloadFailed(const QString &strError)
{
    m_fDownloadSucceeded = false;
    m_pDlStatusBanner->setText(strError);
    updateNavigation();
}

void UIEasyInstallDialog::sltDownloadCanceled()
{
    m_fDownloadSucceeded = false;
    m_pDlStatusBanner->setText(tr("Pobieranie anulowane. Plik .part mozna wznowic lub usunac recznie."));
    updateNavigation();
}

bool UIEasyInstallDialog::createVmWithIso(const QString &strIsoPath, QString *pstrError)
{
    CVirtualBox vbox = gpGlobalSession->virtualBox();
    const QString strName = m_pVmNameEdit->text().trimmed();
    if (strName.isEmpty())
    {
        if (pstrError)
            *pstrError = tr("Podaj nazwe maszyny.");
        return false;
    }

    QVector<QString> groups;
    if (!m_strMachineGroup.isEmpty())
        groups << m_strMachineGroup;

    const QString strOsType = m_selectedEntry.guestOsTypeId.isEmpty()
                            ? QStringLiteral("Other_64")
                            : m_selectedEntry.guestOsTypeId;

    const QString strSettingsFile = vbox.ComposeMachineFilename(strName,
                                                                m_strMachineGroup,
                                                                QString(),
                                                                vbox.GetSystemProperties().GetDefaultMachineFolder());
    CMachine comMachine = vbox.CreateMachine(strSettingsFile,
                                             strName,
                                             KPlatformArchitecture_x86,
                                             groups,
                                             strOsType,
                                             QString(),
                                             QString(),
                                             QString(),
                                             QString());
    if (!vbox.isOk() || comMachine.isNull())
    {
        if (pstrError)
            *pstrError = tr("CreateMachine nie powiodlo sie.");
        return false;
    }

    comMachine.ApplyDefaults(QString());
    comMachine.SetMemorySize(static_cast<ULONG>(m_pRamSlider->value() * 1024));
    comMachine.SetCPUCount(static_cast<ULONG>(m_pCpuSlider->value()));

    CFirmwareSettings comFw = comMachine.GetFirmwareSettings();
    comFw.SetFirmwareType(m_pEfiCheck->isChecked() ? KFirmwareType_EFI : KFirmwareType_BIOS);
    if (m_pCpuSlider->value() > 1)
        comFw.SetIOAPICEnabled(true);

    if (m_pTpmCheck->isChecked())
    {
        CTrustedPlatformModule comTpm = comMachine.GetTrustedPlatformModule();
        if (comTpm.isNotNull())
            comTpm.SetType(KTpmType_v2_0);
    }

    CGraphicsAdapter comGfx = comMachine.GetGraphicsAdapter();
    comGfx.SetVRAMSize(qMax(comGfx.GetVRAMSize(),
                            static_cast<ULONG>(UIGuestOSTypeHelpers::requiredVideoMemory(strOsType) / _1M)));

    vbox.RegisterMachine(comMachine);
    if (!vbox.isOk())
    {
        if (pstrError)
            *pstrError = tr("RegisterMachine nie powiodlo sie.");
        return false;
    }

    /* Attach new VDI disk + verified ISO: */
    const QString strDiskPath = QDir(QFileInfo(strSettingsFile).absolutePath()).filePath(strName + ".vdi");
    const qint64 cbDisk = static_cast<qint64>(m_pDiskSlider->value()) * 1024LL * 1024LL * 1024LL;
    CMedium comDisk = vbox.CreateMedium(QStringLiteral("VDI"), strDiskPath, KAccessMode_ReadWrite, KDeviceType_HardDisk);
    if (comDisk.isNotNull())
    {
        QVector<KMediumVariant> variants;
        variants << KMediumVariant_Standard;
        CProgress comProgress = comDisk.CreateBaseStorage(cbDisk, variants);
        if (comProgress.isNotNull())
            comProgress.WaitForCompletion(-1);
    }

    CMedium comIso = vbox.OpenMedium(strIsoPath, KDeviceType_DVD, KAccessMode_ReadOnly, false);

    CSession comSession;
    comSession.createInstance(CLSID_Session);
    comMachine.LockMachine(comSession, KLockType_Write);
    CMachine comMutable = comSession.GetMachine();
    if (comMutable.isNotNull())
    {
        CStorageController comSata = comMutable.GetStorageControllerByName(QStringLiteral("SATA"));
        if (comSata.isNull())
            comSata = comMutable.AddStorageController(QStringLiteral("SATA"), KStorageBus_SATA);
        if (comSata.isNotNull())
        {
            if (comSata.GetPortCount() < 2)
                comSata.SetPortCount(2);
            if (comDisk.isNotNull())
                comMutable.AttachDevice(comSata.GetName(), 0, 0, KDeviceType_HardDisk, comDisk);
            if (comIso.isNotNull())
                comMutable.AttachDevice(comSata.GetName(), 1, 0, KDeviceType_DVD, comIso);
        }
        comMutable.SetBootOrder(1, KDeviceType_DVD);
        comMutable.SetBootOrder(2, KDeviceType_HardDisk);
        comMutable.SetBootOrder(3, KDeviceType_Null);
        comMutable.SetBootOrder(4, KDeviceType_Null);
        comMutable.SaveSettings();
    }
    comSession.UnlockMachine();

    m_strCreatedMachineId = comMachine.GetId().toString();
    return true;
}
