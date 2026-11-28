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
#include "mot_file_type.h"
#include "mot_content_types.h"
#include "qt_compat.h"
#include <QBuffer>
#include <QImageReader>

QString get_mot_file_extension(const QByteArray& iData, const i32 iContentType)
{
  QBuffer buffer;
  buffer.setData(iData);

  if (buffer.open(QIODevice::ReadOnly))
  {
    const QByteArray format = QImageReader::imageFormat(&buffer); // checks the content, not a file name

    if (format == "jpeg")
    {
      return QSL("jpg");
    }
    if (format == "png" || format == "gif" || format == "bmp")
    {
      return QString::fromLatin1(format);
    }
  }

  switch (static_cast<MOTContentType>(iContentType))
  {
  case MOTCTTextASCII:
  case MOTCTTextLatin1: return QSL("txt");
  case MOTCTTextHTML:   return QSL("html");
  case MOTCTTextPDF:    return QSL("pdf");
  default:              return {};
  }
}
