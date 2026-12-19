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
#include "dab_constants.h"
#include "service_db.h"
#include "ensemble_list/ensemble_list_filter_proxy.h"
#include <QObject>
#include <QStyledItemDelegate>
#include <QImage>
#include <functional>
#include <span>
#include <vector>

static constexpr bool cShowSIdInServiceList = false;

class DabRadio;
class QTableView;
class QSettings;

class CustomItemDelegate : public QStyledItemDelegate
{
  using QStyledItemDelegate::QStyledItemDelegate;
  Q_OBJECT
public:
  using TLogoProvider = std::function<QImage(u8 iEcc, u32 iSId)>;  // station logo, null image if not known
  using TProgrammeProvider = std::function<QString(u32 iSId)>;     // text of the current programme of a service of the running ensemble

  static constexpr i32 cRowHeight = 34;
  static constexpr i32 cLogoSize = 24;

  void set_current_service(const QString& iChannel, u32 iSId) { mCurChannel = iChannel; mCurSId = iSId; }
  void set_logo_provider(const TLogoProvider& iProvider) { mLogoProvider = iProvider; }
  void set_programme_provider(const TProgrammeProvider& iProvider) { mProgrammeProvider = iProvider; }

protected:
  void paint(QPainter* painter, const QStyleOptionViewItem& option, const QModelIndex& index) const override;
  QSize sizeHint(const QStyleOptionViewItem& option, const QModelIndex& index) const override;
  bool editorEvent(QEvent* event, QAbstractItemModel* model, const QStyleOptionViewItem& option, const QModelIndex& index) override;
  bool helpEvent(QHelpEvent* event, QAbstractItemView* view, const QStyleOptionViewItem& option, const QModelIndex& index) override;

private:
  const QPixmap mStarEmptyPixmap{":res/icons/starempty16.png"};   // draw a empty star icon for favorites
  const QPixmap mStarFilledPixmap{":res/icons/starfilled16.png"}; // draw a filled star icon for favorites
  QString mCurChannel;
  u32 mCurSId = 0;
  TLogoProvider mLogoProvider;
  TProgrammeProvider mProgrammeProvider;

  void _paint_service_cell(QPainter* ipPainter, const QStyleOptionViewItem& iOption, const QModelIndex& iIndex, bool iIsLiveChannel, bool iIsLivePlayed, const QColor& iTextColor) const;

signals:
  void signal_selection_changed_with_fav(const QString& oChannel, const QString& oService, u32 oSId, bool oIsFav);
  void signal_favorite_clicked(const QString& oChannel, u32 oSId, bool oNewIsFav); // click onto the star, the entry is not selected
};

class ServiceListHandler : public QObject
{
  Q_OBJECT
public:
  ServiceListHandler(const DabDatabase& iDabDatabase, QTableView* const ipSL);
  ~ServiceListHandler() override = default;

  using EDataMode = ServiceDB::EDataMode;
  using TSIdList = QList<u32>;
  using TChannelList = QList<QString>;

  void set_data_mode(EDataMode iDataMode);
  void set_sort_to_FId_Or_Ch(bool iShowOnlyCurrentFIdOrCh);
  void delete_table(const bool iDeleteFavorites);
  void create_new_table();
  void set_ecc(const QString& iChannel, u8 iEcc); // ECC of the ensemble, stored in the ensemble entry (not shown in the service list)
  void add_entry(const QString& iChannel, const QString& iServiceLabel, u32 iSId);
  void delete_not_existing_SId_at_channel(const QString& iChannel, const TSIdList& iSIdList);
  void delete_not_existing_channel(const TChannelList& iChList);
  void delete_channel(const QString& iChannel);
  void clear_selector();
  void set_selector(const QString& iChannel, u32 iSId);
  void set_selector_channel_only(const QString& iChannel);
  void set_favorite_state(const bool iIsFavorite);
  void reload_from_db(); // e.g. after a scan or after deleting ensemble list entries (their services are deleted, too)
  void jump_entries(i32 iSteps); // typ -1/+1, with wrap around
  void set_filter_text(const QString& iText); // shows only services containing the text in the service name or channel
  TSIdList get_list_of_SId_in_channel(const QString& iChannel) const;
  [[nodiscard]] TChannelList get_list_of_channels() const; // of all services (also the ones hidden by the filters), sorted
  [[nodiscard]] std::vector<SServiceId> get_services_in_channel(const QString& iChannel) const; // only SId and label are set
  [[nodiscard]] u8 get_ecc_of_channel(const QString& iChannel) const; // 0 if not known
  [[nodiscard]] QString find_channel_of_SIds(const std::span<const u32>& iSIds) const; // the channel containing the most of the services, empty if none
  void set_logo_provider(const CustomItemDelegate::TLogoProvider& iProvider) { mCustomItemDelegate.set_logo_provider(iProvider); }
  void set_programme_provider(const CustomItemDelegate::TProgrammeProvider& iProvider) { mCustomItemDelegate.set_programme_provider(iProvider); }
  void update_view() const; // repaints the rows, e.g. after new logos or programmes are received

  // additional filters of the shown services (combined with the filter text and the current channel filter)
  void set_favorites_only(bool iFavoritesOnly);
  [[nodiscard]] i32 get_num_services() const;  // without the additional filters and the filter text
  [[nodiscard]] i32 get_num_favorites() const; // without the additional filters and the filter text

private:
  QTableView* const mpTableView;
  ServiceDB mServiceDB;
  EnsembleListFilterProxy mProxyModel; // used here only for the filter text filter, the sorting is done by the database query
  CustomItemDelegate mCustomItemDelegate;
  QString mChannelLast;
  u32 mServiceIdLast = 0;
  bool mShowOnlyCurrentFIdOrCh = false;
  bool mFavoritesOnly = false;

  [[nodiscard]] bool _is_row_shown(const QAbstractItemModel* ipSrcModel, i32 iSrcRow) const;

  void _fill_table_view_from_db();
  void _fill_table_view_from_db_keeping_scroll_pos();
  void _jump_to_list_entry_and_emit_fav_status(const i32 iSkipOffset = 0, const bool iCenterContent = false);
  [[nodiscard]] i32 _find_current_service_row(const QAbstractItemModel* ipModel) const; // returns -1 if not found
  void _sort_and_update_service_list(i32 iIndex, ServiceDB::ESortDir iSortDir);

private slots:
  void _slot_selection_changed_with_fav(const QString& iChannel, const QString& iServiceLabel, u32 iSId, const bool iIsFav);
  void _slot_favorite_clicked(const QString& iChannel, u32 iSId, bool iNewIsFav);
  void _slot_header_clicked(i32 iIndex);

signals:
  void signal_selection_changed(const QString& oChannel, const QString& oService, const u32 oSId);
  void signal_favorite_status(bool oIsFav);
  void signal_list_reloaded(); // e.g. the number of services or favorites has changed
};
