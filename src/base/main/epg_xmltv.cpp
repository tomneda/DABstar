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
#include "epg_xmltv.h"
#include "qt_compat.h"
#include <QXmlStreamWriter>
#include <cstdlib>

QByteArray EpgXmltv::create(const std::vector<SChannel>& iChannels, const QString& iSourceInfo)
{
  QByteArray data;
  QXmlStreamWriter xml(&data);
  xml.setAutoFormatting(true);
  xml.setAutoFormattingIndent(2);

  xml.writeStartDocument();
  xml.writeDTD(QSL("<!DOCTYPE tv SYSTEM \"xmltv.dtd\">"));
  xml.writeStartElement(QSL("tv"));
  xml.writeAttribute(QSL("generator-info-name"), QSL(PRJ_NAME));
  if (!iSourceInfo.isEmpty())
  {
    xml.writeAttribute(QSL("source-info-name"), iSourceInfo);
  }

  // all channels have to be written before the programmes
  for (const SChannel& channel : iChannels)
  {
    xml.writeStartElement(QSL("channel"));
    xml.writeAttribute(QSL("id"), channel.id);
    for (const QString& name : channel.displayNames)
    {
      xml.writeTextElement(QSL("display-name"), name);
    }
    xml.writeEndElement(); // channel
  }

  for (const SChannel& channel : iChannels)
  {
    for (const Spi::SProgramme& programme : channel.programmes)
    {
      const QString title = programme.names.best();

      if (!programme.startTime.isValid() || title.isEmpty()) // both are mandatory in XMLTV
      {
        continue;
      }

      xml.writeStartElement(QSL("programme"));
      xml.writeAttribute(QSL("start"), format_time(programme.startTime, programme.ltoMinutes));
      if (const QDateTime stop = programme.stop_time(); stop.isValid())
      {
        xml.writeAttribute(QSL("stop"), format_time(stop, programme.ltoMinutes));
      }
      xml.writeAttribute(QSL("channel"), channel.id);

      xml.writeTextElement(QSL("title"), title);

      const QString desc = (!programme.longDescription.isEmpty() ? programme.longDescription : programme.shortDescription);
      if (!desc.isEmpty())
      {
        xml.writeTextElement(QSL("desc"), desc);
      }

      xml.writeEndElement(); // programme
    }
  }

  xml.writeEndElement(); // tv
  xml.writeEndDocument();
  return data;
}

QString EpgXmltv::channel_id(const u8 iEcc, const u32 iSId)
{
  if (iEcc == 0)
  {
    return QSL("%1.dab").arg(iSId, 4, 16, QChar('0'));
  }
  return QSL("%1.%2.dab").arg(iSId, 4, 16, QChar('0')).arg(iEcc, 2, 16, QChar('0'));
}

QString EpgXmltv::format_time(const QDateTime& iUtc, const i32 iLtoMinutes)
{
  const QDateTime local = iUtc.toOffsetFromUtc(iLtoMinutes * 60);
  const i32 absMinutes = std::abs(iLtoMinutes);
  return local.toString(QSL("yyyyMMddHHmmss"))
       + QSL(" %1%2%3").arg(iLtoMinutes < 0 ? '-' : '+').arg(absMinutes / 60, 2, 10, QChar('0')).arg(absMinutes % 60, 2, 10, QChar('0'));
}
