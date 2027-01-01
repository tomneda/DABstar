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

#include "setting_helper.h"
#include "ensemble_list_db_handler.h"
#include "band_handler.h"
#include "path_elider.h"
#include "qt_compat.h"
#include <QApplication>
#include <QStyle>
#include <QEvent>
#include <QMouseEvent>
#include <QHelpEvent>
#include <QToolTip>
#include <QTableView>
#include <QPainter>
#include <QHeaderView>
#include <QScrollBar>
#include <QLoggingCategory>
#include <QFile>

// Q_LOGGING_CATEGORY(sLogFilePlayerDbHandler, "FilePlayerDbHandler", QtDebugMsg)
Q_LOGGING_CATEGORY(sLogFilePlayerDbHandler, "FilePlayerDbHandler", QtWarningMsg)

constexpr i32 cFlagIconWidth  = 20; // the flags are stored with 32x24 pixels (4:3)
constexpr i32 cFlagIconHeight = 15;
constexpr i32 cMinSectionSize = 16 + 4; // star icon (16 px) of the Fav column with a small margin

void CustomItemDelegate2::paint(QPainter* painter, const QStyleOptionViewItem& option, const QModelIndex& index) const
{
  const QAbstractItemModel* pModel = index.model();
  const QModelIndex modIdxFId = pModel->index(index.row(), mCurFIdOrChColIdx);
  const QModelIndex modIdxSL = pModel->index(index.row(), mCurScanLevelIdx);
  const EScanLevel scanLevel = static_cast<EScanLevel>(pModel->data(modIdxSL).toInt());
  const bool isLiveFile = (pModel->data(modIdxFId).toString() == mCurFIdOrCh);

  QColor bgColor;

  if (isLiveFile)
  {
    bgColor = 0x1a5e86;
  }
  else
  {
    switch (scanLevel)
    {
    case EScanLevel::SL0_Init: bgColor = cBgColorNewEntries; break;
    case EScanLevel::SL1_ScanFailed: bgColor = cBgColorFailed; break;
    default: bgColor = cBgColorUnselected;
    }
  }

  painter->fillRect(option.rect, bgColor); // background color

  if (index.column() == EnsembleListDB::CI_Fav)
  {
    const QPixmap& curPM = (index.data(Qt::DisplayRole).toBool() ? mStarFilledPixmap : mStarEmptyPixmap);

    // Calculate the position to center the pixmap within the item rectangle
    const i32 x = option.rect.x() + (option.rect.width()  - 16) / 2; // 16 = width of icon
    const i32 y = option.rect.y() + (option.rect.height() - 16) / 2; // 16 = height of icon

    painter->drawPixmap(x, y, curPM);
    return;
  }

  QStyleOptionViewItem opt = option;
  if (index.column() == mPathColIdx)
  {
    initStyleOption(&opt, index); // QStyledItemDelegate::paint() would overwrite the elided text, so paint it here
  }
  if (isLiveFile) // paint the currently played file in bold gold
  {
    opt.font.setBold(true);
    opt.palette.setColor(QPalette::Text, QColor(0xff, 0xd2, 0x4a));
  }

  if (index.column() == mPathColIdx)
  {
    // replace folder names in the middle of a long path with "…", so the end of the path (the most specific part) stays visible
    const QWidget* const pWidget = opt.widget;
    QStyle* const pStyle = (pWidget != nullptr ? pWidget->style() : QApplication::style());
    const QRect textRect = pStyle->subElementRect(QStyle::SE_ItemViewItemText, &opt, pWidget);
    const i32 textMargin = pStyle->pixelMetric(QStyle::PM_FocusFrameHMargin, nullptr, pWidget) + 1; // as used by the style
    opt.text = elide_path(to_display_path(opt.text), QFontMetrics(opt.font), textRect.width() - 2 * textMargin);
    pStyle->drawControl(QStyle::CE_ItemViewItem, &opt, painter, pWidget);
    return;
  }

  QStyledItemDelegate::paint(painter, opt, index);
}

QSize CustomItemDelegate2::sizeHint(const QStyleOptionViewItem& option, const QModelIndex& index) const
{
  // Any row can become the currently-played (bold) row, and bold text is always at
  // least as wide as the regular text. So measure every cell with the bold font and
  // let the base delegate add the usual margins. This reserves enough width in all
  // columns and keeps the column width constant (no jitter when the bold row changes).
  QStyleOptionViewItem opt = option;
  opt.font.setBold(true);
  opt.fontMetrics = QFontMetrics(opt.font);
  QSize size = QStyledItemDelegate::sizeHint(opt, index);

  if (index.column() == EnsembleListDB::CI_Fav)
  {
    size.setWidth(16 + 8); // star icon with some margin, the text ("0" or "1") is not shown
  }

  return size;
}

bool CustomItemDelegate2::editorEvent(QEvent* event, QAbstractItemModel* model, const QStyleOptionViewItem& option, const QModelIndex& index)
{
  if (index.column() == EnsembleListDB::CI_Fav)
  {
    // a click onto the star toggles the favorite state of this entry only, it does not select (play) the entry
    // (a double click counts as two clicks, so each click toggles the state)
    if ((event->type() == QEvent::MouseButtonPress || event->type() == QEvent::MouseButtonDblClick) &&
        static_cast<const QMouseEvent*>(event)->button() == Qt::LeftButton)
    {
      const QString fIdOrCh = model->data(model->index(index.row(), mCurFIdOrChColIdx)).toString();
      const bool isFav = model->data(model->index(index.row(), EnsembleListDB::CI_Fav)).toBool();

      emit signal_favorite_clicked(fIdOrCh, !isFav);
    }
    return true; // no other handling of mouse events in the star column
  }

  if (event->type() == QEvent::MouseButtonPress &&
      static_cast<const QMouseEvent*>(event)->button() == Qt::LeftButton) // a right click only opens the context menu
  {
    const QString fId = model->data(model->index(index.row(), mCurFIdOrChColIdx)).toString();

    emit signal_selection_changed(fId);

    return true; // Indicate that the event is handled
  }

  return QStyledItemDelegate::editorEvent(event, model, option, index);
}

bool CustomItemDelegate2::helpEvent(QHelpEvent* event, QAbstractItemView* view, const QStyleOptionViewItem& option, const QModelIndex& index)
{
  if (event->type() == QEvent::ToolTip && index.column() == EnsembleListDB::CI_Fav)
  {
    QToolTip::showText(event->globalPos(), tr("Click to toggle the favorite state of this entry"), view, option.rect);
    return true;
  }

  return QStyledItemDelegate::helpEvent(event, view, option, index);
}


EnsembleListDbHandler::EnsembleListDbHandler(const DabDatabase& iDabDatabase, QTableView* const ipSL) :
  mpTableView(ipSL),
  mEnsembleListDb(iDabDatabase)
{
  mpTableView->setItemDelegate(&mCustomItemDelegate);
  mpTableView->setSelectionMode(QAbstractItemView::NoSelection);
  mpTableView->verticalHeader()->hide(); // no row numbers
  mpTableView->verticalHeader()->setDefaultSectionSize(0); // Use minimum possible size (seems work so), the hidden header still defines the row height
  mpTableView->setFocusPolicy(Qt::NoFocus);

  mProxyModel.setSortCaseSensitivity(Qt::CaseInsensitive);
  mpTableView->setIconSize(QSize(cFlagIconWidth, cFlagIconHeight)); // only the country flags use the decoration role
  mpTableView->setModel(&mProxyModel);

  mEnsembleListDb.set_data_mode(EnsembleListDB::EDataMode::Files);

  // The sort indicator of the header is not used, the proxy model shows the sort direction as an arrow in the header label.
  // Qt would reserve the indicator width (about the header height) in each column, which makes all columns much wider.
  mpTableView->horizontalHeader()->setSortIndicatorShown(false);
  // the default minimum section size (style dependent, about 38 px) is much wider than needed for e.g. the Fav or Ch column
  mpTableView->horizontalHeader()->setMinimumSectionSize(cMinSectionSize);

  _fill_table_view_from_db();

  // Restore sort order from previous session
  const i32 savedSortCol = Settings::EnsembleList::varSortCol.read().toInt();
  const bool savedSortDesc = Settings::EnsembleList::varSortDesc.read().toBool();
  const auto savedSortOrder = savedSortDesc ? Qt::DescendingOrder : Qt::AscendingOrder;
  mProxyModel.sort(savedSortCol, savedSortOrder);

  connect(mpTableView->horizontalHeader(), &QHeaderView::sectionClicked, this, &EnsembleListDbHandler::_slot_header_clicked);
  connect(&mCustomItemDelegate, &CustomItemDelegate2::signal_selection_changed, this, &EnsembleListDbHandler::_slot_selection_changed);
  connect(&mCustomItemDelegate, &CustomItemDelegate2::signal_favorite_clicked, this, &EnsembleListDbHandler::_slot_favorite_clicked);
}

void EnsembleListDbHandler::insert_or_update_entry(const EnsembleListDB::SDbEntryData& iEntryData, const EnsembleListDB::EDbDataType iDataType)
{
  if (mEnsembleListDb.insert_or_update_entry(iEntryData, iDataType)) // true if new entry was added
  {
    qCDebug(sLogFilePlayerDbHandler) << "Added/Updated in database: file" << iEntryData.S0Ws.filePath << "with FId/channel" << iEntryData.key.fIdOrCh << "DataType" << (int)iDataType;

    if (!mIsBatchInsert)
    {
      _fill_table_view_from_db();
      _jump_to_list_entry();
    }
  }
}

void EnsembleListDbHandler::begin_batch_insert()
{
  assert(!mIsBatchInsert);
  mIsBatchInsert = true;
  mIsTransactionActive = mEnsembleListDb.begin_transaction(); // without a transaction each entry is written on its own
}

bool EnsembleListDbHandler::end_batch_insert()
{
  assert(mIsBatchInsert);
  const bool result = (!mIsTransactionActive || mEnsembleListDb.commit_transaction());
  mIsTransactionActive = false;
  mIsBatchInsert = false;

  _fill_table_view_from_db();
  _jump_to_list_entry();
  return result;
}

bool EnsembleListDbHandler::delete_entry(const QString& iFIdOrCh)
{
  const bool result = mEnsembleListDb.delete_entry(iFIdOrCh);
  _fill_table_view_from_db();
  return result;
}

bool EnsembleListDbHandler::delete_invalid_entries()
{
  const bool result = mEnsembleListDb.delete_invalid_entries();
  _fill_table_view_from_db();
  return result;
}

EnsembleListDB::SDbEntryData EnsembleListDbHandler::get_entry(const QString& iFIdOrCh) const
{
  return mEnsembleListDb.get_entry(iFIdOrCh);
}

i32 EnsembleListDbHandler::get_nr_unscanned_entries() const
{
  return mEnsembleListDb.get_nr_unscanned_entries();
}

bool EnsembleListDbHandler::is_entry_existing(const QString& iFIdOrCh) const
{
  return mEnsembleListDb.is_entry_existing(iFIdOrCh);
}

i32 EnsembleListDbHandler::_get_fid_or_ch_col_idx() const
{
  return (mEnsembleListDb.get_data_mode() == EnsembleListDB::EDataMode::Device ? EnsembleListDB::CI_CH : EnsembleListDB::CI_FId);
}

i32 EnsembleListDbHandler::_get_scan_level_col_idx() const
{
  return (mEnsembleListDb.get_data_mode() == EnsembleListDB::EDataMode::Device ? EnsembleListDB::CI_CSL : EnsembleListDB::CI_FSL);
}

void EnsembleListDbHandler::_hide_columns() const
{
  mpTableView->showColumn(EnsembleListDB::CI_CSL);
  mpTableView->showColumn(EnsembleListDB::CI_FSL);
  mpTableView->hideColumn(_get_scan_level_col_idx()); // hide service level column
}

i32 EnsembleListDbHandler::_get_note_col_idx() const
{
  return (mEnsembleListDb.get_data_mode() == EnsembleListDB::EDataMode::Device ? EnsembleListDB::CI_CNote : EnsembleListDB::CI_FNote);
}

i32 EnsembleListDbHandler::_get_itu_col_idx() const
{
  return (mEnsembleListDb.get_data_mode() == EnsembleListDB::EDataMode::Device ? EnsembleListDB::CI_CItu : EnsembleListDB::CI_FItu);
}

QString EnsembleListDbHandler::_get_channel_text(const QString& iFreqkHzText)
{
  const i32 freqkHz = iFreqkHzText.toInt();

  if (freqkHz <= 0)
  {
    return {}; // the file contains no frequency (e.g. ETI file)
  }

  const QString channel = BandHandler::get_channel_name(freqkHz);
  return (channel.isEmpty() ? iFreqkHzText : channel); // show at least the frequency if it is no DAB channel
}

QString EnsembleListDbHandler::_get_frequency_tool_tip(const QString& iFreqkHzText)
{
  const i32 freqkHz = iFreqkHzText.toInt();
  return (freqkHz > 0 ? tr("Frequency: %1 MHz").arg((f64)freqkHz / 1000.0, 0, 'f', 3) : QString());
}

QIcon EnsembleListDbHandler::_get_flag_icon(const QString& iItuText) const
{
  const ItuTables::SItuEntry* const pEntry = mItuTables.find_ITU_entry_from_text(iItuText);

  if (pEntry == nullptr || pEntry->ISO_Code[0] == '\0')
  {
    return {};
  }

  const QString isoCode = QString::fromLatin1(pEntry->ISO_Code);
  const auto it = mFlagIcons.constFind(isoCode);

  if (it != mFlagIcons.cend())
  {
    return it.value();
  }

  const QString fileName = ItuTables::get_flag_file_name(pEntry->ISO_Code);
  const QIcon icon = (QFile::exists(fileName) ? QIcon(fileName) : QIcon());
  mFlagIcons.insert(isoCode, icon);
  return icon;
}

void EnsembleListDbHandler::_set_current_fid_or_ch(const QString& iFIdOrCh)
{
  mFIdOrChLast = iFIdOrCh;
  mCustomItemDelegate.set_current_fid_or_ch(mFIdOrChLast, _get_fid_or_ch_col_idx());
  _update_user_data_key();
}

void EnsembleListDbHandler::_update_user_data_key()
{
  // the key changes also with the EId of the current entry (e.g. another ensemble received on this channel)
  const EnsembleListDB::SUserDataKey key = mEnsembleListDb.get_user_data_key(mFIdOrChLast);

  if (key != mUserDataKeyLast)
  {
    mUserDataKeyLast = key; // set before emitting, the receiver may store user data which refills the table view
    emit signal_current_entry_changed(mUserDataKeyLast);
  }
}

void EnsembleListDbHandler::delete_table()
{
  // avoid coloring list while scan
  _set_current_fid_or_ch(QString());

  mEnsembleListDb.delete_table();
}

void EnsembleListDbHandler::create_new_table()
{
  // the table itself is always existing (see DabDatabase), only the view is renewed
  _fill_table_view_from_db();
}

bool EnsembleListDbHandler::is_table_existing(const EDataMode iDataMode) const
{
  return mEnsembleListDb.is_table_existing(iDataMode);
}

i32 EnsembleListDbHandler::set_selector(const QString& iFIdOrCh)
{
  _set_current_fid_or_ch(iFIdOrCh);

  return _jump_to_list_entry(); // return row index of mFIdOrChLast
}

QString EnsembleListDbHandler::get_full_path(const QString& iFId) const
{
  return mEnsembleListDb.get_full_path(iFId);
}

void EnsembleListDbHandler::_fill_table_view_from_db()
{
  QAbstractItemModel* const oldModel = mProxyModel.sourceModel();

  mProxyModel.setSourceModel(mEnsembleListDb.create_model());

  if (oldModel != nullptr)
  {
    oldModel->deleteLater();
  }

  _hide_columns(); // hide service level column
  // the hidden scan level column and the favorite column (shown as star) should not be considered by the filter text
  mProxyModel.set_ignored_columns({ _get_scan_level_col_idx(), EnsembleListDB::CI_Fav });
  mProxyModel.set_note_column(_get_note_col_idx());
  mProxyModel.set_decoration_column(_get_itu_col_idx(), [this](const QString& iItuText) { return _get_flag_icon(iItuText); });
  if (mEnsembleListDb.get_data_mode() == EnsembleListDB::EDataMode::Files)
  {
    // in file mode the nominal frequency of the file is shown as channel name (more common in DAB), the frequency as tool tip
    mProxyModel.set_text_mapper_column(EnsembleListDB::CI_FFreq, &EnsembleListDbHandler::_get_channel_text, &EnsembleListDbHandler::_get_frequency_tool_tip);
  }
  else
  {
    mProxyModel.set_text_mapper_column(-1, {}, {});
  }
  mCustomItemDelegate.set_path_col_idx(mEnsembleListDb.get_data_mode() == EnsembleListDB::EDataMode::Files ? EnsembleListDB::CI_FPath : -1);

  QHeaderView* const header = mpTableView->horizontalHeader();
  header->setSectionResizeMode(QHeaderView::ResizeToContents);
  header->setStretchLastSection(true);

  _emit_entry_stats();
  _update_user_data_key(); // the EId of the current entry may have changed with the new database content
}

void EnsembleListDbHandler::_emit_entry_stats()
{
  emit signal_entry_stats_changed(mProxyModel.rowCount(), mEnsembleListDb.get_entry_counts());
}

void EnsembleListDbHandler::jump_entries(i32 iSteps)
{
  _jump_to_list_entry(iSteps, true);
}

void EnsembleListDbHandler::set_data_filter(const EnsembleListDB::SDataFilter& iDataFilter)
{
  mEnsembleListDb.set_data_filter(iDataFilter);
  _fill_table_view_from_db();
}

void EnsembleListDbHandler::set_filter_text(const QString& iText)
{
  mProxyModel.set_filter_text(iText);
  _jump_to_list_entry();
  _emit_entry_stats();
}

i32 EnsembleListDbHandler::_jump_to_list_entry(const i32 iSkipOffset /*= 0*/, const bool iCenterContent /*= false*/)
{
  if (mFIdOrChLast.isEmpty())
  {
    return -1;
  }

  i32 rowIdxFound = -1;

  for (i32 rowIdx = 0; rowIdx < mProxyModel.rowCount(); ++rowIdx)
  {
    QModelIndex modIdxFId = mProxyModel.index(rowIdx, _get_fid_or_ch_col_idx());

    if (mProxyModel.data(modIdxFId).toString() == mFIdOrChLast)
    {
      rowIdxFound = rowIdx;
      break;
    }
  }

  if (rowIdxFound >= 0)
  {
    const i32 maxRows = mProxyModel.rowCount();
    rowIdxFound += iSkipOffset;
    while (rowIdxFound < 0) rowIdxFound += maxRows;
    while (rowIdxFound >= maxRows) rowIdxFound -= maxRows;

    if (iSkipOffset != 0) // only trigger new status to the radio frontend if it was changed by a skip
    {
      _set_current_fid_or_ch(mProxyModel.data(mProxyModel.index(rowIdxFound, _get_fid_or_ch_col_idx())).toString());

      emit signal_selection_changed(mFIdOrChLast);
    }

    // scrollTo() would also scroll horizontally to the FId/channel column, keep the horizontal position as it is
    QScrollBar* const hScrollBar = mpTableView->horizontalScrollBar();
    const i32 hScrollPos = hScrollBar->value();
    mpTableView->scrollTo(mProxyModel.index(rowIdxFound, _get_fid_or_ch_col_idx()),
                          (iCenterContent ? QAbstractItemView::PositionAtCenter : QAbstractItemView::EnsureVisible));
    hScrollBar->setValue(hScrollPos);
    mpTableView->update();
  }

  return rowIdxFound;
}

void EnsembleListDbHandler::_slot_selection_changed(const QString& iFIdOrCh)
{
  _set_current_fid_or_ch(iFIdOrCh);
  mpTableView->update();

  emit signal_selection_changed(iFIdOrCh);
}

void EnsembleListDbHandler::_slot_favorite_clicked(const QString& iFIdOrCh, const bool iNewIsFav)
{
  // no user data can be assigned e.g. to a channel without known EId
  if (const EnsembleListDB::SUserDataKey key = mEnsembleListDb.get_user_data_key(iFIdOrCh);
      key.is_valid())
  {
    emit signal_favorite_clicked(key, iNewIsFav);
  }
}

void EnsembleListDbHandler::_slot_header_clicked(i32 iIndex)
{
  const auto oldSortCol = mProxyModel.sortColumn();
  const auto oldSortOrder = mProxyModel.sortOrder();

  auto newSortOrder = Qt::AscendingOrder;
  if (oldSortCol == iIndex)
  {
    newSortOrder = (oldSortOrder == Qt::AscendingOrder) ? Qt::DescendingOrder : Qt::AscendingOrder;
  }

  mProxyModel.sort(iIndex, newSortOrder);

  Settings::EnsembleList::varSortCol.write(iIndex);
  Settings::EnsembleList::varSortDesc.write(newSortOrder == Qt::DescendingOrder ? 1 : 0);

  // No need to call _fill_table_view_from_db() as sorting is handled by proxy model
  _jump_to_list_entry();
}

void EnsembleListDbHandler::set_data_mode(EDataMode iDataMode)
{
  // the current entry belongs to the old data mode, clear it before switching (so pending user data is still stored in the old mode)
  _set_current_fid_or_ch(QString());
  mCustomItemDelegate.set_current_scan_level(iDataMode == EDataMode::Device ? EnsembleListDB::CI_CSL : EnsembleListDB::CI_FSL);
  mEnsembleListDb.set_data_mode(iDataMode);
  _fill_table_view_from_db();
}

void EnsembleListDbHandler::set_sorting_to_FId_or_Ch(const bool iRestoreSorting)
{
  i32 sortColIdx = -1;
  auto sortOrder = Qt::AscendingOrder;

  if (iRestoreSorting)
  {
    if (mOldSortCol >= 0)
    {
      sortColIdx = mOldSortCol;
      sortOrder = mOldSortOrder;
    }
    else
    {
      return; // Nothing to restore
    }
  }
  else
  {
    mOldSortCol = mProxyModel.sortColumn();
    mOldSortOrder = mProxyModel.sortOrder();

    sortColIdx = _get_fid_or_ch_col_idx();
    sortOrder = Qt::AscendingOrder;
  }

  mProxyModel.sort(sortColIdx, sortOrder);

  Settings::EnsembleList::varSortCol.write(sortColIdx);
  Settings::EnsembleList::varSortDesc.write(sortOrder == Qt::DescendingOrder ? 1 : 0);

  _jump_to_list_entry();
}

EnsembleListDB::SUserData EnsembleListDbHandler::get_user_data(const EnsembleListDB::SUserDataKey& iKey) const
{
  return mEnsembleListDb.get_user_data(iKey);
}

void EnsembleListDbHandler::set_favorite(const EnsembleListDB::SUserDataKey& iKey, const bool iIsFav, const bool iKeepScrollPos /*= false*/)
{
  if (!iKey.is_valid())
  {
    return;
  }

  (void)mEnsembleListDb.set_favorite(iKey, iIsFav);

  if (iKeepScrollPos)
  {
    QScrollBar* const pVScrollBar = mpTableView->verticalScrollBar();
    QScrollBar* const pHScrollBar = mpTableView->horizontalScrollBar();
    const i32 vScrollPos = pVScrollBar->value();
    const i32 hScrollPos = pHScrollBar->value();

    _fill_table_view_from_db();

    mpTableView->doItemsLayout(); // update the scroll bar ranges to the new content before restoring the positions
    pVScrollBar->setValue(vScrollPos);
    pHScrollBar->setValue(hScrollPos);
    mpTableView->update();
  }
  else
  {
    _fill_table_view_from_db();
    _jump_to_list_entry();
  }
}

void EnsembleListDbHandler::set_note(const EnsembleListDB::SUserDataKey& iKey, const QString& iNote)
{
  if (!iKey.is_valid())
  {
    return;
  }

  (void)mEnsembleListDb.set_note(iKey, iNote);
  _fill_table_view_from_db();
  _jump_to_list_entry();
}
