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

#include "path_elider.h"
#include "qt_compat.h"
#include <QDir>
#include <QFontMetrics>
#include <QStringList>
#include <algorithm>

QString shorten_home_path(const QString& iPath, const QString& iHomePath)
{
  QString home = iHomePath;
  while (home.size() > 1 && home.endsWith('/'))
  {
    home.chop(1);
  }

  if (home.isEmpty() || home == QSL("/") || !iPath.startsWith(home))
  {
    return iPath;
  }

  if (iPath.size() == home.size())
  {
    return QSL("~");
  }

  if (iPath.at(home.size()) != '/') // e.g. home "/home/tom" must not match "/home/tommy"
  {
    return iPath;
  }

  return QSL("~") + iPath.mid(home.size());
}

QString to_display_path(const QString& iPath)
{
  QString path = QDir::fromNativeSeparators(iPath);
#ifndef Q_OS_WIN // "~" is not common on Windows
  path = shorten_home_path(path, QDir::homePath());
#endif
  return QDir::toNativeSeparators(path);
}

QString elide_path(const QString& iPath, const QFontMetrics& iFm, const i32 iMaxWidth)
{
  const i32 maxWidth = std::max(iMaxWidth, 0);

  if (iFm.horizontalAdvance(iPath) <= maxWidth)
  {
    return iPath;
  }

  const QChar sep = (iPath.contains('\\') ? QChar('\\') : QChar('/'));
  QStringList parts = iPath.split(sep);

  while (parts.size() > 1 && parts.last().isEmpty()) // ignore trailing separators
  {
    parts.removeLast();
  }

  // the root is kept: "" for "/x", "~" for "~/x", "C:" for "C:\x", or the 4 parts "", "", server, share for "\\server\share\x"
  const i32 headCount = (parts.size() > 2 && parts[0].isEmpty() && parts[1].isEmpty() ? 4 : 1);

  if (parts.size() < headCount + 2) // there is no folder in the middle which could be replaced
  {
    return iFm.elidedText(iPath, Qt::ElideMiddle, maxWidth);
  }

  const QStringList head = parts.mid(0, headCount);
  QStringList tail = parts.mid(headCount);
  QString candidate;

  // replace more and more of the leading folders after the root with "…" until the text fits
  while (tail.size() > 1)
  {
    tail.removeFirst();
    candidate = (head + QStringList{ QString(QChar(0x2026)) } + tail).join(sep);

    if (iFm.horizontalAdvance(candidate) <= maxWidth)
    {
      return candidate;
    }
  }

  return iFm.elidedText(candidate, Qt::ElideMiddle, maxWidth);
}
