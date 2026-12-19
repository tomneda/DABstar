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

#include "glob_defs.h"
#include "spi_types.h"
#include <QDate>
#include <QPixmap>
#include <QTimer>
#include <QWidget>
#include <functional>
#include <memory>
#include <vector>

#include "epg_manager.h"

class QListWidget;
class QLabel;
class QListWidgetItem;
class QPushButton;
class QSplitter;
class QTabBar;
class QTableWidget;
class QTextBrowser;

// EPG window: the services with programme data on the left, the programmes of the selected service and day on the right.
// Besides the current ensemble the other ensembles of the service list (with their cached EPG) can be shown, the services
// are grouped by the ensembles. All audio services are shown, the ones without programmes are greyed.
// Closing the window only hides it.
class EpgViewer : public QWidget
{
  Q_OBJECT

public:
  enum class EEpgService
  {
    Unknown,  // e.g. the FIB was not fully received yet
    None,     // the ensemble carries no EPG service, so no programme information is expected
    Available
  };

  struct SOtherEnsemble
  {
    QString channel;       // identifies the ensemble (the FId for played files)
    QString location;      // shown in the title: the channel or the file name
    QString ensembleLabel; // empty if not known
    EEpgService epgService = EEpgService::Unknown;
    u8 ecc = 0;            // ECC of the ensemble (0 if unknown), used for the cached station logos
    std::unique_ptr<EpgManager> pEpgManager;
  };

  using TLogoProvider = std::function<QImage(u8 iEcc, u32 iSId)>; // cached station logo, null image if not known

  explicit EpgViewer(const EpgManager* ipEpgManager); // the EPG of the current ensemble
  ~EpgViewer() override;

  void set_current_ensemble(const QString& iChannel, const QString& iLocation, const QString& iEnsembleLabel, EEpgService iEpgService, u8 iEcc);
  void set_logo_provider(const TLogoProvider& iProvider) { mLogoProvider = iProvider; } // used if the EPG data contain no logo of a service
  void set_show_all_services(bool iShowAll); // else only the services with programmes are shown (e.g. for the played files), the "EPG only" chip is hidden
  void set_other_ensembles(std::vector<SOtherEnsemble>&& iEnsembles); // ensembles without selectable services are not shown
  [[nodiscard]] bool has_other_ensembles() const { return mEnsembles.size() > 1; }
  void set_current_service(u32 iSId); // the currently played audio service of the current ensemble, it is selected and scrolled to
  void show_and_raise();
  void set_frozen(bool iFrozen); // a frozen viewer is shown disabled and not updated (e.g. while the new ensemble is loaded)

public slots:
  void slot_update();

protected:
  void hideEvent(QHideEvent* ipEvent) override;

private:
  static constexpr i32 cHighlightUpdateIntervalMs = 20'000;
  static constexpr i32 cLogoSize = 32;
  static constexpr u32 cHeaderBgColor = 0x3A4250;         // ensemble header in the service list
  static constexpr u32 cCurHeaderBgColor = 0x3D5F8A;      // header of the current ensemble (like a checked filter chip)
  static constexpr u32 cHeaderTextColor = 0xFFFFFF;
  static constexpr u32 cNoProgrammesTextColor = 0x808690; // services without programme information
  static constexpr u32 cNoEpgServiceTextColor = 0x5C616B; // services of ensembles without EPG service (in italic)

  struct SEnsemble
  {
    QString channel;
    QString location;
    QString ensembleLabel;
    EEpgService epgService = EEpgService::Unknown;
    u8 ecc = 0;
    const EpgManager* pEpgManager = nullptr;
  };

  static constexpr i32 cRoleSId = Qt::UserRole;
  static constexpr i32 cRoleEnsembleIdx = Qt::UserRole + 1;

  const EpgManager* const mpEpgManager; // of the current ensemble
  std::vector<SOtherEnsemble> mOtherEnsembles;
  TLogoProvider mLogoProvider;
  std::vector<SEnsemble> mEnsembles; // the current ensemble first, then the other ensembles (see _get_display_order() for the shown order)
  QLabel* mpOutdatedHint = nullptr;
  QPushButton* mpBtnEpgOnly = nullptr; // filter chip: only services with programmes
  QPushButton* mpBtnTarget = nullptr;  // chip: selects the played service and scrolls the service list to it
  QListWidget* mpServiceList = nullptr;
  QTabBar* mpDayBar = nullptr;
  QTableWidget* mpProgrammeTable = nullptr;
  QTextBrowser* mpDetails = nullptr;
  QSplitter* mpSplitterH = nullptr;
  QSplitter* mpSplitterV = nullptr;
  QTimer mHighlightTimer;

  u32 mPlayedSId = 0;             // of the current ensemble, see set_current_service()
  usize mSelectedEnsembleIdx = 0; // index in mEnsembles
  u32 mSelectedSId = 0;
  QDate mSelectedDay;
  std::vector<QDate> mDays;
  std::vector<Spi::SProgramme> mShownProgrammes;
  bool mScrollToCurrent = true;
  bool mIsUpdating = false;
  bool mIsFrozen = false;
  bool mShowAllServices = true;
  bool mScrollToPlayedPending = false; // a new played service was set while the viewer was frozen
  EpgManager::EData mShownData = EpgManager::EData::Current; // of the selected ensemble, the outdated programmes are shown if no current ones are available

  void _update_ensembles();
  [[nodiscard]] const EpgManager& _selected_epg_manager() const { return *mEnsembles[mSelectedEnsembleIdx].pEpgManager; }
  [[nodiscard]] EpgManager::EData _get_shown_data(usize iEnsembleIdx) const;
  [[nodiscard]] static QString _get_ensemble_title(const SEnsemble& iEnsemble);
  [[nodiscard]] std::vector<usize> _get_display_order() const;
  [[nodiscard]] QDateTime _to_display_time(const QDateTime& iUtc) const;
  void _update_outdated_hint();
  void _update_service_list();
  void _scroll_to_selected_service() const;
  void _scroll_to_played_service() const;
  [[nodiscard]] QListWidgetItem* _find_service_item(usize iEnsembleIdx, u32 iSId) const;
  [[nodiscard]] QPixmap _get_logo(usize iEnsembleIdx, u32 iSId) const;
  QPixmap _create_logo_placeholder(const QString& iServiceLabel) const;
  void _update_day_bar();
  void _update_programme_table();
  void _update_highlight();
  void _show_details(i32 iRow);
  static QString _get_duration_str(i32 iSeconds);

private slots:
  void _slot_service_selected();
  void _slot_target_played_service();
  void _slot_service_double_clicked(const QListWidgetItem* ipItem);
  void _slot_day_selected(i32 iIdx);
  void _slot_programme_selected();

signals:
  void signal_service_selected(u32 oSId); // the user wants to listen to this service of the current ensemble
  void signal_service_of_other_ensemble_selected(const QString& oChannel, u32 oSId); // the user wants to listen to this service of another ensemble
};
