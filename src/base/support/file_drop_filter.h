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

#include <QObject>
#include <QStringList>

class QWidget;
class QMimeData;

// Accepts local files and folders dragged onto a widget (e.g. from a file manager) and provides their paths with signal_paths_dropped()
class FileDropFilter : public QObject
{
  Q_OBJECT

public:
  explicit FileDropFilter(QWidget* ipTarget);
  ~FileDropFilter() override = default;

signals:
  void signal_paths_dropped(const QStringList& oPaths);

protected:
  bool eventFilter(QObject* ipObj, QEvent* ipEvent) override;

private:
  static QStringList _get_local_paths(const QMimeData* ipMimeData);
};
