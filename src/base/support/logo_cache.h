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
#include <QHash>
#include <QImage>
#include <QString>

// Persistent cache of the station logos received via SPI, so they are also known for services of other ensembles
// and after a restart. A logo is identified by the ECC of the ensemble and the SId of the service (ECC 0 = unknown)
// and stored as square PNG file of cLogoSize pixels.
class LogoCache
{
public:
  static constexpr i32 cLogoSize = 64;

  explicit LogoCache(const QString& iDirPath); // the directory is created if needed
  ~LogoCache() = default;

  // stores the logo if it is new or changed, returns true in this case
  bool store(u8 iEcc, u32 iSId, const QImage& iLogo) const;
  // returns a null image if no logo is known
  [[nodiscard]] QImage get(u8 iEcc, u32 iSId) const;

  [[nodiscard]] static QString file_name(u8 iEcc, u32 iSId);
  // scales the logo into a transparent square of cLogoSize pixels (keeping the aspect ratio)
  [[nodiscard]] static QImage to_square(const QImage& iLogo);

private:
  const QString mDirPath;
  mutable QHash<u64, QImage> mImages; // also caches unknown logos as null image, so the file system is only asked once

  [[nodiscard]] static u64 _key(const u8 iEcc, const u32 iSId) { return ((u64)iEcc << 32) | iSId; }
};
