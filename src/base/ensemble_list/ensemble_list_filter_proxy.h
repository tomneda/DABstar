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
#pragma once

#include "glob_data_types.h"
#include <QSortFilterProxyModel>
#include <QIcon>
#include <functional>

// Proxy model which additionally filters rows by a free text (case-insensitive) over all columns except the ignored ones
// and an optional row predicate (e.g. favorites only). A (possibly long) note column is shown shortened, the filtering and the
// sorting consider the full text.
class EnsembleListFilterProxy final : public QSortFilterProxyModel
{
public:
  using QSortFilterProxyModel::QSortFilterProxyModel;

  static constexpr i32 cNoteMaxDisplayChars = 16;

  void set_filter_text(const QString& iText)
  {
    const QString text = iText.trimmed();
    if (text == mFilterText)
    {
      return;
    }
    _begin_rows_filter_change();
    mFilterText = text;
    _end_rows_filter_change();
  }

  void set_ignored_columns(const QList<i32>& iCols)
  {
    if (iCols == mIgnoredCols)
    {
      return;
    }
    _begin_rows_filter_change();
    mIgnoredCols = iCols;
    _end_rows_filter_change();
  }

  void set_note_column(const i32 iCol)
  {
    mNoteCol = iCol;
  }

  using TDecorationProvider = std::function<QIcon(const QString& iCellText)>; // returns a null icon if no decoration is shown

  // shows the icon returned by the provider in front of the text of the given column (e.g. a country flag)
  void set_decoration_column(const i32 iCol, const TDecorationProvider& iProvider)
  {
    mDecorationCol = iCol;
    mDecorationProvider = iProvider;
  }

  using TTextMapper = std::function<QString(const QString& iCellText)>; // an empty tool tip text shows no tool tip

  // shows the text of the given column mapped by the display mapper (e.g. a frequency as channel name) and the text of the
  // tool tip mapper as tool tip, the sorting considers the original text, the filtering both texts
  void set_text_mapper_column(const i32 iCol, const TTextMapper& iDisplayMapper, const TTextMapper& iToolTipMapper)
  {
    _begin_rows_filter_change();
    mMapperCol = iCol;
    mDisplayMapper = iDisplayMapper;
    mToolTipMapper = iToolTipMapper;
    _end_rows_filter_change();
  }

  using TRowPredicate = std::function<bool(const QAbstractItemModel* ipSrcModel, i32 iSrcRow)>; // returns true if the row is shown

  void set_row_predicate(const TRowPredicate& iPredicate)
  {
    _begin_rows_filter_change();
    mRowPredicate = iPredicate;
    _end_rows_filter_change();
  }

  void update_row_filter() // the conditions of the row predicate have changed
  {
    _begin_rows_filter_change();
    _end_rows_filter_change();
  }

  [[nodiscard]] const QString& get_filter_text() const { return mFilterText; }

  [[nodiscard]] QVariant data(const QModelIndex& iIndex, const int iRole = Qt::DisplayRole) const override
  {
    if (iIndex.column() == mNoteCol && (iRole == Qt::DisplayRole || iRole == Qt::ToolTipRole))
    {
      const QString note = QSortFilterProxyModel::data(iIndex, Qt::DisplayRole).toString();

      if (iRole == Qt::ToolTipRole)
      {
        return (note.isEmpty() ? QVariant() : QVariant(note));
      }

      if (note.size() > cNoteMaxDisplayChars)
      {
        return QString(note.left(cNoteMaxDisplayChars) + "...");
      }

      return note;
    }

    if (iIndex.column() == mMapperCol && iRole == Qt::DisplayRole && mDisplayMapper)
    {
      return mDisplayMapper(QSortFilterProxyModel::data(iIndex, Qt::DisplayRole).toString());
    }

    if (iIndex.column() == mMapperCol && iRole == Qt::ToolTipRole && mToolTipMapper)
    {
      const QString toolTip = mToolTipMapper(QSortFilterProxyModel::data(iIndex, Qt::DisplayRole).toString());
      return (toolTip.isEmpty() ? QVariant() : QVariant(toolTip));
    }

    if (iRole == Qt::DecorationRole && iIndex.column() == mDecorationCol && mDecorationProvider)
    {
      const QIcon icon = mDecorationProvider(QSortFilterProxyModel::data(iIndex, Qt::DisplayRole).toString());
      return (icon.isNull() ? QVariant() : QVariant(icon));
    }

    return QSortFilterProxyModel::data(iIndex, iRole);
  }

  // The sort direction is shown as an arrow behind the header label of the sorted column (like in the service list).
  // The header sort indicator of Qt is not used as it reserves its width in each column, which makes all columns much wider.
  [[nodiscard]] QVariant headerData(const int iSection, const Qt::Orientation iOrientation, const int iRole = Qt::DisplayRole) const override
  {
    QVariant value = QSortFilterProxyModel::headerData(iSection, iOrientation, iRole);

    if (iOrientation == Qt::Horizontal && iRole == Qt::DisplayRole && iSection == sortColumn())
    {
      return QString(value.toString() + (sortOrder() == Qt::DescendingOrder ? "↑" : "↓"));
    }

    return value;
  }

  void sort(const int iColumn, const Qt::SortOrder iOrder = Qt::AscendingOrder) override
  {
    QSortFilterProxyModel::sort(iColumn, iOrder);

    if (const i32 colCnt = columnCount();
        colCnt > 0)
    {
      emit headerDataChanged(Qt::Horizontal, 0, colCnt - 1); // the sort arrow has moved
    }
  }

protected:
  bool filterAcceptsRow(const int iSrcRow, const QModelIndex& iSrcParent) const override
  {
    if (mRowPredicate && !mRowPredicate(sourceModel(), iSrcRow))
    {
      return false;
    }

    if (mFilterText.isEmpty())
    {
      return true;
    }

    const QAbstractItemModel* const pModel = sourceModel();
    const i32 colCnt = pModel->columnCount(iSrcParent);

    for (i32 col = 0; col < colCnt; ++col)
    {
      if (mIgnoredCols.contains(col))
      {
        continue;
      }

      const QString cellText = pModel->data(pModel->index(iSrcRow, col, iSrcParent)).toString();

      if (cellText.contains(mFilterText, Qt::CaseInsensitive))
      {
        return true;
      }

      if (col == mMapperCol && mDisplayMapper && mDisplayMapper(cellText).contains(mFilterText, Qt::CaseInsensitive))
      {
        return true;
      }
    }

    return false;
  }

private:
  QString mFilterText;
  QList<i32> mIgnoredCols;
  i32 mNoteCol = -1;
  i32 mDecorationCol = -1;
  TDecorationProvider mDecorationProvider;
  i32 mMapperCol = -1;
  TTextMapper mDisplayMapper;
  TTextMapper mToolTipMapper;
  TRowPredicate mRowPredicate;

  void _begin_rows_filter_change()
  {
#if QT_VERSION >= QT_VERSION_CHECK(6, 10, 0)
    beginFilterChange();
#endif
  }

  void _end_rows_filter_change()
  {
#if QT_VERSION >= QT_VERSION_CHECK(6, 10, 0)
    endFilterChange(QSortFilterProxyModel::Direction::Rows);
#else
    invalidateRowsFilter();
#endif
  }
};
