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
#pragma once

#include "glob_data_types.h"
#include <QObject>
#include <QtSql/QSqlDatabase>

class DabDatabase;
class QSqlQuery;
class QTableView;
class QAbstractItemModel;

class ServiceDB : public QObject
{
  Q_OBJECT
public:
  explicit ServiceDB(const DabDatabase& iDabDatabase);
  ~ServiceDB() override = default;

  enum class EDataMode
  {
    DevicePlayer,
    FilePlayer
    // Temporary
  };

  enum EColIdx
  {
    CI_Fav,     // = 0
    CI_Service, // = 1
    CI_Channel, // = 2
    CI_SId,     // = 3
    CI_Ecc,     // = 4, ECC of the ensemble (0 if unknown), used for the station logos
    CI_MAX 
  };

  enum class ESortDir
  {
    ChangeSortDirection,
    KeepSortDirection,  // keep sorting-direction only if same column is chosen again, else it is forced to ascend sorting
    ForceSortAsc,
    ForceSortDesc
  };

  void set_data_mode(EDataMode iDataMode);
  void delete_table(const bool iDeleteFavorites); // deletes all services (and optionally favorites) of the current data mode
  bool set_ecc(const QString& iChannel, u8 iEcc); // returns true if the ECC has changed
  bool add_entry(const QString& iChannel, const QString& iServiceLabel, u32 iSId);
  bool delete_entry(const QString& iChannel, u32 iSId);
  bool delete_channel(const QString& iChannel);
  void sort_column(EColIdx iColIdx, ESortDir iSortDir);

  void set_favorite(const QString& iChannel, u32 iSId, bool iIsFavorite) const;
  [[nodiscard]] QList<QString> get_list_of_channels() const;
  [[nodiscard]] bool is_sort_desc() const;
  QAbstractItemModel* create_model(const QString& iFilterToFIdOrCh);

private:
  QSqlDatabase mDB;
  EColIdx mSortColIdx = CI_Service;
  bool mSortDesc = false;
  EDataMode mDataMode = EDataMode::DevicePlayer;

  [[nodiscard]] i32 _cur_mode() const;
  bool _exec(QSqlQuery& ioQuery, const char* iWhat) const;
};
