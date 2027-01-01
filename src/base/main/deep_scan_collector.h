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
#include "service_data_sink.h"
#include "tii_detector.h"
#include <QByteArray>
#include <QDateTime>
#include <QObject>
#include <QSet>
#include <QString>
#include <map>
#include <memory>
#include <optional>
#include <vector>

// Collects the data of all services of one file while a deep scan reads it. Each service gets its own sink, so the data of the
// services decoded at the same time are not mixed up. There is no relation to the GUI or the database here.
class DeepScanCollector : public QObject
{
  Q_OBJECT
public:
  struct SServiceResult
  {
    QString label;
    i32 numSlides = 0; // different slides
    bool hasDlPlus = false;
    bool hasDrc = false;
  };

  struct STransmitter
  {
    u8 mainId = 0;
    u8 subId = 0;
  };

  struct SResult
  {
    std::map<u32, SServiceResult> services; // key is the SId
    i32 numSlides = 0;                      // different slides of all services
    i32 numDlPlus = 0;                      // services with DL Plus
    i32 numDrc = 0;                         // services with DRC data
    i32 numTransmitters = 0;
    std::optional<STransmitter> strongestTransmitter;
    std::optional<f64> audioErrorRate;      // in percent, empty if there was no audio frame
  };

  explicit DeepScanCollector(QObject* ipParent = nullptr);
  ~DeepScanCollector() override = default;

  // iSpiXPadAppTy: see ServiceDataSink. A service known already gets the same sink again (e.g. for its secondary data service).
  ServiceDataSink& add_service(u32 iSId, const QString& iLabel, i16 iSpiXPadAppTy = -1);
  void add_tii(const std::vector<STiiResult>& iTiiList);
  [[nodiscard]] SResult get_result() const;

  // The start of the recording, given by a time received after iPlayTime_ms of the file
  [[nodiscard]] static QDateTime calc_start_time(const QDateTime& iUtc, i64 iPlayTime_ms) { return iUtc.addMSecs(-iPlayTime_ms); }

private:
  static constexpr i32 cMinTiiDetections = 2; // ignore transmitters detected only once (could be a wrong detection), if there were enough TII results

  struct SService
  {
    QString label;
    std::unique_ptr<ServiceDataSink> pSink;
    QSet<QByteArray> objectHashes; // of all MOT objects
    i32 numSlides = 0;
    bool hasDlPlus = false;
  };

  struct STii
  {
    i32 numDetections = 0;
    f64 sumStrength = 0.0;
  };

  std::map<u32, SService> mServices; // key is the SId
  QSet<QByteArray> mSlideHashes;     // of all services
  std::map<std::pair<u8, u8>, STii> mTiiMap; // key is the main and sub id
  i32 mNumTiiResults = 0;

  void _handle_mot_object(u32 iSId, const QByteArray& iData, i32 iContentType);

signals:
  // only emitted for objects of a service which were not received before
  void signal_new_mot_object(const QByteArray& oData, i32 oContentType, const QString& oServiceLabel);
};
