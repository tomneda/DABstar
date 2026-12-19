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
#include "epg_viewer.h"
#include "setting_helper.h"

#include <QApplication>
#include <QLabel>
#include <QListWidget>
#include <QSettings>
#include <QSplitter>
#include <QTemporaryDir>
#include <cstdio>

namespace
{
bool check(const char* const iName, const bool iCondition)
{
  if (!iCondition)
  {
    std::fprintf(stderr, "failed: %s\n", iName);
  }
  return iCondition;
}

QLabel* find_outdated_hint(const EpgViewer& iViewer)
{
  for (QLabel* const pLabel : iViewer.findChildren<QLabel*>())
  {
    if (pLabel->styleSheet().contains("#A03030"))
    {
      return pLabel;
    }
  }
  return nullptr;
}

QSplitter* find_horizontal_splitter(const EpgViewer& iViewer)
{
  for (QSplitter* const pSplitter : iViewer.findChildren<QSplitter*>())
  {
    if (pSplitter->orientation() == Qt::Horizontal)
    {
      return pSplitter;
    }
  }
  return nullptr;
}

// the center color of the icon of the first service item, invalid if there is none
QColor get_service_icon_color(const EpgViewer& iViewer)
{
  const QListWidget* const pList = iViewer.findChild<QListWidget*>();
  if (pList == nullptr || pList->count() == 0)
  {
    return {};
  }
  const QImage image = pList->item(0)->icon().pixmap(32, 32).toImage();
  return image.pixelColor(image.width() / 2, image.height() / 2);
}

// A service without logo in the EPG data shows the cached logo of the logo provider (identified by ECC and SId)
bool check_logo_fallback()
{
  constexpr u8 cEcc = 0xE0;
  constexpr u32 cSId = 0xD123;

  EpgManager epgManager;
  epgManager.set_service_list({ { .serviceLabel = "Test Radio", .SId = cSId, .isAudioChannel = true, .hasSpiEpgData = false } });
  EpgViewer viewer(&epgManager);

  u8 requestedEcc = 0;
  u32 requestedSId = 0;
  viewer.set_logo_provider([&](const u8 iEcc, const u32 iSId)
  {
    requestedEcc = iEcc;
    requestedSId = iSId;
    QImage logo(64, 64, QImage::Format_ARGB32);
    logo.fill(Qt::red);
    return logo;
  });

  bool ok = true;
  viewer.set_current_ensemble("5C", "5C", "Test", EpgViewer::EEpgService::Available, 0);
  ok &= check("no cached logo without ECC", get_service_icon_color(viewer) != QColor(Qt::red));

  viewer.set_current_ensemble("5C", "5C", "Test", EpgViewer::EEpgService::Available, cEcc);
  ok &= check("cached logo shown", get_service_icon_color(viewer) == QColor(Qt::red));
  ok &= check("cached logo requested with ECC and SId", requestedEcc == cEcc && requestedSId == cSId);
  return ok;
}
}

int main(int argc, char* argv[])
{
  qputenv("QT_QPA_PLATFORM", "offscreen");
  QApplication app(argc, argv);

  const QTemporaryDir tempDir;
  if (!tempDir.isValid())
  {
    std::fprintf(stderr, "failed: temporary settings directory\n");
    return 1;
  }
  QSettings settings(tempDir.filePath("settings.ini"), QSettings::IniFormat);
  Settings::Storage::instance(&settings);

  EpgManager epgManager;
  EpgViewer viewer(&epgManager);
  QLabel* const pHint = find_outdated_hint(viewer);
  QSplitter* const pSplitter = find_horizontal_splitter(viewer);
  if (!check("outdated hint found", pHint != nullptr) || !check("main splitter found", pSplitter != nullptr))
  {
    return 1;
  }

  pHint->setText("No current programme information received, only outdated one (ensemble time Sat 19.12.2026 14:51). It is shown here for information.");
  pHint->show();
  viewer.resize(900, 800);
  viewer.show();
  app.processEvents();

  bool ok = true;
  ok &= check("hint fits its wrapped text in a tall window", pHint->height() <= pHint->heightForWidth(pHint->width()) + 1);
  ok &= check("splitter gets the remaining height", pSplitter->height() > viewer.height() / 2);

  viewer.resize(260, 800);
  app.processEvents();
  ok &= check("narrow hint fits its wrapped text", pHint->height() <= pHint->heightForWidth(pHint->width()) + 1);
  ok &= check("narrow hint wraps onto multiple lines", pHint->height() > pHint->fontMetrics().height() + 8);

  pHint->hide();
  app.processEvents();
  const i32 splitterHeightWithoutHint = pSplitter->height();
  pHint->show();
  app.processEvents();
  ok &= check("splitter shrinks to make room for the shown hint", pSplitter->height() < splitterHeightWithoutHint);
  ok &= check("shown hint still fits its wrapped text", pHint->height() <= pHint->heightForWidth(pHint->width()) + 1);

  ok &= check_logo_fallback();

  return ok ? 0 : 1;
}