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
#include "tii_manager.h"
#include "dabradio.h"
#include "configuration.h"
#include "dab_processor.h"
#include "map_viewer.h"
#include "setting_helper.h"
#include "compass_direction.h"
#include "window_visibility_watcher.h"
#include "qt_compat.h"
#include <QDir>
#include <QComboBox>
#include <QDateTime>
#include <QFile>
#include <QLabel>
#include <QLoggingCategory>
#include <QMessageBox>
#include <QWidget>

Q_LOGGING_CATEGORY(sLogTii, "TiiManager", QtInfoMsg)

// the TII library writes the downloaded TII database always to this file
static QString get_tii_file_name()
{
  return QDir::homePath() + "/.txdata.tii";
}

static QString tiiNumber(const i32 n)
{
  return n < 10 ? QSL("0%1").arg(n) : QString::number(n);
}

TiiManager::TiiManager(const SResourceConfig& cfg, QObject* parent)
  : QObject(parent)
  , mpConfig(cfg.pConfig)
  , mpCmbTiiList(cfg.pCmbTiiList)
  , mpLblTii(cfg.pLblTii)
  , mpLblTiiDetails(cfg.pLblTiiDetails)
  , mpParentWidget(cfg.pParentWidget)
{
  assert(mpConfig != nullptr);
  assert(mpCmbTiiList != nullptr);
  assert(mpLblTii != nullptr);
  assert(mpLblTiiDetails != nullptr);

  mTiiIndexCntTimer.setSingleShot(true);
  mTiiIndexCntTimer.setInterval(2000);  // cTiiIndexCntTimeoutMs
  connect(&mTiiIndexCntTimer, &QTimer::timeout, this, &TiiManager::_slot_tii_index_cnt_timeout);

  auto* watcher = new WindowVisibilityWatcher(mTiiListDisplay.get_widget(), this);
  connect(watcher, &WindowVisibilityWatcher::signal_visibility_changed, this, [this](bool visible) {
    mShowTiiListWindow = visible;
    if (!DabRadio::is_terminating() && !mSuppressVisibilityStore)
    {
      Settings::TiiViewer::varUiVisible.write(visible);
    }
  });

  mShowTiiListWindow = Settings::TiiViewer::varUiVisible.read().toBool();
}

void TiiManager::set_channel_info(const QString& fIdOrCh, const u32 eid, const QString& countryName, const QString& typeInfo)
{
  if (mCurFIdOrCh != fIdOrCh)
  {
    mTiiListDisplay.clear();
  }
  mCurFIdOrCh     = fIdOrCh;
  mCurEid         = eid;
  mCurCountryName = countryName;
  mCurTypeInfo    = typeInfo;
  mTiiListDisplay.set_channel(fIdOrCh);
}

bool TiiManager::init_tii_file()
{
  QString tiiFileName = get_tii_file_name();

  if (!QFile::exists(tiiFileName))
  {
    tiiFileName = ":res/txdata.tii";
  }

  const bool ok = mTiiHandler.fill_cache_from_tii_file(tiiFileName);

  if (!ok)
  {
    const QString toolTip = "File '" + tiiFileName + "' could not be loaded. So this feature is switched off.";
    emit signal_tii_file_status(false, toolTip);
  }
  else
  {
    emit signal_tii_file_status(true, {});
  }

  return ok;
}

bool TiiManager::fill_tii_cache(const QString& fileName)
{
  return mTiiHandler.fill_cache_from_tii_file(fileName);
}

void TiiManager::show_tii_display()
{
  mShowTiiListWindow = true;
  mTiiListDisplay.show();
}

void TiiManager::hide_tii_display()
{
  mTiiListDisplay.hide();
}

void TiiManager::clear_tii_list_and_label()
{
  mpCmbTiiList->clear();
  mpLblTii->setText("");
  mpLblTiiDetails->setText("");
  mTiiIndex = 0;
  mTiiListDisplay.clear();
}

void TiiManager::load_table()
{
  const QString tableFile = get_tii_file_name();

  mTiiHandler.loadTable(tableFile);

  if (mTiiHandler.is_valid())
  {
    QMessageBox::information(mpParentWidget, QSL("Success"), QSL("Loading and installing TII database completed\n"));
    fill_tii_cache(tableFile);
    emit signal_tii_file_status(true, {});
  }
  else
  {
    QMessageBox::information(mpParentWidget, QSL("Fail"), QSL("Loading database failed\n"));
    emit signal_tii_file_status(false, "Failed to load TII database.");
  }
}

void TiiManager::show_tii(const std::vector<STiiResult>& iTiiList)
{
  if (!mIsChannelRunning)
  {
    return;
  }

  const bool isDropDownVisible = mpCmbTiiList->view()->isVisible();
  const f32 ownLatitude   = real(mLocalPos);
  const f32 ownLongitude  = imag(mLocalPos);
  const bool ownCoordinatesSet = (ownLatitude != 0.0f && ownLongitude != 0.0f);

  if (mShowTiiListWindow)
  {
    mTiiListDisplay.start_adding();
  }

  if (!isDropDownVisible)
  {
    mpCmbTiiList->clear();
  }

  if (mShowTiiListWindow)
  {
    mTiiListDisplay.show();
    mTiiListDisplay.set_window_title("TII list of " + mCurTypeInfo);
  }

  mTransmitterIds = iTiiList;
  STiiDataEntry tr_fb; // fallback data storage if no database entry found

  for (u32 index = 0; index < mTransmitterIds.size(); index++)
  {
    const STiiResult& tii = mTransmitterIds[index];

    if (tii.mainId == 0xFF)
    {
      continue;
    }

    // while playing a file the channel is unknown, so the database lookup has to be done channel independent
    const STiiDataEntry* pTr = mTiiHandler.get_transmitter_data((mIsFileMode ? TiiHandler::cChannelAny : mCurFIdOrCh), mCurEid, tii.mainId, tii.subId);
    const bool dataValid = (pTr != nullptr);

    if (!dataValid)
    {
      tr_fb = {};
      tr_fb.mainId = tii.mainId;
      tr_fb.subId  = tii.subId;
      tr_fb.country = mCurCountryName;
      tr_fb.Eid    = mCurEid;
      tr_fb.transmitterName = "(no database entry)";
      pTr = &tr_fb;
    }

    TiiListDisplay::SDerivedData bd;

    if (dataValid)
    {
      if (ownCoordinatesSet)
      {
        bd.distance_km = mTiiHandler.distance(pTr->latitude, pTr->longitude, ownLatitude, ownLongitude);
        bd.corner_deg  = mTiiHandler.corner(pTr->latitude, pTr->longitude, ownLatitude, ownLongitude);
      }
      else
      {
        bd.distance_km = bd.corner_deg = 0.0f;
      }
    }
    else
    {
      bd = {};
    }
    bd.strength_dB     = log10_times_10(tii.strength);
    bd.phase_deg       = tii.phaseDeg;
    bd.isNonEtsiPhase  = tii.isNonEtsiPhase;

    if (index == 0) // show only the "strongest" transmitter in the ensemble header
    {
      _show_strongest_tii(tii, *pTr, bd, dataValid, ownCoordinatesSet, mTransmitterIds.size());
    }

    if (mShowTiiListWindow)
    {
      mTiiListDisplay.add_row(*pTr, bd, dataValid);
    }

    if (!isDropDownVisible)
    {
      if (dataValid)
      {
        if (ownCoordinatesSet)
        {
          mpCmbTiiList->addItem(QSL("%1/%2: %3  %4km  %5  %6m + %7m")
                                .arg(index + 1)
                                .arg(mTransmitterIds.size())
                                .arg(pTr->transmitterName)
                                .arg(bd.distance_km, 0, 'f', 1)
                                .arg(CompassDirection::get_compass_direction(bd.corner_deg).c_str())
                                .arg(pTr->altitude)
                                .arg(pTr->height));
        }
        else
        {
          mpCmbTiiList->addItem(QSL("%1/%2: %3 (set map coord. for dist./dir.) %4m + %5m")
                                .arg(index + 1)
                                .arg(mTransmitterIds.size())
                                .arg(pTr->transmitterName)
                                .arg(pTr->altitude)
                                .arg(pTr->height));
        }
      }
      else
      {
        mpCmbTiiList->addItem(QSL("%1/%2: No database entry found for TII %3-%4")
                              .arg(index + 1)
                              .arg(mTransmitterIds.size())
                              .arg(tiiNumber(tii.mainId))
                              .arg(tiiNumber(tii.subId)));
      }
    }

    if (mpMapViewer != nullptr && dataValid)
    {
      mpMapViewer->add_transmitter(*pTr, bd.strength_dB, bd.distance_km, bd.corner_deg, bd.isNonEtsiPhase);
    }
  }

  // iterate over combobox entries if auto-iterate is active
  if (mpConfig->cbAutoIterTiiEntries->isChecked() && mpCmbTiiList->count() > 0 && !isDropDownVisible)
  {
    mpCmbTiiList->setCurrentIndex((i32)mTiiIndex % mpCmbTiiList->count());

    if (!mTiiIndexCntTimer.isActive())
    {
      mTiiIndex = (mTiiIndex + 1) % (u32)mpCmbTiiList->count();
      mTiiIndexCntTimer.start();
    }
  }

  if (mShowTiiListWindow)
  {
    mTiiListDisplay.finish_adding();
  }
}

// Two lines in the ensemble header: the transmitter name, below the distance, the direction, the TII and the number of transmitters
void TiiManager::_show_strongest_tii(const STiiResult& iTii, const STiiDataEntry& iTr, const TiiListDisplay::SDerivedData& iDerived,
                                     const bool iDataValid, const bool iOwnCoordinatesSet, const usize iNumTransmitters) const
{
  const QString tiiStr = "TII " + tiiNumber(iTii.mainId) + "-" + tiiNumber(iTii.subId);
  QStringList details;

  if (iDataValid && iOwnCoordinatesSet)
  {
    details << QSL("%1 km %2").arg(iDerived.distance_km, 0, 'f', 1).arg(CompassDirection::get_compass_direction(iDerived.corner_deg).c_str());
  }
  details << tiiStr;
  details << QSL("1/%1").arg(iNumTransmitters);

  const QString name = (iDataValid ? iTr.transmitterName : tiiStr);
  const QString detailStr = details.join(QSL(" · "));
  const QString toolTip = QSL("<b>Strongest received transmitter</b><br>%1<br>%2").arg(iDataValid ? name : QSL("(no database entry)"), detailStr);
  mpLblTii->setText(name);
  mpLblTii->setToolTip(toolTip);
  mpLblTiiDetails->setText(detailStr);
  mpLblTiiDetails->setToolTip(toolTip);
}

void TiiManager::slot_use_strongest_peak(const bool iIsChecked)
{
  if (mpDabProcessor != nullptr)
  {
    mpDabProcessor->set_sync_on_strongest_peak(iIsChecked);
  }
}

void TiiManager::slot_handle_tii_collisions(const bool iIsChecked)
{
  if (mpDabProcessor != nullptr)
  {
    mpDabProcessor->set_tii_collisions(iIsChecked);
  }
}

void TiiManager::slot_handle_tii_threshold(const i32 trs)
{
  if (mpDabProcessor != nullptr)
  {
    mpDabProcessor->set_tii_threshold(trs);
  }
}

void TiiManager::slot_handle_tii_subid(const i32 subid)
{
  if (mpDabProcessor != nullptr)
  {
    mpDabProcessor->set_tii_sub_id(subid);
  }
}

void TiiManager::slot_handle_tii_button()
{
  mTiiListDisplay.setVisible(!mShowTiiListWindow);
}

void TiiManager::_slot_tii_index_cnt_timeout()
{
  // just reset the timer-active flag — next call to show_tii will increment and restart
}
