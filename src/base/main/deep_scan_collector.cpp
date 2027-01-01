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
#include "deep_scan_collector.h"
#include "mot_content_types.h"
#include <QCryptographicHash>
#include <algorithm>

DeepScanCollector::DeepScanCollector(QObject* const ipParent)
  : QObject(ipParent)
{
}

ServiceDataSink& DeepScanCollector::add_service(const u32 iSId, const QString& iLabel, const i16 iSpiXPadAppTy)
{
  SService& service = mServices[iSId];

  if (service.pSink == nullptr)
  {
    service.label = iLabel;
    service.pSink = std::make_unique<ServiceDataSink>(iSpiXPadAppTy);

    connect(service.pSink.get(), &ServiceDataSink::signal_mot_object, this, [this, iSId](const QByteArray& iData, const QString& /*iName*/, const i32 iContentType)
    {
      _handle_mot_object(iSId, iData, iContentType);
    });

    connect(service.pSink.get(), &ServiceDataSink::signal_dl_plus, this, [this, iSId](const SDlPlusInfo& iInfo)
    {
      mServices[iSId].hasDlPlus |= !iInfo.is_empty();
    });
  }

  return *service.pSink;
}

void DeepScanCollector::_handle_mot_object(const u32 iSId, const QByteArray& iData, const i32 iContentType)
{
  const QByteArray hash = QCryptographicHash::hash(iData, QCryptographicHash::Sha1);
  SService& service = mServices[iSId];

  if (iData.isEmpty() || service.objectHashes.contains(hash))
  {
    return; // the objects are usually repeated
  }

  service.objectHashes.insert(hash);

  if (getContentBaseType(static_cast<MOTContentType>(iContentType)) == MOTBaseTypeImage)
  {
    ++service.numSlides;
    mSlideHashes.insert(hash);
  }

  emit signal_new_mot_object(iData, iContentType, service.label);
}

void DeepScanCollector::add_tii(const std::vector<STiiResult>& iTiiList)
{
  ++mNumTiiResults;

  for (const STiiResult& tii : iTiiList)
  {
    if (tii.mainId != 0xFF)
    {
      STii& entry = mTiiMap[{ tii.mainId, tii.subId }];
      ++entry.numDetections;
      entry.sumStrength += tii.strength;
    }
  }
}

DeepScanCollector::SResult DeepScanCollector::get_result() const
{
  SResult result;
  i64 numFrames = 0;
  i64 numFaultyFrames = 0;

  for (const auto& [SId, service] : mServices)
  {
    const bool hasDrc = service.pSink->is_drc_present();
    result.services[SId] = { service.label, service.numSlides, service.hasDlPlus, hasDrc };
    result.numDlPlus += (service.hasDlPlus ? 1 : 0);
    result.numDrc += (hasDrc ? 1 : 0);
    numFrames += service.pSink->get_num_audio_frames();
    numFaultyFrames += service.pSink->get_num_faulty_audio_frames();
  }

  result.numSlides = (i32)mSlideHashes.size();

  if (numFrames > 0)
  {
    result.audioErrorRate = 100.0 * (f64)numFaultyFrames / (f64)numFrames;
  }

  // a transmitter which is strong over the whole file is preferred to one which was strong only for a short time
  const i32 minDetections = std::min(cMinTiiDetections, (mNumTiiResults + 1) / 2);
  f64 maxStrength = -1.0;

  for (const auto& [id, tii] : mTiiMap)
  {
    if (tii.numDetections < minDetections)
    {
      continue;
    }

    ++result.numTransmitters;

    if (tii.sumStrength > maxStrength)
    {
      maxStrength = tii.sumStrength;
      result.strongestTransmitter = STransmitter{ id.first, id.second };
    }
  }

  return result;
}
