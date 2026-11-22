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

#include "logo_cache.h"
#include "qt_compat.h"
#include <QDir>
#include <QLoggingCategory>
#include <QPainter>

Q_LOGGING_CATEGORY(sLogLogoCache, "LogoCache", QtWarningMsg)

LogoCache::LogoCache(const QString& iDirPath)
  : mDirPath(iDirPath)
{
  if (!mDirPath.isEmpty() && !QDir().mkpath(mDirPath))
  {
    qCWarning(sLogLogoCache) << "Could not create the logo cache directory" << mDirPath;
  }
}

QString LogoCache::file_name(const u8 iEcc, const u32 iSId)
{
  return QSL("%1_%2.png").arg(iEcc, 2, 16, QChar('0')).arg(iSId, 4, 16, QChar('0'));
}

bool LogoCache::store(const u8 iEcc, const u32 iSId, const QImage& iLogo) const
{
  if (iLogo.isNull() || mDirPath.isEmpty())
  {
    return false;
  }

  const QImage logo = to_square(iLogo);

  if (get(iEcc, iSId) == logo)
  {
    return false; // unchanged
  }

  const QString path = QDir(mDirPath).filePath(file_name(iEcc, iSId));

  if (!logo.save(path, "PNG"))
  {
    qCWarning(sLogLogoCache) << "Could not save the logo" << path;
    return false;
  }

  qCDebug(sLogLogoCache) << "Stored logo" << path;
  mImages[_key(iEcc, iSId)] = logo;
  return true;
}

QImage LogoCache::get(const u8 iEcc, const u32 iSId) const
{
  const u64 key = _key(iEcc, iSId);

  if (const auto it = mImages.constFind(key); it != mImages.cend())
  {
    return it.value();
  }

  QImage logo;
  if (!mDirPath.isEmpty())
  {
    logo.load(QDir(mDirPath).filePath(file_name(iEcc, iSId)), "PNG"); // stays a null image if the file does not exist
    if (!logo.isNull())
    {
      logo = logo.convertToFormat(QImage::Format_ARGB32); // same format as stored, so the comparison in store() works
    }
  }

  mImages.insert(key, logo);
  return logo;
}

// scales the logo into a transparent square of cLogoSize pixels (keeping the aspect ratio)
QImage LogoCache::to_square(const QImage& iLogo)
{
  QImage square(cLogoSize, cLogoSize, QImage::Format_ARGB32); // not premultiplied, so the PNG file gives back exactly the same image
  square.fill(Qt::transparent);

  const QImage scaled = iLogo.scaled(cLogoSize, cLogoSize, Qt::KeepAspectRatio, Qt::SmoothTransformation);
  QPainter painter(&square);
  painter.drawImage((cLogoSize - scaled.width()) / 2, (cLogoSize - scaled.height()) / 2, scaled);
  painter.end();
  return square;
}
