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
#include "map_viewer.h"
#include "tile_map_widget.h"
#include "dabradio.h"
#include "setting_helper.h"
#include "tii_codes.h"
#include "qt_compat.h"
#include <QCheckBox>
#include <QCloseEvent>
#include <QHBoxLayout>
#include <QScrollBar>
#include <QSplitter>
#include <QTextBrowser>
#include <QVBoxLayout>
#include <algorithm>
#include <limits>

using namespace MapProjection;

MapViewer::MapViewer(DabRadio* const ipDabRadio, const cf32& iHomeLocation)
  : QWidget(nullptr)
  , mHomeLocation(iHomeLocation)
  , mHomeValid(std::real(iHomeLocation) != 0.0f && std::imag(iHomeLocation) != 0.0f)
{
  setWindowTitle(PRJ_NAME " - TII map");
  setWindowFlag(Qt::Tool, true); // does not generate a task bar icon
  setAttribute(Qt::WA_QuitOnClose, false);

  mpMap = new TileMapWidget(this);
  mpSideBar = new QTextBrowser(this);
  mpSideBar->setOpenLinks(false);
  mpSideBar->setMinimumWidth(150);

  mShowRxEstimate = Settings::MapViewer::varShowRxEstimate.read().toBool();
  mpCbShowRxEstimate = new QCheckBox(QSL("Estimate receiver position"), this);
  mpCbShowRxEstimate->setChecked(mShowRxEstimate);
  mpCbShowRxEstimate->setToolTip(QSL(
    "<p><b>Estimate the receiver position from the received TII transmitters</b></p>"
    "<p>The levels of the received transmitters are compared with a simple propagation model: "
    "the level decreases with the distance and increases with the transmitter power (ERP) from the TII database. "
    "A grid search looks for the position where this model fits the measured levels best. "
    "The receiver has also to be within the radio horizon of each received transmitter.</p>"
    "<p>The blue cross marks the estimated position, the circle encloses the area where the receiver can be with "
    "about 95% probability. It grows if the measured levels do not fit the model well.</p>"
    "<p>This is useful while playing a recorded file, where the recording location is unknown. "
    "With a known home position, the deviation from home shows the quality of the estimation.</p>"
    "<p><b>Limitations:</b></p>"
    "<ul>"
    "<li>The result is only a rough region, not an exact position. Errors of several tens of kilometers are normal.</li>"
    "<li>Terrain, line of sight (e.g. to transmitters on mountains), directional antennas and building shadowing "
    "influence the levels much more than the model covers.</li>"
    "<li>If all transmitters are on one side of the receiver, distance and path loss can hardly be distinguished.</li>"
    "<li>Wrong or missing entries in the TII database (position, power, height) falsify the result.</li>"
    "<li>At least 3 transmitters with database entries are needed.</li>"
    "</ul>"
    "<p>The side bar shows the level deviation from the model (dB RMS): up to about 3 dB the estimation is useful, "
    "with much larger values it is only a hint for the region.</p>"));
  connect(mpCbShowRxEstimate, &QCheckBox::toggled, this, &MapViewer::_slot_show_rx_estimate_toggled);

  auto* const pSidePanel = new QWidget(this);
  auto* const pSideLayout = new QVBoxLayout(pSidePanel);
  pSideLayout->setContentsMargins(4, 4, 0, 0);
  pSideLayout->addWidget(mpCbShowRxEstimate);
  pSideLayout->addWidget(mpSideBar);

  mpSplitter = new QSplitter(Qt::Horizontal, this);
  mpSplitter->addWidget(mpMap);
  mpSplitter->addWidget(pSidePanel);
  mpSplitter->setStretchFactor(0, 1); // only the map grows when the window is resized
  mpSplitter->setStretchFactor(1, 0);
  mpSplitter->setChildrenCollapsible(false);

  auto* const pLayout = new QHBoxLayout(this);
  pLayout->setContentsMargins(0, 0, 0, 0);
  pLayout->addWidget(mpSplitter);

  resize(1000, 650);
  Settings::MapViewer::posAndSize.read_widget_geometry(this);

  if (!mpSplitter->restoreState(Settings::MapViewer::varSplitterState.read().toByteArray()))
  {
    // default: side bar just wide enough for the longest typical text line of a transmitter entry
    const i32 sideBarWidth = mpSideBar->fontMetrics().horizontalAdvance("Latitude 00.0000°, Longitude 000.0000°") + 40;
    mpSplitter->setSizes({ std::max(200, width() - sideBarWidth), sideBarWidth });
  }

  if (mHomeValid) // the home position is optional while playing a file
  {
    const SGeoPos home{ std::real(mHomeLocation), std::imag(mHomeLocation) };
    mpMap->set_home(home);
    mpMap->set_view(home, 8);
  }
  else
  {
    mpMap->clear_home();
  }

  connect(mpMap, &TileMapWidget::signal_marker_clicked, this, &MapViewer::_slot_marker_clicked);
  connect(mpMap, &TileMapWidget::signal_view_changed_by_user, this, [this]() { mSuppressAutoFrame = true; });
  // queued, as the slot deletes this object
  connect(this, &MapViewer::signal_terminating, ipDabRadio, &DabRadio::slot_map_terminate, Qt::QueuedConnection);
  connect(&mUpdateTimer, &QTimer::timeout, this, &MapViewer::_slot_update_timeout);

  _update_side_bar();
  mUpdateTimer.start(cUpdateIntervalMs);
  show();
}

MapViewer::~MapViewer()
{
  mUpdateTimer.stop();
  Settings::MapViewer::posAndSize.write_widget_geometry(this);
  Settings::MapViewer::varSplitterState.write(mpSplitter->saveState());
}

void MapViewer::closeEvent(QCloseEvent* const ipEvent)
{
  mUpdateTimer.stop();
  if (!mTerminating)
  {
    mTerminating = true;
    emit signal_terminating();
  }
  ipEvent->accept();
}

void MapViewer::reset()
{
  mPendingTransmitters.clear();
  mShownTransmitters.clear();
  mAveragedTransmitters.clear();
  mRxEstimate = {};
  mpMap->clear_estimate();
  mSelectedText.clear();
  mNrTransmittersFramed = 0;
  mSuppressAutoFrame = false;
  mpMap->set_markers({});
  _update_side_bar();
}

void MapViewer::add_transmitter(const STiiDataEntry& iTiiDataEntry, const f32 iStrength, const f32 iDistance, const f32 iAzimuth, const bool iNonEtsi)
{
  // check if entry was already added to the transmitter list
  const bool alreadyAdded = std::ranges::any_of(mPendingTransmitters, [&iTiiDataEntry](const STransmitter& iTr)
  {
    return iTr.latitude == iTiiDataEntry.latitude && iTr.longitude == iTiiDataEntry.longitude && iTr.transmitterName == iTiiDataEntry.transmitterName;
  });
  if (alreadyAdded)
  {
    return;
  }

  STransmitter tr;
  tr.latitude = iTiiDataEntry.latitude;
  tr.longitude = iTiiDataEntry.longitude;
  tr.transmitterName = iTiiDataEntry.transmitterName;
  tr.channelName = iTiiDataEntry.channel;
  tr.polarization = iTiiDataEntry.polarization;
  tr.direction = (iTiiDataEntry.direction.isEmpty() ? "undefined" : iTiiDataEntry.direction);
  tr.mainId = iTiiDataEntry.mainId;
  tr.subId = iTiiDataEntry.subId;
  tr.strength = iStrength;
  tr.distance = iDistance;
  tr.azimuth = iAzimuth;
  tr.power = iTiiDataEntry.power;
  tr.altitude = iTiiDataEntry.altitude;
  tr.height = iTiiDataEntry.height;
  tr.nonEtsi = iNonEtsi;
  mPendingTransmitters.emplace_back(tr);
}

void MapViewer::_slot_update_timeout()
{
  // show the transmitters collected since the last update
  mShownTransmitters = std::move(mPendingTransmitters);
  mPendingTransmitters.clear();

  std::vector<TileMapWidget::SMarker> markers;
  markers.reserve(mShownTransmitters.size());
  for (const STransmitter& tr : mShownTransmitters)
  {
    TileMapWidget::SMarker m;
    m.pos = { tr.latitude, tr.longitude };
    m.label = QString("%1-%2").arg(tr.mainId).arg(tr.subId);
    m.toolTip = QString("%1 %2km").arg(tr.transmitterName).arg(tr.distance, 0, 'f', 1);
    m.color = _get_marker_color(tr.strength);
    markers.emplace_back(m);
  }
  mpMap->set_markers(markers);

  _update_averaged_transmitters();
  _update_rx_estimate();
  _update_side_bar();
  _auto_frame();
}

void MapViewer::_slot_show_rx_estimate_toggled(const bool iChecked)
{
  mShowRxEstimate = iChecked;
  Settings::MapViewer::varShowRxEstimate.write(iChecked);
  _update_rx_estimate();
  _update_side_bar();
}

void MapViewer::_update_averaged_transmitters()
{
  // smooth the strengths over the updates, so that the estimation does not jump around
  const auto is_same = [](const STransmitter& iTr1, const STransmitter& iTr2)
  {
    return iTr1.latitude == iTr2.latitude && iTr1.longitude == iTr2.longitude && iTr1.transmitterName == iTr2.transmitterName;
  };

  for (SAveragedTx& avgTx : mAveragedTransmitters)
  {
    const auto it = std::ranges::find_if(mShownTransmitters, [&](const STransmitter& iTr) { return is_same(iTr, avgTx.tr); });
    if (it != mShownTransmitters.end())
    {
      avgTx.tr = *it;
      avgTx.avgStrength += cStrengthAvgAlpha * (it->strength - avgTx.avgStrength);
      avgTx.missingCnt = 0;
    }
    else
    {
      ++avgTx.missingCnt;
    }
  }

  // a lowered level would distort the level model, so transmitters which are not received anymore are removed
  std::erase_if(mAveragedTransmitters, [](const SAveragedTx& iAvgTx) { return iAvgTx.missingCnt > cMaxMissingUpdates; });

  for (const STransmitter& tr : mShownTransmitters)
  {
    if (std::ranges::none_of(mAveragedTransmitters, [&](const SAveragedTx& iAvgTx) { return is_same(iAvgTx.tr, tr); }))
    {
      mAveragedTransmitters.push_back({ tr, tr.strength, 0 });
    }
  }
}

void MapViewer::_update_rx_estimate()
{
  if (!mShowRxEstimate)
  {
    mRxEstimate = {};
    mpMap->clear_estimate();
    return;
  }

  std::vector<RxPositionEstimator::STxInput> txInputs;
  txInputs.reserve(mAveragedTransmitters.size());
  for (const SAveragedTx& avgTx : mAveragedTransmitters)
  {
    txInputs.push_back({ { avgTx.tr.latitude, avgTx.tr.longitude }, avgTx.avgStrength, avgTx.tr.power, avgTx.tr.height, avgTx.tr.altitude });
  }

  mRxEstimate = RxPositionEstimator::estimate(txInputs);

  if (mRxEstimate.valid)
  {
    mpMap->set_estimate(mRxEstimate.pos, mRxEstimate.radius_km);
  }
  else
  {
    mpMap->clear_estimate();
  }
}

void MapViewer::_auto_frame()
{
  if (mSuppressAutoFrame || mShownTransmitters.empty() || mNrTransmittersFramed >= mShownTransmitters.size())
  {
    return;
  }

  std::vector<SGeoPos> positions;
  positions.reserve(mShownTransmitters.size() + 1);
  f32 minDistKm = std::numeric_limits<f32>::max();
  for (const STransmitter& tr : mShownTransmitters)
  {
    positions.push_back({ tr.latitude, tr.longitude });
    minDistKm = std::min(minDistKm, tr.distance);
  }

  if (mHomeValid && minDistKm < cHomeInFrameMaxDistKm) // add home to zoom range if a transmitter is near enough
  {
    positions.push_back({ std::real(mHomeLocation), std::imag(mHomeLocation) });
  }
  else if (!mHomeValid && mRxEstimate.valid)
  {
    positions.push_back(mRxEstimate.pos);
  }

  mNrTransmittersFramed = mShownTransmitters.size();
  mpMap->fit_to(positions, cFramePaddingPx, cFrameMaxZoom);
}

void MapViewer::_slot_marker_clicked(const i32 iIdx)
{
  if (iIdx < 0 || iIdx >= (i32)mShownTransmitters.size())
  {
    return;
  }
  mSelectedText = _get_transmitter_text(mShownTransmitters[iIdx]);
  _update_side_bar();
}

QColor MapViewer::_get_marker_color(const f32 iStrength)
{
  // linear interpolation: alpha = 1.0 at -6dB, 0.2 at -30dB
  const f32 alpha = std::clamp(1.0f - (iStrength + 6.0f) * 0.80f / -24.0f, 0.2f, 1.0f);
  QColor color(Qt::red);
  color.setAlphaF(alpha);
  return color;
}

QString MapViewer::_get_transmitter_text(const STransmitter& iTr) const
{
  QString text = QString("<b>%1</b> (%2 kW)<br>"
                         "Altitude %3m, Height %4m<br>"
                         "Latitude %5&deg;, Longitude %6&deg;<br>"
                         "Polarization %7, Direction %8<br>"
                         "TII %9-%10%11, Level %12dB")
    .arg(iTr.transmitterName.toHtmlEscaped())
    .arg(iTr.power, 0, 'f', 2)
    .arg(iTr.altitude)
    .arg(iTr.height)
    .arg(iTr.latitude, 0, 'f', 4)
    .arg(iTr.longitude, 0, 'f', 4)
    .arg(iTr.polarization.toUpper().toHtmlEscaped())
    .arg(iTr.direction.toHtmlEscaped())
    .arg(iTr.mainId)
    .arg(iTr.subId)
    .arg(iTr.nonEtsi ? ", non-ETSI phases" : "")
    .arg(iTr.strength, 0, 'f', 1);

  if (mHomeValid)
  {
    text += QString("<br>Distance from home %1km %2&deg;").arg(iTr.distance, 0, 'f', 1).arg(iTr.azimuth, 0, 'f', 1);
  }
  return text;
}

void MapViewer::_update_side_bar() const
{
  QString html;

  if (!mSelectedText.isEmpty())
  {
    html += "<table border='1' cellpadding='6' cellspacing='0' width='100%'><tr><td>Selected:<br>" + mSelectedText + "</td></tr></table><br>";
  }

  html += QString("<b>Number of transmitters: %1</b><br>").arg(mShownTransmitters.size());
  if (!mShownTransmitters.empty())
  {
    html += "<b>Channel: " + mShownTransmitters.front().channelName.toHtmlEscaped() + "</b><br>";
  }
  if (mRxEstimate.valid)
  {
    html += QString("<br><b>Estimated receiver position:</b><br>"
                    "Latitude %1&deg;, Longitude %2&deg;<br>"
                    "Uncertainty &plusmn;%3km (from %4 transmitters)<br>"
                    "Path loss exponent %5<br>"
                    "Level deviation %6dB RMS<br>")
      .arg(mRxEstimate.pos.lat, 0, 'f', 4)
      .arg(mRxEstimate.pos.lon, 0, 'f', 4)
      .arg(mRxEstimate.radius_km, 0, 'f', 0)
      .arg(mRxEstimate.numUsed)
      .arg(mRxEstimate.pathLossExp, 0, 'f', 1)
      .arg(mRxEstimate.levelRms_dB, 0, 'f', 1);

    if (mHomeValid) // shows the quality of the estimation
    {
      const SGeoPos home{ std::real(mHomeLocation), std::imag(mHomeLocation) };
      html += QString("Deviation from home %1km<br>").arg(RxPositionEstimator::distance_km(mRxEstimate.pos, home), 0, 'f', 1);
    }
  }
  else if (mShowRxEstimate)
  {
    html += QSL("<br><b>Estimated receiver position:</b> needs at least %1 transmitters<br>").arg(RxPositionEstimator::cMinUsedTx);
  }
  html += "<br>";

  for (const STransmitter& tr : mShownTransmitters)
  {
    html += _get_transmitter_text(tr) + "<br><br>";
  }

  // keep the scroll position while the content is refreshed
  const i32 scrollPos = mpSideBar->verticalScrollBar()->value();
  mpSideBar->setHtml(html);
  mpSideBar->verticalScrollBar()->setValue(scrollPos);
}
