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
#include "spi_types.h"
#include <QByteArray>
#include <QDateTime>
#include <QString>
#include <vector>

// Creates an XMLTV document (see https://github.com/XMLTV/xmltv/blob/master/xmltv.dtd) of the EPG data of an ensemble,
// so the data can be used by other applications (e.g. Kodi, Tvheadend, Jellyfin).
class EpgXmltv
{
public:
  struct SChannel
  {
    QString id;                         // unique id, see channel_id()
    std::vector<QString> displayNames;  // the first one is the preferred name
    std::vector<Spi::SProgramme> programmes;
  };

  // iSourceInfo is written as source-info-name (e.g. the ensemble name)
  [[nodiscard]] static QByteArray create(const std::vector<SChannel>& iChannels, const QString& iSourceInfo);

  // e.g. "d210.e0.dab" (SId and ECC in hex), without ECC if it is unknown (0)
  [[nodiscard]] static QString channel_id(u8 iEcc, u32 iSId);
  // XMLTV time format "YYYYMMDDhhmmss +hhmm" in the local time given by the offset
  [[nodiscard]] static QString format_time(const QDateTime& iUtc, i32 iLtoMinutes);
};
