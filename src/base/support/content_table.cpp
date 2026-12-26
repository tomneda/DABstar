/*
 * This file is adapted by Thomas Neder (https://github.com/tomneda)
 *
 * This project was originally forked from the project Qt-DAB by Jan van Katwijk. See https://github.com/JvanKatwijk/qt-dab.
 * Due to massive changes it got the new name DABstar. See: https://github.com/tomneda/DABstar
 *
 * The original copyright information is preserved below and is acknowledged.
 */

/*
 *    Copyright (C) 2013, 2014, 2015, 2016, 2017, 2018, 2019
 *    Jan van Katwijk (J.vanKatwijk@gmail.com)
 *    Lazy Chair Computing
 *
 *    This file is part of the Qt-DAB
 *
 *    Qt-DAB is free software; you can redistribute it and/or modify
 *    it under the terms of the GNU General Public License as published by
 *    the Free Software Foundation; either version 2 of the License, or
 *    (at your option) any later version.
 *
 *    Qt-DAB is distributed in the hope that it will be useful,
 *    but WITHOUT ANY WARRANTY; without even the implied warranty of
 *    MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the
 *    GNU General Public License for more details.
 *
 *    You should have received a copy of the GNU General Public License
 *    along with Qt-DAB; if not, write to the Free Software
 *    Foundation, Inc., 59 Temple Place, Suite 330, Boston, MA  02111-1307  USA
 */
#include <QApplication>
#include <QDataStream>
#include <QDir>
#include <QHBoxLayout>
#include <QHeaderView>
#include <QMessageBox>
#include <QScrollBar>
#include <QTimer>
#include <QVBoxLayout>
#include "content_table.h"
#include "gui_helpers.h"
#include "openfiledialog.h"
#include "setting_helper.h"

static constexpr f32 cRefLuminance = 0.40f; // same button colors as in the TII list window

static constexpr i32 cServiceIdColumn = 2;

static bool is_data_row(const char iRowType)
{
  return iRowType == 'D' || iRowType == 'S';
}

bool SegmentedTableWidgetItem::operator<(const QTableWidgetItem& iOther) const
{
  // returning true then current and another element are swapped
  const QVariant currData = data(Qt::UserRole);
  const QVariant otherData = iOther.data(Qt::UserRole);

  if (currData.isNull() || otherData.isNull())
  {
    return false;
  }

  const QList<QVariant> currList = currData.toList();
  const QList<QVariant> otherList = otherData.toList();

  const i32 currSegmentId = currList.first().toInt();
  const i32 otherSegmentId = otherList.first().toInt();

  const char currRowType = currList.last().toChar().toLatin1();
  const char otherRowType = otherList.last().toChar().toLatin1();

  if (is_data_row(currRowType) && is_data_row(otherRowType) && currSegmentId == otherSegmentId) // look only to data rows from same segment
  {
    // try to interpret data first as a (positive) number
    bool currOk = false;
    const u32 currVal = text().toUInt(&currOk);
    bool otherOk = false;
    const u32 otherVal = iOther.text().toUInt(&otherOk);

    if (currOk && otherOk)
    {
      return currVal < otherVal;
    }

    return text().toUpper() < iOther.text().toUpper();
  }

  return false;
}


FibContentTable::FibContentTable(DabRadio* ipDabRadio, QSettings* /*s*/, const QString& iChannel, i32 iNumCols)
  : mChannel(iChannel)
  , mNumColumns(iNumCols)
  , mpDabRadio(ipDabRadio)
{
  mpWidget.reset(new QWidget(nullptr));
  mpWidget->setWindowFlag(Qt::Tool, true); // does not generate a task bar icon
  mpWidget->setWindowTitle(PRJ_NAME " - FIB content of current ensemble");

  mpTableWidget = new QTableWidget(0, iNumCols, mpWidget.get());
  mpTableWidget->setSelectionBehavior(QAbstractItemView::SelectRows);
  mpTableWidget->setSelectionMode(QAbstractItemView::SingleSelection);
  mpTableWidget->setEditTriggers(QAbstractItemView::NoEditTriggers);
  mpTableWidget->verticalHeader()->hide(); // no row numbers

  mpBtnSaveTable = new QPushButton("Save to CSV", mpWidget.get());
  mpBtnSaveTable->setStyleSheet(get_bg_style_sheet(0x509B50, Qt::white, cRefLuminance));
  mpBtnSaveTable->setToolTip(tr("Save the displayed FIB content to a CSV file"));

  mpBtnOpenFolder = new QPushButton("Open save folder", mpWidget.get());
  mpBtnOpenFolder->setStyleSheet(get_bg_style_sheet(0xDCB42D, Qt::white, cRefLuminance));
  mpBtnOpenFolder->setToolTip(tr("Open storage folder in file manager and select the last saved file"));

  auto* const pBottomLayout = new QHBoxLayout();
  pBottomLayout->addStretch();
  pBottomLayout->addWidget(mpBtnSaveTable);
  pBottomLayout->addWidget(mpBtnOpenFolder);

  auto* const pMainLayout = new QVBoxLayout(mpWidget.get());
  pMainLayout->addWidget(mpTableWidget);
  pMainLayout->addLayout(pBottomLayout);

  // the (still empty) table has only a small size hint, so give it enough room on the first start
  constexpr i32 cMinDefaultWidth = 760;
  constexpr i32 cDefaultHeightOffs = 300;
  Settings::FibContentViewer::posAndSize.read_widget_geometry(mpWidget.get(), false, false, cMinDefaultWidth, cDefaultHeightOffs);

  connect(mpTableWidget, &QTableWidget::cellDoubleClicked, this, &FibContentTable::_slot_service_double_clicked);
  connect(mpBtnSaveTable, &QPushButton::clicked, this, &FibContentTable::_slot_save_table);
  connect(mpBtnOpenFolder, &QPushButton::clicked, this, &FibContentTable::_slot_open_folder);
}

FibContentTable::~FibContentTable()
{
  Settings::FibContentViewer::posAndSize.write_widget_geometry(mpWidget.get());
}

void FibContentTable::show() const
{
  mpTableWidget->resizeColumnsToContents();
  mpWidget->show();
  mpTableWidget->setSortingEnabled(true);
  mpTableWidget->sortByColumn(0, Qt::AscendingOrder);
}

void FibContentTable::hide() const
{
  mpWidget->hide();
}

bool FibContentTable::is_visible() const
{
  return !mpWidget->isHidden();
}

void FibContentTable::add_line(const QString& s)
{
  i32 row = _add_row();
  QStringList h = s.split(";");

  if (h.empty() || h.at(0).isEmpty())
  {
    return;
  }

  QColor fg;

  const char lineType = h.at(0).front().toLatin1();

  switch (lineType)
  {
  case 'E': fg = Qt::black;  mSegmentId++; break; // Empty line
  case 'C': fg = Qt::yellow; mSegmentId++; break; // Caption
  case 'H': fg = 0xFF8800;   mSegmentId++; break; // Header
  case 'D':                                       // Data, keep segment number
  case 'S': fg = Qt::cyan;                 break; // Data of a selectable (audio) service, keep segment number
  case 'I': fg = Qt::gray;   mSegmentId++; break; // Comment
  default:
    qWarning() << "Unknown line type" << h.at(0).at(0);
    return;
  }

  for (i32 i = 1; i < h.size(); i++)
  {
    if (i <= mNumColumns)
    {
      auto* item = mpTableWidget->item(row, i - 1);

      QList<QVariant> itemData;
      itemData.append(mSegmentId);
      itemData.append(QChar(lineType));
      item->setData(Qt::UserRole, itemData);

      QFont font = item->font();
      font.setBold(true);
      item->setFont(font);
      item->setForeground(fg);
      item->setText(h.at(i));
    }
  }

  if (lineType == 'S' && _get_service_id(row) != 0) // the service Id is missing with inconsistent data
  {
    for (i32 i = 0; i < mNumColumns; i++)
    {
      mpTableWidget->item(row, i)->setFlags(Qt::ItemIsEnabled | Qt::ItemIsSelectable);
    }
  }
}

// Marks the row of the currently played service
void FibContentTable::set_current_service(const u32 iSId) const
{
  mpTableWidget->clearSelection();

  if (iSId == 0)
  {
    return;
  }

  for (i32 row = 0; row < mpTableWidget->rowCount(); row++)
  {
    // the SId of an audio service is also listed at its secondary data services, but these rows are not selectable
    if ((mpTableWidget->item(row, 0)->flags() & Qt::ItemIsSelectable) && _get_service_id(row) == iSId)
    {
      const i32 horPos = mpTableWidget->horizontalScrollBar()->value();
      mpTableWidget->setCurrentCell(row, 0); // selects the whole row and scrolls to it
      mpTableWidget->horizontalScrollBar()->setValue(horPos); // keep the columns the user is looking at
      return;
    }
  }
}

QByteArray FibContentTable::_get_csv_data() const
{
  QByteArray csvData;

  for (i32 i = 0; i < mpTableWidget->rowCount(); i++)
  {
    for (i32 j = 0; j < mpTableWidget->columnCount(); j++)
    {
      csvData += mpTableWidget->item(i, j)->text().toUtf8() + ';';
    }
    csvData += '\n';
  }
  return csvData;
}

i16 FibContentTable::_add_row() const
{
  const i16 row = mpTableWidget->rowCount();
  mpTableWidget->insertRow(row);

  for (i32 i = 0; i < mNumColumns; i++)
  {
    QTableWidgetItem* item = new SegmentedTableWidgetItem; // there is no memory leakage here
    item->setTextAlignment(Qt::AlignLeft | Qt::AlignVCenter);
    item->setFlags(Qt::NoItemFlags); // no reaction to clicks, only the service rows are enabled in add_line()
    mpTableWidget->setItem(row, i, item);
  }
  return row;
}

u32 FibContentTable::_get_service_id(const i32 iRowIdx) const
{
  return mpTableWidget->item(iRowIdx, cServiceIdColumn)->text().toUInt(nullptr, 16); // returns 0 if the text is no hex number
}

void FibContentTable::_slot_service_double_clicked(const i32 iRowIdx, const i32 /*iColIdx*/)
{
  emit signal_go_service_id(_get_service_id(iRowIdx)); // only the (enabled) service rows trigger this
}

void FibContentTable::_slot_save_table()
{
  // DABstar continues while the file dialog is open, so this window could be deleted meanwhile (e.g. at a file or channel change).
  // Therefore, collect the content before and open the dialog outside the mouse event of the button, without any access to this object.
  QTimer::singleShot(0, qApp, [channel = mChannel, csvData = _get_csv_data()]()
  {
    const OpenFileDialog filenameFinder(&Settings::Storage::instance());
    const QString fileName = filenameFinder.get_content_dump_file_name(channel);

    if (fileName.isEmpty())
    {
      return;
    }

    FILE* const pDumpFile = OpenFileDialog::open_file(fileName, "w");

    if (pDumpFile == nullptr)
    {
      QMessageBox::critical(nullptr, "Error", "Could not open file for writing:\n" + fileName);
      return;
    }

    const bool isWritten = (fwrite(csvData.constData(), 1, csvData.size(), pDumpFile) == (usize)csvData.size());

    if (fclose(pDumpFile) != 0 || !isWritten)
    {
      QMessageBox::critical(nullptr, "Error", "Could not write the file completely:\n" + fileName);
      return;
    }

    sLastSavedFilePath = fileName;
  });
}

void FibContentTable::_slot_open_folder()
{
  const QString storedDir = Settings::Storage::instance().value(sSettingContentStorageDir, QDir::homePath()).toString();
  open_folder_and_select_file(sLastSavedFilePath, storedDir);
}
