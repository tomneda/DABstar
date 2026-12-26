/*
 * This file is adapted by Thomas Neder (https://github.com/tomneda)
 *
 * This project was originally forked from the project Qt-DAB by Jan van Katwijk. See https://github.com/JvanKatwijk/qt-dab.
 * Due to massive changes it got the new name DABstar. See: https://github.com/tomneda/DABstar
 *
 * The original copyright information is preserved below and is acknowledged.
 */

/*
 *    Copyright (C) 2021
 *    Jan van Katwijk (J.vanKatwijk@gmail.com)
 *    Lazy Chair Computing
 *
 *    This file is part of Qt-DAB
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
 *    along with dab-scanner; if not, write to the Free Software
 *    Foundation, Inc., 59 Temple Place, Suite 330, Boston, MA  02111-1307  USA
 */
#pragma once

#include "glob_data_types.h"
#include <QByteArray>
#include <QObject>
#include <QPushButton>
#include <QWidget>
#include <QTableWidget>
#include <QTableWidgetItem>
#include <QObject>
#include <QString>

class DabRadio;
class QSettings;

class SegmentedTableWidgetItem : public QTableWidgetItem
{
public:
  bool operator<(const QTableWidgetItem& iOther) const override;
};

class FibContentTable : public QObject
{
Q_OBJECT
public:
  FibContentTable(DabRadio* ipDabRadio, QSettings* s, const QString& iChannel, i32 iNumCols);
  ~FibContentTable() override;

  void show() const;
  void hide() const;
  bool is_visible() const;
  [[nodiscard]] QWidget* get_widget() const { return mpWidget.get(); }
  void add_line(const QString&);
  void set_current_service(u32 iSId) const;

private:
  const QString mChannel;
  const i32 mNumColumns;
  DabRadio* const mpDabRadio;
  QScopedPointer<QWidget> mpWidget;
  QTableWidget* mpTableWidget = nullptr;
  QPushButton* mpBtnSaveTable = nullptr;
  QPushButton* mpBtnOpenFolder = nullptr;
  inline static QString sLastSavedFilePath; // static, as this object is created anew with each file or channel change
  i32 mSegmentId = 0;

  i16 _add_row() const;
  QByteArray _get_csv_data() const;
  u32 _get_service_id(i32 iRowIdx) const;

private slots:
  void _slot_service_double_clicked(i32 iRowIdx, i32 iColIdx);
  void _slot_save_table();
  void _slot_open_folder();

signals:
  void signal_go_service_id(u32);
};

