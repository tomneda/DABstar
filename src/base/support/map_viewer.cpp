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
#include "kml_writer.h"
#include "qt_compat.h"
#include <QCheckBox>
#include <QClipboard>
#include <QCloseEvent>
#include <QComboBox>
#include <QDesktopServices>
#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QGuiApplication>
#include <QHBoxLayout>
#include <QLabel>
#include <QMessageBox>
#include <QProcess>
#include <QPushButton>
#include <QScrollBar>
#include <QStandardPaths>
#include <QUrl>
#include <QSplitter>
#include <QTextBrowser>
#include <QVBoxLayout>
#include <algorithm>
#include <limits>
#include <optional>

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
  mpCbShowRxEstimate = new QCheckBox(QSL("Estimate receiver position (exp.) "), this);
  mpCbShowRxEstimate->setChecked(mShowRxEstimate);
  mpCbShowRxEstimate->setToolTip(tr(
    "<p><b>Estimate the receiver position from the received TII transmitters (experimental)</b></p>"
    "<p><b>This is an experimental function to play with. The result can be totally wrong, so do not rely on it.</b></p>"
    "<p>A grid search looks for the position which fits best to the measured levels and delays of the received transmitters:</p>"
    "<ul>"
    "<li><b>Level:</b> decreases with the distance and increases with the transmitter power (ERP) from the TII database.</li>"
    "<li><b>Delay:</b> the TII phases show how much longer the signal of one transmitter travels than that of another one.</li>"
    "</ul>"
    "<p>Positions within the radio horizon of the received transmitters are preferred. "
    "Transmitters with a high SNR have to be within it.</p>"
    "<p>The blue cross marks the estimated position. The blue area shows where the receiver could be according to the model: "
    "the more intense, the more probable. The real position can also be outside of it. The area is often stretched, "
    "as the distance to the transmitters is harder to estimate than the direction, and it grows if the measured values "
    "do not fit the model well.</p>"
    "<p>This is useful while playing a recorded file, where the recording location is unknown. "
    "With a known home position, the deviation from home shows the quality of the estimation.</p>"
    "<p><b>Limitations:</b></p>"
    "<ul>"
    "<li>The result is at best a rough region, not an exact position. Errors of several tens of kilometers and more are normal.</li>"
    "<li>Terrain, line of sight (e.g. to transmitters on mountains), directional antennas and building shadowing "
    "influence the levels much more than the model covers.</li>"
    "<li>The network operators delay single transmitters intentionally. These delays are unknown. "
    "Single delayed transmitters are tolerated, but several ones falsify the result.</li>"
    "<li>If all transmitters are on one side of the receiver, the distance can hardly be determined.</li>"
    "<li>Wrong or missing entries in the TII database (position, power, height) falsify the result.</li>"
    "<li>A single transmitter far away from all others is ignored if it does not fit to them. This is shown in the side bar.</li>"
    "<li>At least 3 transmitters with database entries are needed.</li>"
    "</ul>"
    "<p>The side bar shows the deviation of the levels (dB RMS) and of the delays (km RMS) from the model. Large values mean that "
    "the measurement does not fit the model, but also small values are no guarantee for a correct position.</p>"));
  connect(mpCbShowRxEstimate, &QCheckBox::toggled, this, &MapViewer::_slot_show_rx_estimate_toggled);

  mShowRxArea = Settings::MapViewer::varShowRxArea.read().toBool();
  mpCbShowRxArea = new QCheckBox(QSL("Show uncertainty area"), this);
  mpCbShowRxArea->setChecked(mShowRxArea);
  mpCbShowRxArea->setEnabled(mShowRxEstimate);
  mpCbShowRxArea->setToolTip(tr(
    "<p><b>Show the uncertainty area of the estimated receiver position (experimental)</b></p>"
    "<p>The blue area around the estimated position shows where the receiver could be according to the model: "
    "the more intense, the more probable. The real position can also be outside of it.</p>"
    "<p>If switched off, only the blue cross and the values in the side bar are shown. "
    "This applies also to the Google Earth export.</p>"));
  connect(mpCbShowRxArea, &QCheckBox::toggled, this, &MapViewer::_slot_show_rx_area_toggled);

  mpCmbMapLayer = new QComboBox(this);
  const QStringList layerNames = TileMapWidget::layer_names();
  for (i32 i = 0; i < (i32)layerNames.size(); ++i)
  {
    if (TileMapWidget::is_layer_available((TileMapWidget::ELayer)i))
    {
      mpCmbMapLayer->addItem(layerNames[i], i); // the layer is stored as item data, as not available layers are omitted
    }
  }
  mpCmbMapLayer->setToolTip(tr(
    "<p><b>Map background</b></p>"
    "<ul>"
    "<li><b>OpenStreetMap:</b> street map.</li>"
    "<li><b>OpenTopoMap:</b> topographic map with contour lines and hill shading. "
    "Shows transmitters on mountains and shadowed valleys, which influence the received levels a lot.</li>"
    "<li><b>Sentinel-2 (satellite):</b> cloudless satellite image. The resolution is only 10m per pixel, "
    "so it gets blurred when zooming in closely. "
    "Not available on Windows 10 and older, as the server requires TLS 1.3.</li>"
    "</ul>"
    "<p>The map tiles are loaded from the internet and cached on disk.</p>"));
  connect(mpCmbMapLayer, &QComboBox::currentIndexChanged, this, &MapViewer::_slot_map_layer_selected);
  const i32 layerIdx = mpCmbMapLayer->findData(Settings::MapViewer::varMapLayer.read().toInt());
  mpCmbMapLayer->setCurrentIndex(std::max(layerIdx, 0)); // use the first layer if the stored one is not available

  mpBtnGoogleEarth = new QPushButton(QSL("Google Earth"), this);
  mpBtnGoogleEarth->setToolTip(tr(
    "<p><b>Show in Google Earth</b></p>"
    "<p>Exports the shown transmitters, the home position and the estimated receiver position with its uncertainty area "
    "into a KML file and opens it in Google Earth Pro. There the transmitters are shown with their antenna height "
    "in a 3D view of the terrain.</p>"
    "<p>Google Earth Pro (desktop) has to be installed. If it is not found, the KML file is opened with the "
    "application registered for KML files.</p>"
    "<p>The export shows the state at the time of the click, it is not updated afterwards.</p>"));
  connect(mpBtnGoogleEarth, &QPushButton::clicked, this, &MapViewer::_slot_open_google_earth);

  mpBtnGoogleEarthWeb = new QPushButton(QSL("Google Earth Web"), this);
  mpBtnGoogleEarthWeb->setToolTip(tr(
    "<p><b>Show in the web version of Google Earth</b></p>"
    "<p>Exports the shown transmitters, the home position and the estimated receiver position into a KML file in the "
    "download folder and opens the website earth.google.com in the browser (can be switched off in the shown message). No installation and no login are needed.</p>"
    "<p>The website cannot load the file by itself. It has to be opened there with "
    "<i>File &gt; Open local KML file</i>. The file path is copied to the clipboard for this. "
    "Do not use <i>Import</i>, as this needs a Google account.</p>"
    "<p>The website can be slow in Firefox. A Chromium-based browser (e.g. Brave, Chrome or Edge) works better.</p>"
    "<p>The uncertainty area is not shown in the web version.</p>"
    "<p>The export shows the state at the time of the click, it is not updated afterwards.</p>"));
  connect(mpBtnGoogleEarthWeb, &QPushButton::clicked, this, &MapViewer::_slot_open_google_earth_web);

  auto* const pMapRow = new QHBoxLayout();
  pMapRow->setContentsMargins(0, 0, 4, 0); // the side panel has no right margin, so the elements would end at the window border
  pMapRow->addWidget(new QLabel(QSL("Map"), this));
  pMapRow->addWidget(mpCmbMapLayer);
  pMapRow->addStretch(1);

  auto* const pEarthRow = new QHBoxLayout();
  pEarthRow->setContentsMargins(0, 0, 4, 0);
  pEarthRow->addWidget(mpBtnGoogleEarth);
  pEarthRow->addWidget(mpBtnGoogleEarthWeb);
  pEarthRow->addStretch(1);

  auto* const pSidePanel = new QWidget(this);
  auto* const pSideLayout = new QVBoxLayout(pSidePanel);
  pSideLayout->setContentsMargins(4, 4, 0, 0);
  pSideLayout->addLayout(pMapRow);
  pSideLayout->addLayout(pEarthRow);
  pSideLayout->addWidget(mpCbShowRxEstimate);
  pSideLayout->addWidget(mpCbShowRxArea);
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
  mSnr_dB = 0.0f;
  mRxEstimate = {};
  mAreaImage = {};
  mpMap->clear_estimate();
  mSelectedText.clear();
  mNrTransmittersFramed = 0;
  mSuppressAutoFrame = false;
  mpMap->set_markers({});
  _update_side_bar();
}

void MapViewer::add_transmitter(const STiiDataEntry& iTiiDataEntry, const f32 iStrength, const f32 iPhase, const f32 iDistance, const f32 iAzimuth, const bool iNonEtsi)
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
  tr.phase = iPhase;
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
  mpCbShowRxArea->setEnabled(iChecked);
  _update_rx_estimate();
  _update_side_bar();
  _auto_frame();
}

void MapViewer::_slot_show_rx_area_toggled(const bool iChecked)
{
  mShowRxArea = iChecked;
  Settings::MapViewer::varShowRxArea.write(iChecked);
  _show_rx_estimate_on_map(); // the area image is already calculated
}

void MapViewer::_slot_map_layer_selected(const i32 iIdx)
{
  if (iIdx < 0)
  {
    return;
  }
  const i32 layer = mpCmbMapLayer->itemData(iIdx).toInt();
  mpMap->set_layer((TileMapWidget::ELayer)layer);
  Settings::MapViewer::varMapLayer.write(layer);
}

QByteArray MapViewer::_create_kml(const QString& iAreaImageHref) const
{
  KmlWriter::SData data;
  data.title = QSL(PRJ_NAME " TII map");
  if (!mShownTransmitters.empty())
  {
    data.title += " - Channel " + mShownTransmitters.front().channelName;
  }

  for (const STransmitter& tr : mShownTransmitters)
  {
    data.transmitters.push_back({ { tr.latitude, tr.longitude },
                                  QString("%1-%2").arg(tr.mainId).arg(tr.subId),
                                  tr.transmitterName,
                                  _get_transmitter_text(tr),
                                  _get_kml_marker_color(tr.strength),
                                  tr.height });
  }

  if (mHomeValid)
  {
    data.home = SGeoPos{ std::real(mHomeLocation), std::imag(mHomeLocation) };
  }

  if (mRxEstimate.valid)
  {
    data.estimate = KmlWriter::SEstimate{ mRxEstimate.pos, _get_rx_estimate_text(), iAreaImageHref, mAreaImage.northWest, mAreaImage.southEast };
  }

  return KmlWriter::create(data);
}

bool MapViewer::_write_kml_file(const QString& iFilePath, const QString& iAreaImageHref)
{
  QFile file(iFilePath);
  if (!file.open(QIODevice::WriteOnly | QIODevice::Truncate) || file.write(_create_kml(iAreaImageHref)) < 0)
  {
    QMessageBox::warning(this, QSL("Google Earth"), QSL("The KML file could not be written:\n%1").arg(iFilePath));
    return false;
  }
  return true;
}

void MapViewer::_slot_open_google_earth()
{
  const QDir tempDir(QDir::tempPath());
  const QString filePath = tempDir.filePath(QSL("dabstar_tii_map.kml"));

  // the uncertainty area is a separate image next to the KML file, referenced relatively
  const QString areaImageName = QSL("dabstar_tii_map_area.png");
  const bool hasAreaImage = mRxEstimate.valid && mShowRxArea && !mAreaImage.image.isNull() && mAreaImage.image.save(tempDir.filePath(areaImageName), "PNG");

  if (!_write_kml_file(filePath, hasAreaImage ? areaImageName : QString()))
  {
    return;
  }

  // prefer Google Earth Pro if it is installed, otherwise take the application registered for KML files
  QString program;
  QStringList arguments;
#if defined(Q_OS_WIN)
  for (const QString& path : { QSL("C:/Program Files/Google/Google Earth Pro/client/googleearth.exe"),
                               QSL("C:/Program Files (x86)/Google/Google Earth Pro/client/googleearth.exe") })
  {
    if (QFileInfo::exists(path))
    {
      program = path;
      arguments = { QDir::toNativeSeparators(filePath) };
      break;
    }
  }
#elif defined(Q_OS_MACOS)
  if (QFileInfo::exists(QSL("/Applications/Google Earth Pro.app")))
  {
    program = QSL("open");
    arguments = { QSL("-a"), QSL("Google Earth Pro"), filePath };
  }
#else
  program = QStandardPaths::findExecutable(QSL("google-earth-pro"));
  if (program.isEmpty() && QFileInfo::exists(QSL("/opt/google/earth/pro/google-earth-pro")))
  {
    program = QSL("/opt/google/earth/pro/google-earth-pro");
  }
  arguments = { filePath };
#endif

  if (!program.isEmpty() && QProcess::startDetached(program, arguments))
  {
    return;
  }

  if (!QDesktopServices::openUrl(QUrl::fromLocalFile(filePath)))
  {
    QMessageBox::information(this, QSL("Google Earth"),
                             QSL("Google Earth Pro was not found and no application is registered for KML files.\n"
                                 "Please install Google Earth Pro, or open the file manually:\n%1").arg(filePath));
  }
}

void MapViewer::_slot_open_google_earth_web()
{
  // the download folder is easy to find in the file dialog of the browser
  QDir dir(QStandardPaths::writableLocation(QStandardPaths::DownloadLocation));
  if (dir.path() == QSL(".") || !dir.exists())
  {
    dir.setPath(QDir::tempPath());
  }
  const QString filePath = dir.absoluteFilePath(QSL("dabstar_tii_map.kml"));

  // without the uncertainty area, as the website cannot access a separate image file
  if (!_write_kml_file(filePath, {}))
  {
    return;
  }

  // there is no way to hand over a local file to the website, so the user has to open it there
  const QString nativePath = QDir::toNativeSeparators(filePath);
  const QString url = QSL("https://earth.google.com/web/");

  QMessageBox msgBox(QMessageBox::Information, QSL("Google Earth Web"),
                     QSL("Please open the exported file on this website:\n%1\n\n"
                         "1. Select \"File > Open local KML file\" in the menu\n"
                         "2. Choose this file (the path is copied to the clipboard):\n\n%2\n\n"
                         "Do not use \"Import\", as this needs a Google account.\n"
                         "If the website is slow (e.g. in Firefox), try a Chromium-based browser (e.g. Brave, Chrome or Edge).\n").arg(url, nativePath),
                     QMessageBox::Ok | QMessageBox::Cancel, this);
  msgBox.setDefaultButton(QMessageBox::Ok);
  msgBox.setTextInteractionFlags(Qt::TextSelectableByMouse); // to copy the address into another browser

  auto* const pCbOpenBrowser = new QCheckBox(QSL("Open the website in the default browser"), &msgBox);
  pCbOpenBrowser->setChecked(Settings::MapViewer::varOpenEarthWebBrowser.read().toBool());
  pCbOpenBrowser->setToolTip(tr(
    "<p>If switched on, the website is opened in the default browser after a click on OK.</p>"
    "<p>Switch this off if the website is already open or if another browser should be used. "
    "Then only the file is exported and its path is copied to the clipboard.</p>"));
  msgBox.setCheckBox(pCbOpenBrowser);

  if (msgBox.exec() != QMessageBox::Ok)
  {
    return;
  }

  const bool openBrowser = pCbOpenBrowser->isChecked();
  Settings::MapViewer::varOpenEarthWebBrowser.write(openBrowser);
  QGuiApplication::clipboard()->setText(nativePath);

  if (openBrowser && !QDesktopServices::openUrl(QUrl(url)))
  {
    QMessageBox::warning(this, QSL("Google Earth Web"), QSL("The browser could not be opened. Please open this address manually:\n%1").arg(url));
  }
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
    mAreaImage = {};
    mpMap->clear_estimate();
    return;
  }

  std::vector<RxPositionEstimator::STxInput> txInputs;
  txInputs.reserve(mAveragedTransmitters.size());
  for (const SAveragedTx& avgTx : mAveragedTransmitters)
  {
    // The phases have a common offset which can change with the receiver synchronization, so only the phases of the same
    // update are comparable. They are already averaged in the TII detector.
    const std::optional<f32> phase = (avgTx.missingCnt == 0 ? std::optional<f32>(avgTx.tr.phase) : std::nullopt);
    txInputs.push_back({ { avgTx.tr.latitude, avgTx.tr.longitude }, avgTx.avgStrength, avgTx.tr.power, avgTx.tr.height, avgTx.tr.altitude, phase });
  }

  mRxEstimate = RxPositionEstimator::estimate(txInputs, mSnr_dB);
  mIgnoredTxName = (mRxEstimate.ignoredIdx.has_value() ? mAveragedTransmitters[*mRxEstimate.ignoredIdx].tr.transmitterName : QString());

  if (mRxEstimate.valid)
  {
    mAreaImage = _create_area_image(mRxEstimate.area);
  }
  else
  {
    mAreaImage = {};
  }
  _show_rx_estimate_on_map();
}

void MapViewer::_show_rx_estimate_on_map()
{
  if (mRxEstimate.valid)
  {
    mpMap->set_estimate(mRxEstimate.pos, (mShowRxArea ? mAreaImage.image : QImage()), mAreaImage.northWest, mAreaImage.southEast);
  }
  else
  {
    mpMap->clear_estimate();
  }
}

MapViewer::SAreaImage MapViewer::_create_area_image(const RxPositionEstimator::SAreaGrid& iArea)
{
  SAreaImage result;
  if (iArea.numLat <= 0 || iArea.numLon <= 0)
  {
    return result;
  }

  // the more probable, the more opaque
  const QColor color(0x20, 0x50, 0xE0);
  result.image = QImage(iArea.numLon, iArea.numLat, QImage::Format_ARGB32);
  for (i32 latIdx = 0; latIdx < iArea.numLat; ++latIdx)
  {
    QRgb* const pLine = reinterpret_cast<QRgb*>(result.image.scanLine(iArea.numLat - 1 - latIdx)); // top row = north
    for (i32 lonIdx = 0; lonIdx < iArea.numLon; ++lonIdx)
    {
      const f32 weight = iArea.weight[(usize)latIdx * (usize)iArea.numLon + (usize)lonIdx];
      pLine[lonIdx] = qRgba(color.red(), color.green(), color.blue(), (i32)std::lround(weight * cAreaMaxAlpha));
    }
  }

  // the grid values are given at the cell centers, the image covers the whole cells
  result.northWest = { iArea.south + (iArea.numLat - 0.5) * iArea.latStep, iArea.west - 0.5 * iArea.lonStep };
  result.southEast = { iArea.south - 0.5 * iArea.latStep, iArea.west + (iArea.numLon - 0.5) * iArea.lonStep };
  return result;
}

void MapViewer::_auto_frame()
{
  if (mSuppressAutoFrame || mShownTransmitters.empty())
  {
    return;
  }

  const bool newTransmitters = (mShownTransmitters.size() > mNrTransmittersFramed);
  const bool estimateHidden = (mRxEstimate.valid && !mpMap->is_in_view(mRxEstimate.pos, cEstimateMarginPx));

  if (!newTransmitters && !estimateHidden)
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

  if (mRxEstimate.valid)
  {
    positions.push_back(mRxEstimate.pos);
  }

  // only zoom out if just the estimated position is not visible (some transmitters may currently not be received)
  const i32 maxZoom = (newTransmitters ? cFrameMaxZoom : std::min(mpMap->get_zoom(), cFrameMaxZoom));

  mNrTransmittersFramed = std::max(mNrTransmittersFramed, mShownTransmitters.size());
  mpMap->fit_to(positions, cFramePaddingPx, maxZoom);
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

QColor MapViewer::_get_kml_marker_color(const f32 iStrength)
{
  // On the satellite images of Google Earth, a bright yellow is better distinguishable from the terrain, the red home
  // and the blue estimation than red. The strength is shown by the saturation (transparent icons are hard to see).
  const f32 alpha = _get_marker_color(iStrength).alphaF(); // 0.2 (weak) ... 1.0 (strong)
  return QColor::fromHsvF(cKmlMarkerHue, cKmlMarkerMinSaturation + (1.0f - cKmlMarkerMinSaturation) * (alpha - 0.2f) / 0.8f, 1.0f);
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

QString MapViewer::_get_rx_estimate_text() const
{
  QString text = QString("Latitude %1&deg;, Longitude %2&deg;<br>"
                         "Uncertainty up to %3km (from %4 transmitters)<br>"
                         "Path loss exponent %5<br>"
                         "Level deviation %6dB RMS<br>")
    .arg(mRxEstimate.pos.lat, 0, 'f', 4)
    .arg(mRxEstimate.pos.lon, 0, 'f', 4)
    .arg(mRxEstimate.radius_km, 0, 'f', 0)
    .arg(mRxEstimate.numUsed)
    .arg(mRxEstimate.pathLossExp, 0, 'f', 1)
    .arg(mRxEstimate.levelRms_dB, 0, 'f', 1);

  if (mRxEstimate.numDelays > 0)
  {
    text += QString("Delay deviation %1km RMS<br>").arg(mRxEstimate.delayRms_km, 0, 'f', 1);
  }

  if (!mIgnoredTxName.isEmpty())
  {
    text += "Ignored as not fitting: " + mIgnoredTxName.toHtmlEscaped() + "<br>";
  }

  if (mHomeValid) // shows the quality of the estimation
  {
    const SGeoPos home{ std::real(mHomeLocation), std::imag(mHomeLocation) };
    text += QString("Deviation from home %1km<br>").arg(RxPositionEstimator::distance_km(mRxEstimate.pos, home), 0, 'f', 1);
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
    html += "<br><b>Estimated position (experimental):</b><br>" + _get_rx_estimate_text();
  }
  else if (mShowRxEstimate)
  {
    html += QSL("<br><b>Estimated position (experimental):</b><br>needs at least %1 transmitters<br>").arg(RxPositionEstimator::cMinUsedTx);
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
