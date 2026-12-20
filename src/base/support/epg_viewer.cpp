/*
 * Copyright (c) 2026 by Thomas Neder (https://github.com/tomneda)
 *
 * DABstar is free software; you can redistribute it and/or modify it under the terms of the GNU General Public License
 * as published by the Free Software Foundation; either version 2 of the License, or any later version.
 *
 * DABstar is distributed in the hope that it will be useful, but WITHOUT ANY WARRANTY; without even the implied warranty of
 * MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE. See the GNU General Public License for more details.
 *
 * You should have received a copy of the GNU General Public License along with DABstar. If not, write to the Free Software
 * Foundation, Inc. 59 Temple Place, Suite 330, Boston, MA  02111-1307  USA
 */
#include "epg_viewer.h"
#include "epg_manager.h"
#include "gui_helpers.h"
#include "logo_cache.h"
#include "setting_helper.h"
#include "qt_compat.h"
#include <QHeaderView>
#include <QLabel>
#include <QListWidget>
#include <QPushButton>
#include <QScrollBar>
#include <QPainter>
#include <QSplitter>
#include <QTabBar>
#include <QTableWidget>
#include <QTextBrowser>
#include <QTimeZone>
#include <QApplication>
#include <QStyledItemDelegate>
#include <QHBoxLayout>
#include <QVBoxLayout>
#include <optional>
#include <utility>

namespace
{
enum EColumn : i32
{
  ColTime = 0,
  ColDuration,
  ColTitle,
  ColNum
};

// The global style sheet sets the text color of the list items (and their background), so the colors set to the items
// would be ignored. This delegate draws the text (and background) of not selected items with own colors itself.
class ServiceItemDelegate : public QStyledItemDelegate
{
public:
  using QStyledItemDelegate::QStyledItemDelegate;

  void paint(QPainter* const ipPainter, const QStyleOptionViewItem& iOption, const QModelIndex& iIndex) const override
  {
    const QVariant foreground = iIndex.data(Qt::ForegroundRole);
    const QVariant background = iIndex.data(Qt::BackgroundRole);

    if ((!foreground.isValid() && !background.isValid()) || (iOption.state & QStyle::State_Selected))
    {
      QStyledItemDelegate::paint(ipPainter, iOption, iIndex);
      return;
    }

    QStyleOptionViewItem opt(iOption);
    initStyleOption(&opt, iIndex);
    const QWidget* const pWidget = opt.widget;
    QStyle* const pStyle = (pWidget != nullptr ? pWidget->style() : QApplication::style());
    const QRect textRect = pStyle->subElementRect(QStyle::SE_ItemViewItemText, &opt, pWidget);
    const QString text = opt.text;
    opt.text.clear();

    pStyle->drawControl(QStyle::CE_ItemViewItem, &opt, ipPainter, pWidget); // background (of the style sheet) and icon

    if (background.isValid()) // only used for items without icon (the ensemble headers)
    {
      ipPainter->fillRect(opt.rect, background.value<QBrush>());
    }

    ipPainter->save();
    ipPainter->setFont(opt.font);
    ipPainter->setPen(foreground.isValid() ? foreground.value<QBrush>().color() : opt.palette.color(QPalette::Text));
    const QFontMetrics fm(opt.font);
    ipPainter->drawText(textRect, (i32)(opt.displayAlignment | Qt::AlignVCenter), fm.elidedText(text, opt.textElideMode, textRect.width()));
    ipPainter->restore();
  }
};
}

EpgViewer::EpgViewer(const EpgManager* const ipEpgManager)
  : QWidget(nullptr)
  , mpEpgManager(ipEpgManager)
{
  setWindowTitle(PRJ_NAME " - EPG");
  setWindowFlag(Qt::Tool, true); // does not generate a task bar icon
  setAttribute(Qt::WA_QuitOnClose, false);

  mpOutdatedHint = new QLabel(this);
  mpOutdatedHint->setWordWrap(true);
  mpOutdatedHint->setStyleSheet("QLabel { background-color: #A03030; color: white; padding: 4px; border-radius: 3px; }");
  mpOutdatedHint->setVisible(false);

  mpBtnEpgOnly = new QPushButton("EPG only", this);
  mpBtnEpgOnly->setCheckable(true);
  mpBtnEpgOnly->setChecked(Settings::EpgViewer::varEpgOnly.read().toBool());
  mpBtnEpgOnly->setStyleSheet(get_filter_chip_style_sheet());
  mpBtnEpgOnly->setFocusPolicy(Qt::NoFocus);
  mpBtnEpgOnly->setToolTip("Show only the services with programme information");

  mpBtnTarget = new QPushButton(this);
  mpBtnTarget->setIcon(QIcon(":/res/icons/target.svg"));
  mpBtnTarget->setIconSize(QSize(14, 14));
  mpBtnTarget->setStyleSheet(get_filter_chip_style_sheet());
  mpBtnTarget->setFocusPolicy(Qt::NoFocus);
  mpBtnTarget->setToolTip("Select the currently played service and scroll the service list to show it in the center");

  mpServiceList = new QListWidget(this);
  mpServiceList->setIconSize(QSize(cLogoSize, cLogoSize));
  mpServiceList->setMinimumWidth(120);
  mpServiceList->setItemDelegate(new ServiceItemDelegate(mpServiceList));

  mpDayBar = new QTabBar(this);
  mpDayBar->setExpanding(false);
  mpDayBar->setUsesScrollButtons(true);

  mpProgrammeTable = new QTableWidget(0, ColNum, this);
  mpProgrammeTable->setHorizontalHeaderLabels({ "Time", "Duration", "Programme" });
  mpProgrammeTable->setSelectionBehavior(QAbstractItemView::SelectRows);
  mpProgrammeTable->setSelectionMode(QAbstractItemView::SingleSelection);
  mpProgrammeTable->setEditTriggers(QAbstractItemView::NoEditTriggers);
  mpProgrammeTable->setWordWrap(false);
  mpProgrammeTable->verticalHeader()->hide();
  mpProgrammeTable->verticalHeader()->setDefaultSectionSize(0); // use minimum possible row height (like in the ensemble list)
  mpProgrammeTable->horizontalHeader()->setSectionResizeMode(ColTime, QHeaderView::ResizeToContents);
  mpProgrammeTable->horizontalHeader()->setSectionResizeMode(ColDuration, QHeaderView::ResizeToContents);
  mpProgrammeTable->horizontalHeader()->setStretchLastSection(true);

  mpDetails = new QTextBrowser(this);
  mpDetails->setOpenExternalLinks(true);

  mpSplitterV = new QSplitter(Qt::Vertical, this);
  mpSplitterV->addWidget(mpProgrammeTable);
  mpSplitterV->addWidget(mpDetails);
  mpSplitterV->setStretchFactor(0, 3);
  mpSplitterV->setStretchFactor(1, 1);
  mpSplitterV->setChildrenCollapsible(false);

  auto* const pRight = new QWidget(this);
  auto* const pRightLayout = new QVBoxLayout(pRight);
  pRightLayout->setContentsMargins(0, 0, 0, 0);
  pRightLayout->addWidget(mpDayBar);
  pRightLayout->addWidget(mpSplitterV);

  auto* const pChipLayout = new QHBoxLayout();
  pChipLayout->setContentsMargins(0, 0, 0, 0);
  pChipLayout->addWidget(mpBtnEpgOnly);
  pChipLayout->addStretch();
  pChipLayout->addWidget(mpBtnTarget);

  auto* const pLeft = new QWidget(this);
  auto* const pLeftLayout = new QVBoxLayout(pLeft);
  pLeftLayout->setContentsMargins(0, 0, 0, 0);
  pLeftLayout->addLayout(pChipLayout);
  pLeftLayout->addWidget(mpServiceList);

  mpSplitterH = new QSplitter(Qt::Horizontal, this);
  mpSplitterH->addWidget(pLeft);
  mpSplitterH->addWidget(pRight);
  mpSplitterH->setStretchFactor(0, 0);
  mpSplitterH->setStretchFactor(1, 1);
  mpSplitterH->setChildrenCollapsible(false);

  auto* const pLayout = new QVBoxLayout(this);
  pLayout->setContentsMargins(4, 4, 4, 4);
  pLayout->addWidget(mpOutdatedHint);
  pLayout->addWidget(mpSplitterH, 1);

  resize(900, 600);
  Settings::EpgViewer::posAndSize.read_widget_geometry(this);

  if (!mpSplitterH->restoreState(Settings::EpgViewer::varSplitterStateH.read().toByteArray()))
  {
    mpSplitterH->setSizes({ 220, std::max(300, width() - 220) });
  }
  mpSplitterV->restoreState(Settings::EpgViewer::varSplitterStateV.read().toByteArray());

  connect(mpBtnEpgOnly, &QPushButton::toggled, this, [this](const bool iChecked)
  {
    Settings::EpgViewer::varEpgOnly.write(iChecked);
    slot_update();
  });
  connect(mpBtnTarget, &QPushButton::clicked, this, &EpgViewer::_slot_target_played_service);
  connect(mpServiceList, &QListWidget::itemSelectionChanged, this, &EpgViewer::_slot_service_selected);
  connect(mpServiceList, &QListWidget::itemDoubleClicked, this, &EpgViewer::_slot_service_double_clicked);
  connect(mpDayBar, &QTabBar::currentChanged, this, &EpgViewer::_slot_day_selected);
  connect(mpProgrammeTable, &QTableWidget::itemSelectionChanged, this, &EpgViewer::_slot_programme_selected);
  connect(&mHighlightTimer, &QTimer::timeout, this, &EpgViewer::_update_highlight);

  _update_ensembles();
  slot_update();
}

EpgViewer::~EpgViewer()
{
  mHighlightTimer.stop();
  Settings::EpgViewer::posAndSize.write_widget_geometry(this);
  Settings::EpgViewer::varSplitterStateH.write(mpSplitterH->saveState());
  Settings::EpgViewer::varSplitterStateV.write(mpSplitterV->saveState());
}

void EpgViewer::hideEvent(QHideEvent* const ipEvent)
{
  mHighlightTimer.stop();
  Settings::EpgViewer::posAndSize.write_widget_geometry(this);
  Settings::EpgViewer::varSplitterStateH.write(mpSplitterH->saveState());
  Settings::EpgViewer::varSplitterStateV.write(mpSplitterV->saveState());
  QWidget::hideEvent(ipEvent);
}

void EpgViewer::show_and_raise()
{
  mScrollToCurrent = true;
  slot_update();
  show();
  _scroll_to_selected_service();
  raise();
  activateWindow();
  mHighlightTimer.start(cHighlightUpdateIntervalMs);
}

void EpgViewer::set_frozen(const bool iFrozen)
{
  if (iFrozen == mIsFrozen)
  {
    return;
  }

  mIsFrozen = iFrozen;
  mpSplitterH->setEnabled(!iFrozen); // the window itself can still be moved and closed

  if (!iFrozen)
  {
    slot_update();

    if (mScrollToPlayedPending)
    {
      mScrollToPlayedPending = false;
      _scroll_to_played_service();
    }
  }
}

void EpgViewer::set_show_all_services(const bool iShowAll)
{
  if (iShowAll == mShowAllServices)
  {
    return;
  }

  mShowAllServices = iShowAll;
  mpBtnEpgOnly->setVisible(iShowAll);
  slot_update();
}

void EpgViewer::set_current_ensemble(const QString& iChannel, const QString& iLocation, const QString& iEnsembleLabel, const EEpgService iEpgService,
                                     const u8 iEcc)
{
  mEnsembles.front().channel = iChannel;
  mEnsembles.front().ecc = iEcc;
  mEnsembles.front().location = iLocation;
  mEnsembles.front().epgService = iEpgService;
  mEnsembles.front().ensembleLabel = iEnsembleLabel.trimmed();
  set_other_ensembles(std::move(mOtherEnsembles)); // the current ensemble is not shown as other ensemble
}

void EpgViewer::set_other_ensembles(std::vector<SOtherEnsemble>&& iEnsembles)
{
  const QString selectedChannel = mEnsembles[mSelectedEnsembleIdx].channel;
  const bool wasCurrentSelected = (mSelectedEnsembleIdx == 0);

  if (&iEnsembles != &mOtherEnsembles)
  {
    mOtherEnsembles = std::move(iEnsembles);
  }
  _update_ensembles();

  // keep the selected ensemble if it is still shown (a former other ensemble can be the current one now)
  mSelectedEnsembleIdx = 0;
  if (!wasCurrentSelected && !selectedChannel.isEmpty())
  {
    for (usize idx = 0; idx < mEnsembles.size(); ++idx)
    {
      if (mEnsembles[idx].channel == selectedChannel)
      {
        mSelectedEnsembleIdx = idx;
        break;
      }
    }
    if (mEnsembles[mSelectedEnsembleIdx].channel != selectedChannel)
    {
      mSelectedSId = 0; // select the first service
    }
  }

  slot_update();
}

void EpgViewer::_update_ensembles()
{
  SEnsemble current{ .channel = QString(), .location = QString(), .ensembleLabel = QString(), .epgService = EEpgService::Unknown, .ecc = 0, .pEpgManager = mpEpgManager };
  if (!mEnsembles.empty())
  {
    current = mEnsembles.front();
  }

  mEnsembles.clear();
  mEnsembles.emplace_back(std::move(current));

  for (const SOtherEnsemble& other : mOtherEnsembles)
  {
    // an ensemble on the channel of the current ensemble is kept, it is shown until the current ensemble has services (see _update_service_list())
    if (other.pEpgManager == nullptr || (other.pEpgManager->get_selectable_service_ids().empty() && !other.pEpgManager->has_outdated_data_only()))
    {
      continue;
    }

    mEnsembles.push_back({ .channel = other.channel, .location = other.location, .ensembleLabel = other.ensembleLabel, .epgService = other.epgService, .ecc = other.ecc, .pEpgManager = other.pEpgManager.get() });
  }

  mSelectedEnsembleIdx = std::min(mSelectedEnsembleIdx, mEnsembles.size() - 1);
}

// the outdated programmes are shown if no current ones are available (e.g. of old recordings)
EpgManager::EData EpgViewer::_get_shown_data(const usize iEnsembleIdx) const
{
  return (mEnsembles[iEnsembleIdx].pEpgManager->has_outdated_data_only() ? EpgManager::EData::Outdated : EpgManager::EData::Current);
}

// The ensembles are shown sorted by their titles, the current ensemble is not moved to the top, so the ensemble blocks
// keep their positions in the list when another ensemble is selected.
std::vector<usize> EpgViewer::_get_display_order() const
{
  std::vector<usize> order(mEnsembles.size());
  for (usize idx = 0; idx < order.size(); ++idx)
  {
    order[idx] = idx;
  }

  std::ranges::stable_sort(order, [this](const usize iA, const usize iB)
  {
    const i32 cmp = _get_ensemble_title(mEnsembles[iA]).compare(_get_ensemble_title(mEnsembles[iB]), Qt::CaseInsensitive);
    return cmp != 0 ? cmp < 0 : mEnsembles[iA].channel < mEnsembles[iB].channel;
  });
  return order;
}

QString EpgViewer::_get_ensemble_title(const SEnsemble& iEnsemble)
{
  if (iEnsemble.ensembleLabel.isEmpty())
  {
    return iEnsemble.location.isEmpty() ? QString("Current ensemble") : iEnsemble.location;
  }
  return iEnsemble.location.isEmpty() ? iEnsemble.ensembleLabel : QString("%1 (%2)").arg(iEnsemble.ensembleLabel, iEnsemble.location);
}

// Selects the newly played service and scrolls the list to it (like the target chip), a frozen viewer does this when it is unfrozen
void EpgViewer::set_current_service(const u32 iSId)
{
  if (iSId == 0)
  {
    return;
  }

  mPlayedSId = iSId;

  if (mSelectedEnsembleIdx != 0 || iSId != mSelectedSId)
  {
    mSelectedEnsembleIdx = 0;
    mSelectedSId = iSId;
    mSelectedDay = QDate();
    mScrollToCurrent = true;
    slot_update();
  }

  if (mIsFrozen)
  {
    mScrollToPlayedPending = true;
  }
  else
  {
    _scroll_to_played_service();
  }
}

void EpgViewer::_scroll_to_played_service() const
{
  if (QListWidgetItem* const pItem = _find_service_item(0, mPlayedSId);
      pItem != nullptr)
  {
    mpServiceList->scrollToItem(pItem, QAbstractItemView::PositionAtCenter);
  }
}

void EpgViewer::slot_update()
{
  if (mIsUpdating || mIsFrozen) // a frozen viewer is updated when it is unfrozen
  {
    return;
  }

  mIsUpdating = true;
  _update_outdated_hint();
  _update_service_list();
  _update_day_bar();
  _update_programme_table();
  mIsUpdating = false;
}

QDateTime EpgViewer::_to_display_time(const QDateTime& iUtc) const
{
  if (Settings::Config::cbUseUtcTime.read().toBool())
  {
    return iUtc.toTimeZone(utc_time_zone());
  }
  // show the times in the local time of the ensemble, as the programmes are billed in this time
  return iUtc.toTimeZone(time_zone_from_offset(_selected_epg_manager().get_lto_minutes() * 60));
}

void EpgViewer::_update_outdated_hint()
{
  const EpgManager::EData shownData = _get_shown_data(mSelectedEnsembleIdx);
  if (shownData != mShownData)
  {
    mShownData = shownData;
    mSelectedDay = QDate();
    mScrollToCurrent = true;
  }

  if (mShownData == EpgManager::EData::Current)
  {
    mpOutdatedHint->setVisible(false);
    return;
  }

  if (mSelectedEnsembleIdx == 0)
  {
    mpOutdatedHint->setText(QString("No current programme information received, only outdated one (ensemble time %1). It is shown here for information.")
                              .arg(_to_display_time(_selected_epg_manager().get_current_time()).toString("ddd dd.MM.yyyy hh:mm")));
  }
  else
  {
    mpOutdatedHint->setText("Only outdated programme information of this ensemble is cached. It is shown here for information.");
  }
  mpOutdatedHint->setVisible(true);
}

void EpgViewer::_update_service_list()
{
  std::vector<std::vector<u32>> SIdsOfEnsembles(mEnsembles.size());
  usize numEnsemblesWithServices = 0;

  for (usize idx = 0; idx < mEnsembles.size(); ++idx)
  {
    const EpgManager& epgManager = *mEnsembles[idx].pEpgManager;
    const EpgManager::EData shownData = _get_shown_data(idx);
    const bool epgOnly = (!mShowAllServices || mpBtnEpgOnly->isChecked());
    SIdsOfEnsembles[idx] = (epgOnly ? epgManager.get_service_ids(shownData) : epgManager.get_selectable_service_ids(shownData));

    // the (cached) other ensemble on the channel of the current ensemble is only shown until the current ensemble has services
    if (idx > 0 && !mEnsembles[idx].channel.isEmpty() && mEnsembles[idx].channel == mEnsembles.front().channel
        && !mEnsembles.front().pEpgManager->get_selectable_service_ids(_get_shown_data(0)).empty())
    {
      SIdsOfEnsembles[idx].clear();
    }
    if (!SIdsOfEnsembles[idx].empty())
    {
      ++numEnsemblesWithServices;
    }
  }

  // the selected cached ensemble on the channel of the current ensemble is replaced by the current one
  if (mSelectedEnsembleIdx > 0 && SIdsOfEnsembles[mSelectedEnsembleIdx].empty() && mEnsembles[mSelectedEnsembleIdx].channel == mEnsembles.front().channel)
  {
    mSelectedEnsembleIdx = 0;
  }

  // keep the current selection if possible, else take the first service with programmes (or the first service at all)
  if (const auto& SIds = SIdsOfEnsembles[mSelectedEnsembleIdx];
      std::ranges::find(SIds, mSelectedSId) == SIds.cend())
  {
    std::optional<std::pair<usize, u32>> first;
    std::optional<std::pair<usize, u32>> firstWithProgrammes;

    for (usize idx = 0; idx < SIdsOfEnsembles.size() && !firstWithProgrammes.has_value(); ++idx)
    {
      for (const u32 SId : SIdsOfEnsembles[idx])
      {
        if (!first.has_value())
        {
          first = { idx, SId };
        }
        if (mEnsembles[idx].pEpgManager->has_programmes(SId, _get_shown_data(idx)))
        {
          firstWithProgrammes = { idx, SId };
          break;
        }
      }
    }

    if (const auto selected = (firstWithProgrammes.has_value() ? firstWithProgrammes : first);
        selected.has_value())
    {
      mSelectedEnsembleIdx = selected->first;
      mSelectedSId = selected->second;
      mSelectedDay = QDate();
      mScrollToCurrent = true;
    }
    _update_outdated_hint(); // the selected ensemble could have changed
  }

  // The list is rebuilt with each EPG update, so keep the scroll position (the user could scroll in the list right now).
  // Setting the current item would scroll to it, so the auto scroll is switched off while rebuilding.
  const i32 scrollPos = mpServiceList->verticalScrollBar()->value();
  mpServiceList->setAutoScroll(false);
  mpServiceList->clear();

  for (const usize idx : _get_display_order())
  {
    const EpgManager& epgManager = *mEnsembles[idx].pEpgManager;

    if (SIdsOfEnsembles[idx].empty())
    {
      continue;
    }

    if (numEnsemblesWithServices > 1) // the services are grouped by the ensembles
    {
      const bool noEpgService = (mEnsembles[idx].epgService == EEpgService::None);
      auto* const pHeader = new QListWidgetItem(_get_ensemble_title(mEnsembles[idx]) + (noEpgService ? " (no EPG)" : ""), mpServiceList);
      pHeader->setFlags(Qt::ItemIsEnabled); // not selectable
      QFont font = pHeader->font();
      font.setBold(true);
      pHeader->setFont(font);
      pHeader->setBackground(QColor(idx == 0 ? cCurHeaderBgColor : cHeaderBgColor)); // the current ensemble is highlighted
      pHeader->setForeground(QColor(cHeaderTextColor));
    }

    for (const u32 SId : SIdsOfEnsembles[idx])
    {
      auto* const pItem = new QListWidgetItem(epgManager.get_service_label(SId), mpServiceList);
      pItem->setData(cRoleSId, SId);
      pItem->setData(cRoleEnsembleIdx, (qulonglong)idx);
      const QString sidHex = QString::number(SId, 16).toUpper();
      pItem->setToolTip(QString("<html><head/><body><p><span style=\"font-weight:700;\">SId 0x%1</span></p>"
                                "<p>Double-click to select this service.<br>Grey: no programme information received yet.<br>"
                                "Dark grey italic: the ensemble carries no EPG service.</p></body></html>").arg(sidHex));

      if (!epgManager.has_programmes(SId, _get_shown_data(idx)))
      {
        if (mEnsembles[idx].epgService == EEpgService::None)
        {
          pItem->setForeground(QColor(cNoEpgServiceTextColor));
          QFont font = pItem->font();
          font.setItalic(true);
          pItem->setFont(font);
        }
        else
        {
          pItem->setForeground(QColor(cNoProgrammesTextColor));
        }
      }

      if (const QPixmap logo = _get_logo(idx, SId); !logo.isNull())
      {
        pItem->setIcon(QIcon(logo.scaled(cLogoSize, cLogoSize, Qt::KeepAspectRatio, Qt::SmoothTransformation)));
      }
      else // placeholder with the initials (like in the service list) as long as no logo is available
      {
        pItem->setIcon(QIcon(_create_logo_placeholder(pItem->text())));
      }

      if (idx == mSelectedEnsembleIdx && SId == mSelectedSId)
      {
        pItem->setSelected(true);
        mpServiceList->setCurrentItem(pItem);
      }
    }
  }

  mpServiceList->setAutoScroll(true);
  mpServiceList->doItemsLayout(); // else the scroll range is not updated yet and the position would be limited to 0
  mpServiceList->verticalScrollBar()->setValue(scrollPos);
}

// The logo received with the EPG data of the ensemble, else the cached one (like in the service list)
QPixmap EpgViewer::_get_logo(const usize iEnsembleIdx, const u32 iSId) const
{
  const SEnsemble& ensemble = mEnsembles[iEnsembleIdx];

  if (QPixmap logo = ensemble.pEpgManager->get_logo(iSId, cLogoSize); !logo.isNull())
  {
    return logo;
  }

  if (!mLogoProvider || ensemble.ecc == 0)
  {
    return {};
  }

  const QImage logo = mLogoProvider(ensemble.ecc, iSId);
  return (logo.isNull() ? QPixmap() : QPixmap::fromImage(LogoCache::to_square(logo)));
}

QListWidgetItem* EpgViewer::_find_service_item(const usize iEnsembleIdx, const u32 iSId) const
{
  for (i32 row = 0; row < mpServiceList->count(); ++row)
  {
    QListWidgetItem* const pItem = mpServiceList->item(row);
    if (pItem->data(cRoleSId).isValid() && pItem->data(cRoleSId).toUInt() == iSId
        && pItem->data(cRoleEnsembleIdx).toULongLong() == iEnsembleIdx)
    {
      return pItem;
    }
  }
  return nullptr;
}

void EpgViewer::_scroll_to_selected_service() const
{
  if (QListWidgetItem* const pItem = mpServiceList->currentItem();
      pItem != nullptr)
  {
    mpServiceList->scrollToItem(pItem, QAbstractItemView::PositionAtCenter);
  }
}

QPixmap EpgViewer::_create_logo_placeholder(const QString& iServiceLabel) const
{
  const f64 dpr = devicePixelRatioF();
  QPixmap pixmap(QSize(cLogoSize, cLogoSize) * dpr);
  pixmap.setDevicePixelRatio(dpr);
  pixmap.fill(Qt::transparent);

  QPainter painter(&pixmap);
  painter.setRenderHint(QPainter::Antialiasing);
  draw_logo_placeholder(painter, QRect(0, 0, cLogoSize, cLogoSize), iServiceLabel, mpServiceList->font(), 5);
  return pixmap;
}

void EpgViewer::_update_day_bar()
{
  mShownProgrammes = _selected_epg_manager().get_programmes(mSelectedSId, mShownData);

  mDays.clear();
  for (const auto& p : mShownProgrammes)
  {
    const QDate day = _to_display_time(p.startTime).date();
    if (mDays.empty() || mDays.back() != day) // the programmes are sorted by the start time
    {
      mDays.push_back(day);
    }
  }

  const QDate today = _to_display_time(_selected_epg_manager().get_current_time()).date();

  if (std::ranges::find(mDays, mSelectedDay) == mDays.cend())
  {
    // prefer today, else the first day with programmes
    mSelectedDay = (std::ranges::find(mDays, today) != mDays.cend() ? today : (mDays.empty() ? QDate() : mDays.front()));
    mScrollToCurrent = true;
  }

  while (mpDayBar->count() > 0)
  {
    mpDayBar->removeTab(0);
  }

  // "Today" and "Tomorrow" refer to the system time, as the ensemble time of an older recording is not the current day
  const QDate systemToday = _to_display_time(QDateTime::currentDateTimeUtc()).date();

  for (usize i = 0; i < mDays.size(); ++i)
  {
    const QDate& day = mDays[i];
    QString text = QLocale().toString(day, "ddd dd.MM.");
    if (day == systemToday)
    {
      text = "Today";
    }
    else if (day == systemToday.addDays(1))
    {
      text = "Tomorrow";
    }
    mpDayBar->addTab(text);
    if (day == mSelectedDay)
    {
      mpDayBar->setCurrentIndex((i32)i);
    }
  }
}

void EpgViewer::_update_programme_table()
{
  // only keep the programmes of the selected day
  std::vector<Spi::SProgramme> dayProgrammes;
  for (const auto& p : mShownProgrammes)
  {
    if (_to_display_time(p.startTime).date() == mSelectedDay)
    {
      dayProgrammes.push_back(p);
    }
  }
  mShownProgrammes = std::move(dayProgrammes);

  const i32 selectedRow = mpProgrammeTable->currentRow();

  mpProgrammeTable->clearContents();
  mpProgrammeTable->setRowCount((i32)mShownProgrammes.size());

  for (i32 row = 0; row < (i32)mShownProgrammes.size(); ++row)
  {
    const Spi::SProgramme& p = mShownProgrammes[row];
    QString timeStr = _to_display_time(p.startTime).toString("hh:mm");
    if (const QDateTime stop = p.stop_time(); stop.isValid())
    {
      timeStr += " - " + _to_display_time(stop).toString("hh:mm");
    }

    QString title = p.names.best();
    if (!p.isOnAir)
    {
      title += " (off-air)";
    }

    auto* const pTimeItem = new QTableWidgetItem(timeStr);
    auto* const pDurationItem = new QTableWidgetItem(_get_duration_str(p.durationSec));
    auto* const pTitleItem = new QTableWidgetItem(title);
    pDurationItem->setTextAlignment(Qt::AlignRight | Qt::AlignVCenter);
    pTitleItem->setToolTip(p.shortDescription.isEmpty() ? p.longDescription : p.shortDescription);

    mpProgrammeTable->setItem(row, ColTime, pTimeItem);
    mpProgrammeTable->setItem(row, ColDuration, pDurationItem);
    mpProgrammeTable->setItem(row, ColTitle, pTitleItem);
  }

  if (selectedRow >= 0 && selectedRow < mpProgrammeTable->rowCount() && !mScrollToCurrent)
  {
    mpProgrammeTable->selectRow(selectedRow);
  }

  _update_highlight();

  if (mpProgrammeTable->currentRow() < 0)
  {
    mpDetails->clear();
    if (mShownProgrammes.empty())
    {
      mpDetails->setText(mEnsembles[mSelectedEnsembleIdx].epgService == EEpgService::None
                         ? "This ensemble carries no EPG service (at the last reception), so no programme information is expected."
                         : "No programme information received yet.");
    }
  }
}

void EpgViewer::_update_highlight()
{
  const QDateTime now = _selected_epg_manager().get_current_time();
  const QPalette pal = mpProgrammeTable->palette();
  i32 currentRow = -1;

  for (i32 row = 0; row < (i32)mShownProgrammes.size(); ++row)
  {
    const Spi::SProgramme& p = mShownProgrammes[row];
    const QDateTime stop = p.stop_time();
    const bool isPast = stop.isValid() && stop <= now;
    const bool isCurrent = p.startTime <= now && stop.isValid() && now < stop;

    if (isCurrent)
    {
      currentRow = row;
    }

    for (i32 col = 0; col < ColNum; ++col)
    {
      QTableWidgetItem* const pItem = mpProgrammeTable->item(row, col);
      if (pItem == nullptr)
      {
        continue;
      }

      QFont font = pItem->font();
      font.setBold(isCurrent);
      pItem->setFont(font);
      pItem->setForeground(isPast ? pal.color(QPalette::Disabled, QPalette::Text) : pal.color(QPalette::Active, QPalette::Text));
      pItem->setBackground(isCurrent ? QBrush(QColor(0x40, 0x88, 0x70, 0x60)) : QBrush());
    }
  }

  if (mScrollToCurrent && mpProgrammeTable->rowCount() > 0)
  {
    mScrollToCurrent = false;
    const i32 row = (currentRow >= 0 ? currentRow : 0);
    mpProgrammeTable->selectRow(row);
    mpProgrammeTable->scrollToItem(mpProgrammeTable->item(row, ColTitle), QAbstractItemView::PositionAtCenter);
  }
}

void EpgViewer::_show_details(const i32 iRow)
{
  if (iRow < 0 || iRow >= (i32)mShownProgrammes.size())
  {
    mpDetails->clear();
    return;
  }

  const Spi::SProgramme& p = mShownProgrammes[iRow];
  QString html = "<h3>" + p.names.best().toHtmlEscaped() + "</h3>";

  QString timeStr = _to_display_time(p.startTime).toString("ddd dd.MM.yyyy hh:mm");
  if (const QDateTime stop = p.stop_time(); stop.isValid())
  {
    timeStr += " - " + _to_display_time(stop).toString("hh:mm") + " (" + _get_duration_str(p.durationSec) + ")";
  }
  html += "<p><i>" + timeStr.toHtmlEscaped() + "</i></p>";

  if (!p.shortDescription.isEmpty())
  {
    html += "<p>" + p.shortDescription.toHtmlEscaped() + "</p>";
  }
  if (!p.longDescription.isEmpty() && p.longDescription != p.shortDescription)
  {
    html += "<p>" + p.longDescription.toHtmlEscaped().replace("\n", "<br>") + "</p>";
  }
  if (p.isRecommended)
  {
    html += "<p><b>Recommended</b></p>";
  }
  if (!p.isOnAir)
  {
    html += "<p>Not broadcast (off-air)</p>";
  }

  mpDetails->setHtml(html);
}

QString EpgViewer::_get_duration_str(const i32 iSeconds)
{
  if (iSeconds < 0)
  {
    return {};
  }

  const i32 minutes = (iSeconds + 30) / 60;
  if (minutes < 60)
  {
    return QString("%1 min").arg(minutes);
  }
  return QString("%1:%2 h").arg(minutes / 60).arg(minutes % 60, 2, 10, QChar('0'));
}

void EpgViewer::_slot_service_selected()
{
  if (mIsUpdating)
  {
    return;
  }

  const QList<QListWidgetItem*> items = mpServiceList->selectedItems();
  if (items.isEmpty())
  {
    return;
  }

  const u32 SId = items.front()->data(cRoleSId).toUInt();
  const usize ensembleIdx = items.front()->data(cRoleEnsembleIdx).toULongLong();
  if ((SId == mSelectedSId && ensembleIdx == mSelectedEnsembleIdx) || ensembleIdx >= mEnsembles.size())
  {
    return;
  }

  mSelectedEnsembleIdx = ensembleIdx;
  mSelectedSId = SId;
  mSelectedDay = QDate();
  mScrollToCurrent = true;

  mIsUpdating = true;
  _update_outdated_hint();
  _update_day_bar();
  _update_programme_table();
  mIsUpdating = false;
}

// The played service is always of the current ensemble (index 0). It is not selected if it is not shown (e.g. filtered).
void EpgViewer::_slot_target_played_service()
{
  if (mPlayedSId == 0 || _find_service_item(0, mPlayedSId) == nullptr)
  {
    return;
  }

  if (mSelectedEnsembleIdx != 0 || mSelectedSId != mPlayedSId)
  {
    mSelectedEnsembleIdx = 0;
    mSelectedSId = mPlayedSId;
    mSelectedDay = QDate();
    mScrollToCurrent = true;
    slot_update();
  }

  _scroll_to_played_service();
}

void EpgViewer::_slot_service_double_clicked(const QListWidgetItem* const ipItem)
{
  if (ipItem == nullptr || !ipItem->data(cRoleSId).isValid()) // e.g. the header of an ensemble
  {
    return;
  }

  const u32 SId = ipItem->data(cRoleSId).toUInt();
  const usize ensembleIdx = ipItem->data(cRoleEnsembleIdx).toULongLong();

  if (ensembleIdx == 0 || (ensembleIdx < mEnsembles.size() && mEnsembles[ensembleIdx].channel == mEnsembles.front().channel))
  {
    emit signal_service_selected(SId); // the current ensemble (or its cached data shown while the current one has no services yet)
  }
  else if (ensembleIdx < mEnsembles.size() && !mEnsembles[ensembleIdx].channel.isEmpty())
  {
    emit signal_service_of_other_ensemble_selected(mEnsembles[ensembleIdx].channel, SId);
  }
}

void EpgViewer::_slot_day_selected(const i32 iIdx)
{
  if (mIsUpdating || iIdx < 0 || iIdx >= (i32)mDays.size())
  {
    return;
  }

  mSelectedDay = mDays[iIdx];
  mScrollToCurrent = true;

  mIsUpdating = true;
  _update_day_bar();
  _update_programme_table();
  mIsUpdating = false;
}

void EpgViewer::_slot_programme_selected()
{
  _show_details(mpProgrammeTable->currentRow());
}
