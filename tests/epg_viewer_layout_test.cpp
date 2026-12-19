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

  return ok ? 0 : 1;
}