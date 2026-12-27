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
#include "rx_position_estimator.h"
#include <QImage>
#include <QWidget>
#include <QString>
#include <QTimer>
#include <vector>

class DabRadio;
class TileMapWidget;
class QTextBrowser;
class QCheckBox;
class QComboBox;
class QPushButton;
class QSplitter;
struct STiiDataEntry;

// Transmitter map window: shows the home position and the received transmitters on a selectable map
// (streets, terrain or satellite), plus a side bar with details. The elements can be exported to Google Earth. The receiver position is also estimated from the received transmitters
// and shown (the home position is optional while playing a file).
// When the user closes the window, DabRadio::slot_map_terminate() is called (queued), which deletes this object.
class MapViewer : public QWidget
{
  Q_OBJECT

public:
  MapViewer(DabRadio* ipDabRadio, const cf32& iHomeLocation);
  ~MapViewer() override;

  void reset();
  [[nodiscard]] bool has_home() const { return mHomeValid; }
  void set_snr(const f32 iSnr_dB) { mSnr_dB = iSnr_dB; }
  void add_transmitter(const STiiDataEntry& iTiiDataEntry, f32 iStrength, f32 iPhase, f32 iDistance, f32 iAzimuth, bool iNonEtsi);

protected:
  void closeEvent(QCloseEvent* ipEvent) override;

private:
  static constexpr i32 cUpdateIntervalMs     = 2000;
  static constexpr f32 cHomeInFrameMaxDistKm = 200.0f;
  static constexpr i32 cFramePaddingPx       = 20;
  static constexpr i32 cEstimateMarginPx     = 10;    // the map is zoomed out if the estimated position is nearer to the border, less than cFramePaddingPx
  static constexpr i32 cFrameMaxZoom         = 13;
  static constexpr f32 cStrengthAvgAlpha     = 0.3f;  // smoothing of the transmitter strengths for the position estimation
  static constexpr f32 cKmlMarkerHue          = 55.0f / 360.0f;  // yellow
  static constexpr f32 cKmlMarkerMinSaturation = 0.25f;           // pale yellow for weak transmitters
  static constexpr i32 cMaxMissingUpdates    = 5;     // a transmitter is no longer used for the estimation if not received that often
  static constexpr i32 cAreaMaxAlpha         = 150;   // opacity of the most probable part of the uncertainty area

  struct STransmitter
  {
    f32 latitude;
    f32 longitude;
    QString transmitterName;
    QString channelName;
    QString polarization;
    QString direction;
    u8 mainId;
    u8 subId;
    f32 strength;
    f32 phase;      // TII phase in degree (relative signal delay)
    f32 distance;
    f32 azimuth;
    f32 power;
    i32 altitude;
    i32 height;
    bool nonEtsi;
  };

  struct SAveragedTx  // input of the receiver position estimation
  {
    STransmitter tr;
    f32 avgStrength;
    i32 missingCnt;
  };

  const cf32 mHomeLocation;
  const bool mHomeValid;
  TileMapWidget* mpMap = nullptr;
  QTextBrowser* mpSideBar = nullptr;
  QCheckBox* mpCbShowRxEstimate = nullptr;
  QCheckBox* mpCbShowRxArea = nullptr;
  QComboBox* mpCmbMapLayer = nullptr;
  QPushButton* mpBtnGoogleEarth = nullptr;
  QPushButton* mpBtnGoogleEarthWeb = nullptr;
  QSplitter* mpSplitter = nullptr;
  QTimer mUpdateTimer;

  std::vector<STransmitter> mPendingTransmitters;   // collected since last update
  std::vector<STransmitter> mShownTransmitters;
  std::vector<SAveragedTx> mAveragedTransmitters;   // collected since last reset, used for the position estimation
  RxPositionEstimator::SRxEstimate mRxEstimate;
  f32 mSnr_dB = 0.0f;       // SNR of the received signal (0 if unknown)
  QString mIgnoredTxName;   // transmitter ignored by the position estimation (empty if none)

  struct SAreaImage  // uncertainty area as image, linear in latitude and longitude, top row = north
  {
    QImage image;
    MapProjection::SGeoPos northWest{};  // outer edges
    MapProjection::SGeoPos southEast{};
  };
  SAreaImage mAreaImage;
  QString mSelectedText;
  usize mNrTransmittersFramed = 0;
  bool mSuppressAutoFrame = false;
  bool mTerminating = false;
  bool mShowRxEstimate = true;
  bool mShowRxArea = true;

  QString _get_transmitter_text(const STransmitter& iTr) const;
  QString _get_rx_estimate_text() const;
  QByteArray _create_kml(const QString& iAreaImageHref) const;
  bool _write_kml_file(const QString& iFilePath, const QString& iAreaImageHref);  // shows a message on failure
  static QColor _get_marker_color(f32 iStrength);
  static QColor _get_kml_marker_color(f32 iStrength);
  static SAreaImage _create_area_image(const RxPositionEstimator::SAreaGrid& iArea);
  void _update_side_bar() const;
  void _auto_frame();
  void _update_averaged_transmitters();
  void _update_rx_estimate();
  void _show_rx_estimate_on_map();

private slots:
  void _slot_update_timeout();
  void _slot_marker_clicked(i32 iIdx);
  void _slot_show_rx_estimate_toggled(bool iChecked);
  void _slot_show_rx_area_toggled(bool iChecked);
  void _slot_map_layer_selected(i32 iIdx);
  void _slot_open_google_earth();
  void _slot_open_google_earth_web();

signals:
  void signal_terminating();
};
