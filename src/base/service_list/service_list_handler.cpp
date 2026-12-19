/*
 * Copyright (c) 2023 by Thomas Neder (https://github.com/tomneda)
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

#include "dabradio.h"
#include "setting_helper.h"
#include "service_list_handler.h"
#include "qt_compat.h"
#include "gui_helpers.h"
#include <QTableView>
#include <QPainter>
#include <QHeaderView>
#include <QMouseEvent>
#include <QHelpEvent>
#include <QScrollBar>
#include <QToolTip>
#include <QTimer>
#include <QLoggingCategory>
#include <QHash>
#include <algorithm>

// Q_LOGGING_CATEGORY(sLogServiceListHandler, "ServiceListHandler", QtDebugMsg)
Q_LOGGING_CATEGORY(sLogServiceListHandler, "ServiceListHandler", QtWarningMsg)

void CustomItemDelegate::paint(QPainter* painter, const QStyleOptionViewItem& option, const QModelIndex& index) const
{
  const QAbstractItemModel* pModel = index.model();
  const QModelIndex modIdxChannel = pModel->index(index.row(), ServiceDB::CI_Channel);
  const QModelIndex modIdxServiceId = pModel->index(index.row(), ServiceDB::CI_SId);
  const bool isLiveChannel = (pModel->data(modIdxChannel).toString() == mCurChannel);
  const bool isLiveService = (pModel->data(modIdxServiceId).toUInt() == mCurSId);

  // see: https://colorpicker.me
  painter->fillRect(option.rect, (isLiveChannel ? (isLiveService ? 0x1a5e86 : 0x21344a) : 0x3a3e46)); // background color

  // Highlight the text of the currently played service (lightest-blue row)
  const bool isLivePlayed = (isLiveChannel && isLiveService);
  const QColor textColor = isLivePlayed ? QColor(0xff, 0xd2, 0x4a) : option.palette.color(QPalette::Text);

  if constexpr (cShowSIdInServiceList)
  {
    if (index.column() == ServiceDB::CI_SId)
    {
      const u32 serviceId = index.data().toUInt();
      const QString hexText = QSL("%1").arg(serviceId, 4, 16, QChar('0'));

      QStyleOptionViewItem opt = option;
      initStyleOption(&opt, index);

      opt.font.setBold(isLivePlayed);
      painter->setFont(opt.font);
      painter->setPen(textColor);
      painter->drawText(opt.rect, opt.displayAlignment, hexText);

      return;
    }
  }

  if (index.column() == ServiceDB::CI_Fav)
  {
    const QPixmap& curPM = (index.data(Qt::DisplayRole).toBool() ? mStarFilledPixmap : mStarEmptyPixmap);

    // Calculate the position to center the pixmap within the item rectangle
    const i32 x = option.rect.x() + (option.rect.width()  - 16) / 2; // 16 = width of icon
    const i32 y = option.rect.y() + (option.rect.height() - 16) / 2; // 16 = height of icon

    painter->drawPixmap(x, y, curPM);
    return;
  }

  if (index.column() == ServiceDB::CI_Service)
  {
    _paint_service_cell(painter, option, index, isLiveChannel, isLivePlayed, textColor);
    return;
  }

  QStyleOptionViewItem opt = option;
  if (isLivePlayed)
  {
    opt.palette.setColor(QPalette::Text, textColor);
    opt.font.setBold(true);
  }
  QStyledItemDelegate::paint(painter, opt, index);
}

// Paints the station logo (or a placeholder with the initials) and the service name, below the current programme if known
void CustomItemDelegate::_paint_service_cell(QPainter* const ipPainter, const QStyleOptionViewItem& iOption, const QModelIndex& iIndex,
                                             const bool iIsLiveChannel, const bool iIsLivePlayed, const QColor& iTextColor) const
{
  const QAbstractItemModel* const pModel = iIndex.model();
  const QString serviceLabel = iIndex.data().toString();
  const u32 SId = pModel->data(pModel->index(iIndex.row(), ServiceDB::CI_SId)).toUInt();
  const u8 ecc = (u8)pModel->data(pModel->index(iIndex.row(), ServiceDB::CI_Ecc)).toUInt();

  ipPainter->save();
  ipPainter->setRenderHint(QPainter::Antialiasing);
  ipPainter->setRenderHint(QPainter::SmoothPixmapTransform);

  const QRect& rect = iOption.rect;
  const QRect logoRect(rect.x() + 4, rect.y() + (rect.height() - cLogoSize) / 2, cLogoSize, cLogoSize);
  const QImage logo = (mLogoProvider ? mLogoProvider(ecc, SId) : QImage());

  if (!logo.isNull())
  {
    ipPainter->drawImage(logoRect, logo);
  }
  else // placeholder with the initials, the color is derived from the name (so it is stable)
  {
    draw_logo_placeholder(*ipPainter, logoRect, serviceLabel, iOption.font, 4);
  }

  const QString programme = (iIsLiveChannel && mProgrammeProvider ? mProgrammeProvider(SId) : QString());
  const QRect textRect(logoRect.right() + 7, rect.y(), rect.right() - logoRect.right() - 9, rect.height());

  QFont nameFont = iOption.font;
  nameFont.setBold(iIsLivePlayed);
  ipPainter->setFont(nameFont);
  ipPainter->setPen(iTextColor);

  if (programme.isEmpty())
  {
    ipPainter->drawText(textRect, Qt::AlignLeft | Qt::AlignVCenter, QFontMetrics(nameFont).elidedText(serviceLabel, Qt::ElideRight, textRect.width()));
  }
  else
  {
    const QRect nameRect(textRect.x(), textRect.y() + 2, textRect.width(), textRect.height() / 2);
    ipPainter->drawText(nameRect, Qt::AlignLeft | Qt::AlignVCenter, QFontMetrics(nameFont).elidedText(serviceLabel, Qt::ElideRight, nameRect.width()));

    QFont progFont = iOption.font;
    progFont.setPointSizeF(progFont.pointSizeF() * 0.82);
    ipPainter->setFont(progFont);
    ipPainter->setPen(QColor(0x9a, 0xa0, 0xaa));
    const QRect progRect(textRect.x(), textRect.y() + textRect.height() / 2, textRect.width(), textRect.height() / 2 - 2);
    ipPainter->drawText(progRect, Qt::AlignLeft | Qt::AlignVCenter, QFontMetrics(progFont).elidedText(programme, Qt::ElideRight, progRect.width()));
  }

  ipPainter->restore();
}

QSize CustomItemDelegate::sizeHint(const QStyleOptionViewItem& option, const QModelIndex& index) const
{
  // Any row can become the currently-played (bold) row, and bold text is always at
  // least as wide as the regular text. So measure every cell with the bold font and
  // let the base delegate add the usual margins. This reserves enough width in all
  // columns and keeps the column width constant (no jitter when the bold row changes).
  QStyleOptionViewItem opt = option;
  opt.font.setBold(true);
  opt.fontMetrics = QFontMetrics(opt.font);
  QSize size = QStyledItemDelegate::sizeHint(opt, index);

  if (index.column() == ServiceDB::CI_Service)
  {
    size.rwidth() += cLogoSize + 7; // the logo left of the name
  }
  size.setHeight(std::max(size.height(), cRowHeight));
  return size;
}

bool CustomItemDelegate::editorEvent(QEvent* event, QAbstractItemModel* model, const QStyleOptionViewItem& option, const QModelIndex& index)
{
  if (index.column() == ServiceDB::CI_Fav)
  {
    // a click onto the star toggles the favorite state of this service only, it does not select (tune) the service
    // (a double click counts as two clicks, so each click toggles the state)
    if ((event->type() == QEvent::MouseButtonPress || event->type() == QEvent::MouseButtonDblClick) &&
        static_cast<const QMouseEvent*>(event)->button() == Qt::LeftButton)
    {
      const QString channel = model->data(model->index(index.row(), ServiceDB::CI_Channel)).toString();
      const u32     SId     = model->data(model->index(index.row(), ServiceDB::CI_SId)).toUInt();
      const bool    isFav   = model->data(model->index(index.row(), ServiceDB::CI_Fav)).toBool();

      emit signal_favorite_clicked(channel, SId, !isFav);
    }
    return true; // no other handling of mouse events in the star column
  }

  if (event->type() == QEvent::MouseButtonPress)
  {
    const QString channel = model->data(model->index(index.row(), ServiceDB::CI_Channel)).toString();
    const QString service = model->data(model->index(index.row(), ServiceDB::CI_Service)).toString();
    const u32     SId     = model->data(model->index(index.row(), ServiceDB::CI_SId)).toUInt();
    const bool    isFav   = model->data(model->index(index.row(), ServiceDB::CI_Fav)).toBool();

    emit signal_selection_changed_with_fav(channel, service, SId, isFav);

    //qDebug() << "Mouse click on cell: " << channel << ", " << service << ", " << isFav << " at " << index.row() << ", " << index.column();

    return true; // Indicate that the event is handled
  }

  return QStyledItemDelegate::editorEvent(event, model, option, index);
}

bool CustomItemDelegate::helpEvent(QHelpEvent* event, QAbstractItemView* view, const QStyleOptionViewItem& option, const QModelIndex& index)
{
  if (event->type() == QEvent::ToolTip && index.column() == ServiceDB::CI_Fav)
  {
    QToolTip::showText(event->globalPos(), QSL("Click to toggle the favorite state of this service"), view, option.rect);
    return true;
  }

  return QStyledItemDelegate::helpEvent(event, view, option, index);
}


ServiceListHandler::ServiceListHandler(const DabDatabase& iDabDatabase, QTableView* const ipSL) :
  mpTableView(ipSL),
  mServiceDB(iDabDatabase)
{
  mpTableView->setItemDelegate(&mCustomItemDelegate);
  mpTableView->setSelectionMode(QAbstractItemView::NoSelection);
  mpTableView->verticalHeader()->hide(); // no row numbers
  mpTableView->verticalHeader()->setSectionResizeMode(QHeaderView::Fixed);
  mpTableView->verticalHeader()->setDefaultSectionSize(CustomItemDelegate::cRowHeight); // two lines: service name and current programme
  mpTableView->setFocusPolicy(Qt::NoFocus);

  mServiceDB.set_data_mode(ServiceDB::EDataMode::FilePlayer);

  // only the service column should be considered by the filter text
  mProxyModel.set_ignored_columns({ ServiceDB::CI_Fav, ServiceDB::CI_Channel, ServiceDB::CI_SId, ServiceDB::CI_Ecc });
  mProxyModel.set_row_predicate([this](const QAbstractItemModel* const ipSrcModel, const i32 iSrcRow) { return _is_row_shown(ipSrcModel, iSrcRow); });
  mpTableView->setModel(&mProxyModel);

  if (const auto sortColIdx = static_cast<ServiceDB::EColIdx>(Settings::ServiceList::varSortCol.read().toUInt());
      sortColIdx < ServiceDB::CI_MAX)
  {
    mServiceDB.sort_column(sortColIdx, (Settings::ServiceList::varSortDesc.read().toBool() ? ServiceDB::ESortDir::ForceSortDesc : ServiceDB::ESortDir::ForceSortAsc));
  }

  _fill_table_view_from_db();

  connect(mpTableView->horizontalHeader(), &QHeaderView::sectionClicked, this, &ServiceListHandler::_slot_header_clicked);
  connect(&mCustomItemDelegate, &CustomItemDelegate::signal_selection_changed_with_fav, this, &ServiceListHandler::_slot_selection_changed_with_fav);
  connect(&mCustomItemDelegate, &CustomItemDelegate::signal_favorite_clicked, this, &ServiceListHandler::_slot_favorite_clicked);
}

void ServiceListHandler::add_entry(const QString& iChannel, const QString& iServiceLabel, const u32 iSId)
{
  if (mServiceDB.add_entry(iChannel, iServiceLabel, iSId)) // true if new entry was added
  {
    qCDebug(sLogServiceListHandler) << "Added to database: service" << iServiceLabel << "with SId" << iSId << "at channel" << iChannel;
    _fill_table_view_from_db();
    _jump_to_list_entry_and_emit_fav_status();
  }
}

void ServiceListHandler::delete_not_existing_SId_at_channel(const QString& iChannel, const TSIdList& iSIdList)
{
  bool contentChanged = false;

  // delete entries from database which are not more in iServiceList
  const TSIdList curSIdList = get_list_of_SId_in_channel(iChannel);

  for (const auto& curSId : curSIdList)
  {
    bool found = false;
    for (const auto& newSId : iSIdList)
    {
      if (curSId == newSId)
      {
        found = true;
        break;
      }
    }

    if (!found)
    {
      if (mServiceDB.delete_entry(iChannel, curSId)) // true if entry was deleted (must always be true here)
      {
        qCDebug(sLogServiceListHandler) << "Deleted in database: service" << curSId << "at channel" << iChannel;
        contentChanged = true;
      }
    }
  }

  if (contentChanged) // true if new entry was added
  {
    _fill_table_view_from_db();
    _jump_to_list_entry_and_emit_fav_status();
  }
}

void ServiceListHandler::delete_not_existing_channel(const TChannelList& iChList)
{
  bool contentChanged = false;

  // Get list of all unique channels currently in the database
  const TChannelList curChList = mServiceDB.get_list_of_channels();

  for (const auto& curCh : curChList)
  {
    bool found = false;
    for (const auto& newCh : iChList)
    {
      if (curCh == newCh)
      {
        found = true;
        break;
      }
    }

    if (!found)
    {
      if (mServiceDB.delete_channel(curCh)) // true if channel entries were deleted
      {
        qCDebug(sLogServiceListHandler) << "Deleted in database: channel" << curCh;
        contentChanged = true;
      }
    }
  }

  if (contentChanged) // true if any entry was deleted
  {
    _fill_table_view_from_db();
    _jump_to_list_entry_and_emit_fav_status();
  }
}

void ServiceListHandler::delete_channel(const QString& iChannel)
{
  if (mServiceDB.delete_channel(iChannel)) // true if channel entries were deleted
  {
    qCDebug(sLogServiceListHandler) << "Deleted in database: channel" << iChannel;
    _fill_table_view_from_db();
  }
}

void ServiceListHandler::clear_selector()
{
  // avoid coloring list while scan
  mChannelLast.clear();
  mServiceIdLast = 0;
  mCustomItemDelegate.set_current_service(mChannelLast, mServiceIdLast);
}

void ServiceListHandler::delete_table(const bool iDeleteFavorites)
{
  clear_selector();
  mServiceDB.delete_table(iDeleteFavorites);
}

void ServiceListHandler::create_new_table()
{
  // the table itself is always existing (see DabDatabase), only the view is renewed
  _fill_table_view_from_db();
}

void ServiceListHandler::set_ecc(const QString& iChannel, const u8 iEcc)
{
  if (mServiceDB.set_ecc(iChannel, iEcc)) // true if the ECC has changed
  {
    qCDebug(sLogServiceListHandler) << "Stored ECC" << iEcc << "for channel" << iChannel;
    reload_from_db(); // the rows need the ECC to find their station logos
  }
}

void ServiceListHandler::set_selector(const QString& iChannel, const u32 iSId)
{
  if (iChannel.isEmpty()/* || iSId == 0*/)
  {
    return;
  }

  const bool chChanged = (mChannelLast != iChannel);
  mChannelLast = iChannel;
  mServiceIdLast = iSId;

  mCustomItemDelegate.set_current_service(mChannelLast, mServiceIdLast);

  // build database model if we must filter to the new FId or Channel
  if (mShowOnlyCurrentFIdOrCh && chChanged)
  {
    _fill_table_view_from_db();
  }
  _jump_to_list_entry_and_emit_fav_status();
}

// this allows selecting the whole channel group when the channel selector was used
void ServiceListHandler::set_selector_channel_only(const QString& iChannel)
{
  set_selector(iChannel, 0);
  mpTableView->update();
}

void ServiceListHandler::set_favorite_state(const bool iIsFavorite)
{
  mServiceDB.set_favorite(mChannelLast, mServiceIdLast, iIsFavorite);
  _fill_table_view_from_db();
  _jump_to_list_entry_and_emit_fav_status();
}

void ServiceListHandler::reload_from_db()
{
  _fill_table_view_from_db();
  _jump_to_list_entry_and_emit_fav_status();
}

void ServiceListHandler::_fill_table_view_from_db()
{
  QAbstractItemModel* const oldModel = mProxyModel.sourceModel();

  mProxyModel.setSourceModel(mServiceDB.create_model((mShowOnlyCurrentFIdOrCh ? mChannelLast : QString())));

  if (oldModel != nullptr)
  {
    oldModel->deleteLater(); // setSourceModel() does not take the ownership, so delete old pointer here
  }
  
  if constexpr (!cShowSIdInServiceList)
  {
    mpTableView->hideColumn(ServiceDB::CI_SId);
  }
  mpTableView->hideColumn(ServiceDB::CI_Ecc);

  QHeaderView* const header = mpTableView->horizontalHeader();

  // the favorite star is shown at the end of the row
  if (header->visualIndex(ServiceDB::CI_Fav) < header->visualIndex(ServiceDB::CI_Channel))
  {
    header->moveSection(header->visualIndex(ServiceDB::CI_Fav), header->visualIndex(ServiceDB::CI_Channel));
  }

  header->setSectionResizeMode(QHeaderView::ResizeToContents);
  // Do not use setStretchLastSection(): Qt never shrinks the stretched last section below the size it had when it became
  // the last one (here the default section size of "Ch", after hiding "SId"). Stretch the service column instead.
  header->setSectionResizeMode(ServiceDB::CI_Service, QHeaderView::Stretch);

  emit signal_list_reloaded();
}

// Used if the shown entry should stay where it is (e.g. after a click onto a star), not jumping to the current service
void ServiceListHandler::_fill_table_view_from_db_keeping_scroll_pos()
{
  QScrollBar* const pVScrollBar = mpTableView->verticalScrollBar();
  const i32 scrollPos = pVScrollBar->value();

  _fill_table_view_from_db();

  mpTableView->doItemsLayout(); // update the scroll bar range to the new content before restoring the position
  pVScrollBar->setValue(scrollPos);
  mpTableView->update();
}

void ServiceListHandler::update_view() const
{
  mpTableView->viewport()->update();
}

void ServiceListHandler::set_favorites_only(const bool iFavoritesOnly)
{
  if (iFavoritesOnly != mFavoritesOnly)
  {
    mFavoritesOnly = iFavoritesOnly;
    mProxyModel.update_row_filter();
    _jump_to_list_entry_and_emit_fav_status();
  }
}

i32 ServiceListHandler::get_num_services() const
{
  const QAbstractItemModel* const pModel = mProxyModel.sourceModel();
  return (pModel != nullptr ? pModel->rowCount() : 0);
}

i32 ServiceListHandler::get_num_favorites() const
{
  const QAbstractItemModel* const pModel = mProxyModel.sourceModel();
  i32 numFavorites = 0;

  for (i32 rowIdx = 0; pModel != nullptr && rowIdx < pModel->rowCount(); ++rowIdx)
  {
    if (pModel->data(pModel->index(rowIdx, ServiceDB::CI_Fav)).toBool())
    {
      ++numFavorites;
    }
  }
  return numFavorites;
}

bool ServiceListHandler::_is_row_shown(const QAbstractItemModel* const ipSrcModel, const i32 iSrcRow) const
{
  if (mFavoritesOnly && !ipSrcModel->data(ipSrcModel->index(iSrcRow, ServiceDB::CI_Fav)).toBool())
  {
    return false;
  }
  return true;
}

void ServiceListHandler::jump_entries(i32 iSteps)
{
  _jump_to_list_entry_and_emit_fav_status(iSteps, true);
}

void ServiceListHandler::set_filter_text(const QString& iText)
{
  mProxyModel.set_filter_text(iText);
  _jump_to_list_entry_and_emit_fav_status();

  if (mProxyModel.get_filter_text().isEmpty())
  {
    // the view updates its layout of the again shown rows delayed, so center the current service afterwards (like the target service button)
    QTimer::singleShot(0, this, [this]() { jump_entries(0); });
  }
}

ServiceListHandler::TSIdList ServiceListHandler::get_list_of_SId_in_channel(const QString& iChannel) const
{
  TSIdList sl;

  if (iChannel.isEmpty())
  {
    return sl;
  }

  const QAbstractItemModel* const pModel = mProxyModel.sourceModel(); // consider also the entries hidden by the filter text
  assert(pModel != nullptr);

  for (i32 rowIdx = 0; rowIdx < pModel->rowCount(); ++rowIdx)
  {
    QModelIndex modIdxChannel = pModel->index(rowIdx, ServiceDB::CI_Channel);
    QModelIndex modIdxServiceId = pModel->index(rowIdx, ServiceDB::CI_SId);

    if (pModel->data(modIdxChannel).toString() == iChannel)
    {
      sl << pModel->data(modIdxServiceId).toUInt();
    }
  }

  return sl;
}

ServiceListHandler::TChannelList ServiceListHandler::get_list_of_channels() const
{
  const QAbstractItemModel* const pModel = mProxyModel.sourceModel(); // consider also the entries hidden by the filter text
  assert(pModel != nullptr);

  TChannelList channels;

  for (i32 rowIdx = 0; rowIdx < pModel->rowCount(); ++rowIdx)
  {
    const QString channel = pModel->data(pModel->index(rowIdx, ServiceDB::CI_Channel)).toString();
    if (!channel.isEmpty() && !channels.contains(channel))
    {
      channels << channel;
    }
  }

  std::ranges::sort(channels);
  return channels;
}

std::vector<SServiceId> ServiceListHandler::get_services_in_channel(const QString& iChannel) const
{
  std::vector<SServiceId> services;

  if (iChannel.isEmpty())
  {
    return services;
  }

  const QAbstractItemModel* const pModel = mProxyModel.sourceModel(); // consider also the entries hidden by the filter text
  assert(pModel != nullptr);

  for (i32 rowIdx = 0; rowIdx < pModel->rowCount(); ++rowIdx)
  {
    if (pModel->data(pModel->index(rowIdx, ServiceDB::CI_Channel)).toString() == iChannel)
    {
      services.push_back({ .serviceLabel = pModel->data(pModel->index(rowIdx, ServiceDB::CI_Service)).toString(),
                           .SId = pModel->data(pModel->index(rowIdx, ServiceDB::CI_SId)).toUInt(),
                           .isAudioChannel = true,
                           .hasSpiEpgData = false });
    }
  }

  return services;
}

u8 ServiceListHandler::get_ecc_of_channel(const QString& iChannel) const
{
  if (iChannel.isEmpty())
  {
    return 0;
  }

  const QAbstractItemModel* const pModel = mProxyModel.sourceModel(); // consider also the entries hidden by the filter text
  assert(pModel != nullptr);

  for (i32 rowIdx = 0; rowIdx < pModel->rowCount(); ++rowIdx)
  {
    if (pModel->data(pModel->index(rowIdx, ServiceDB::CI_Channel)).toString() == iChannel)
    {
      if (const u8 ecc = (u8)pModel->data(pModel->index(rowIdx, ServiceDB::CI_Ecc)).toUInt(); ecc != 0)
      {
        return ecc;
      }
    }
  }

  return 0;
}

QString ServiceListHandler::find_channel_of_SIds(const std::span<const u32>& iSIds) const
{
  const QAbstractItemModel* const pModel = mProxyModel.sourceModel(); // consider also the entries hidden by the filter text
  assert(pModel != nullptr);

  QHash<QString, i32> numFound; // channel -> number of found services

  for (i32 rowIdx = 0; rowIdx < pModel->rowCount(); ++rowIdx)
  {
    const u32 SId = pModel->data(pModel->index(rowIdx, ServiceDB::CI_SId)).toUInt();

    if (std::ranges::find(iSIds, SId) != iSIds.end())
    {
      ++numFound[pModel->data(pModel->index(rowIdx, ServiceDB::CI_Channel)).toString()];
    }
  }

  QString channel;
  i32 maxFound = 0;

  for (auto it = numFound.cbegin(); it != numFound.cend(); ++it)
  {
    if (it.value() > maxFound || (it.value() == maxFound && it.key() < channel)) // deterministic if equal
    {
      maxFound = it.value();
      channel = it.key();
    }
  }

  return channel;
}

void ServiceListHandler::_jump_to_list_entry_and_emit_fav_status(const i32 iSkipOffset /*= 0*/, const bool iCenterContent /*= false*/)
{
  if (mChannelLast.isEmpty()/* || mServiceIdLast == 0*/)
  {
    return;
  }

  const QAbstractItemModel* const pModel = mpTableView->model();
  assert(pModel != nullptr);

  i32 rowIdxFound = -1;

  if (mServiceIdLast == 0)
  {
    for (i32 rowIdx = 0; rowIdx < pModel->rowCount(); ++rowIdx)
    {
      QModelIndex modIdxChannel = pModel->index(rowIdx, ServiceDB::CI_Channel);

      if (pModel->data(modIdxChannel).toString() == mChannelLast)
      {
        rowIdxFound = rowIdx;
        break;
      }
    }

    if (rowIdxFound >= 0)
    {
      mpTableView->scrollTo(pModel->index(rowIdxFound, ServiceDB::CI_Channel), QAbstractItemView::PositionAtTop);
      mpTableView->update();
    }
  }
  else
  {
    rowIdxFound = _find_current_service_row(pModel);
    const i32 maxRows = pModel->rowCount();

    if (rowIdxFound >= 0)
    {
      rowIdxFound += iSkipOffset;
      while (rowIdxFound < 0)
      {
        rowIdxFound += maxRows;
      }
      while (rowIdxFound >= maxRows)
      {
        rowIdxFound -= maxRows;
      }
    }
    else if (iSkipOffset != 0 && maxRows > 0)
    {
      // the current service is hidden by the filter text, so step into the shown entries (first or last one)
      rowIdxFound = (iSkipOffset > 0 ? 0 : maxRows - 1);
    }

    if (rowIdxFound >= 0)
    {
      if (iSkipOffset != 0) // only trigger new status to the radio frontend if it was changed by a skip
      {
        mChannelLast = pModel->data(pModel->index(rowIdxFound, ServiceDB::CI_Channel)).toString();
        const QString serviceLabel = pModel->data(pModel->index(rowIdxFound, ServiceDB::CI_Service)).toString();
        mServiceIdLast = pModel->data(pModel->index(rowIdxFound, ServiceDB::CI_SId)).toUInt();
        mCustomItemDelegate.set_current_service(mChannelLast, mServiceIdLast);

        emit signal_selection_changed(mChannelLast, serviceLabel, mServiceIdLast);
      }

      const bool isFav = pModel->data(pModel->index(rowIdxFound, ServiceDB::CI_Fav)).toBool();
      mpTableView->scrollTo(pModel->index(rowIdxFound, ServiceDB::CI_Fav),
                            (iCenterContent ? QAbstractItemView::PositionAtCenter : QAbstractItemView::EnsureVisible));
      mpTableView->update();

      emit signal_favorite_status(isFav);
    }
    else
    {
      // the current service may be hidden by the filter text, so take the favorite state from the unfiltered list
      const QAbstractItemModel* const pSrcModel = mProxyModel.sourceModel();

      if (const i32 srcRowIdx = _find_current_service_row(pSrcModel);
          srcRowIdx >= 0)
      {
        emit signal_favorite_status(pSrcModel->data(pSrcModel->index(srcRowIdx, ServiceDB::CI_Fav)).toBool());
      }
      mpTableView->update();
    }
  }
}

i32 ServiceListHandler::_find_current_service_row(const QAbstractItemModel* const ipModel) const
{
  if (ipModel == nullptr)
  {
    return -1;
  }

  for (i32 rowIdx = 0; rowIdx < ipModel->rowCount(); ++rowIdx)
  {
    if (ipModel->data(ipModel->index(rowIdx, ServiceDB::CI_SId)).toUInt() == mServiceIdLast &&
        ipModel->data(ipModel->index(rowIdx, ServiceDB::CI_Channel)).toString() == mChannelLast)
    {
      return rowIdx;
    }
  }

  return -1;
}

void ServiceListHandler::_slot_selection_changed_with_fav(const QString& iChannel, const QString& iServiceLabel, const u32 iSId, const bool iIsFav)
{
  mChannelLast = iChannel;
  mServiceIdLast = iSId;
  mCustomItemDelegate.set_current_service(mChannelLast, mServiceIdLast);
  mpTableView->update();

  emit signal_selection_changed(iChannel, iServiceLabel, iSId);  // triggers an service change in radio.h
  emit signal_favorite_status(iIsFav); // this emit speeds up the FavButton setting, the other one is more important
}

void ServiceListHandler::_slot_favorite_clicked(const QString& iChannel, const u32 iSId, const bool iNewIsFav)
{
  mServiceDB.set_favorite(iChannel, iSId, iNewIsFav);
  _fill_table_view_from_db_keeping_scroll_pos(); // the number of favorites is updated with signal_list_reloaded

  if (iChannel == mChannelLast && iSId == mServiceIdLast)
  {
    emit signal_favorite_status(iNewIsFav); // keep the favorite button in sync
  }
}

void ServiceListHandler::_sort_and_update_service_list(const i32 iIndex, const ServiceDB::ESortDir iSortDir)
{
  mServiceDB.sort_column(static_cast<ServiceDB::EColIdx>(iIndex), iSortDir);

  Settings::ServiceList::varSortCol.write(iIndex);
  Settings::ServiceList::varSortDesc.write(mServiceDB.is_sort_desc() ? 1 : 0);

  _fill_table_view_from_db();
  _jump_to_list_entry_and_emit_fav_status();
}

void ServiceListHandler::_slot_header_clicked(i32 iIndex)
{
  _sort_and_update_service_list(iIndex, ServiceDB::ESortDir::ChangeSortDirection);
}

void ServiceListHandler::set_data_mode(EDataMode iDataMode)
{
  mServiceDB.set_data_mode(iDataMode);
  _fill_table_view_from_db();
}

void ServiceListHandler::set_sort_to_FId_Or_Ch(const bool iShowOnlyCurrentFIdOrCh)
{
  mShowOnlyCurrentFIdOrCh = iShowOnlyCurrentFIdOrCh;
  _fill_table_view_from_db();
  _jump_to_list_entry_and_emit_fav_status();
}
  
