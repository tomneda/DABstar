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

#include "file_drop_filter.h"
#include <QWidget>
#include <QEvent>
#include <QDragEnterEvent>
#include <QDragMoveEvent>
#include <QDropEvent>
#include <QMimeData>
#include <QFileInfo>
#include <QUrl>

FileDropFilter::FileDropFilter(QWidget* const ipTarget)
  : QObject(ipTarget)
{
  ipTarget->setAcceptDrops(true);
  ipTarget->installEventFilter(this);
}

bool FileDropFilter::eventFilter(QObject* const ipObj, QEvent* const ipEvent)
{
  switch (ipEvent->type())
  {
  case QEvent::DragEnter:
  case QEvent::DragMove:
  {
    auto* const pEvent = static_cast<QDragMoveEvent*>(ipEvent); // QDragEnterEvent is derived from QDragMoveEvent
    if (!_get_local_paths(pEvent->mimeData()).isEmpty())
    {
      pEvent->acceptProposedAction();
    }
    else
    {
      pEvent->ignore();
    }
    return true;
  }
  case QEvent::Drop:
  {
    auto* const pEvent = static_cast<QDropEvent*>(ipEvent);
    const QStringList paths = _get_local_paths(pEvent->mimeData());
    if (paths.isEmpty())
    {
      pEvent->ignore();
      return true;
    }
    pEvent->acceptProposedAction();
    emit signal_paths_dropped(paths);
    return true;
  }
  default:
    break;
  }
  return QObject::eventFilter(ipObj, ipEvent);
}

QStringList FileDropFilter::_get_local_paths(const QMimeData* const ipMimeData)
{
  QStringList paths;

  if (ipMimeData == nullptr || !ipMimeData->hasUrls())
  {
    return paths;
  }

  for (const QUrl& url : ipMimeData->urls())
  {
    if (!url.isLocalFile())
    {
      continue;
    }

    const QString path = url.toLocalFile();
    const QFileInfo fileInfo(path);
    if (fileInfo.isFile() || fileInfo.isDir())
    {
      paths.append(path);
    }
  }

  return paths;
}
