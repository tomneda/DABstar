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

#include "library_locator.h"
#include "qt_compat.h"
#include <QDir>
#include <QFileInfo>
#ifdef Q_OS_MACOS
  #include <QCoreApplication>
#endif
#ifdef Q_OS_WIN
  #include <QSettings>
#endif

QString locate_library_in_dirs(const QString& iLibName, const QStringList& iDirs, const QStringList& iSuffixes)
{
  QStringList fileNames{ iLibName };

  if (!iLibName.startsWith(QSL("lib")))
  {
    fileNames << QSL("lib") + iLibName;
  }

  for (const QString& dir : iDirs)
  {
    for (const QString& fileName : fileNames)
    {
      for (const QString& suffix : iSuffixes)
      {
        const QFileInfo fileInfo(QDir(dir).filePath(fileName + suffix));

        if (fileInfo.isFile())
        {
          return fileInfo.absoluteFilePath();
        }
      }
    }
  }

  return iLibName;
}

QString locate_library(const QString& iLibName)
{
#ifdef Q_OS_MACOS
  const QStringList dirs{
    QCoreApplication::applicationDirPath() + QSL("/../Frameworks"), // libraries deployed into the app bundle
    QSL("/usr/local/lib"),                                          // manual installations (e.g. old-dab rtlsdr), Homebrew on Intel
    QSL("/opt/homebrew/lib"),                                       // Homebrew on Apple Silicon
    QSL("/opt/local/lib"),                                          // MacPorts
  };
  // the SDRplay API installer provides the library with ".so" suffix also on macOS
  const QString path = locate_library_in_dirs(iLibName, dirs, { QSL(".dylib"), QSL(".so") });

  if (path != iLibName)
  {
    return path;
  }

  // some installers provide a framework instead (e.g. "libiio" -> /Library/Frameworks/iio.framework/iio)
  const QString frameworkName = iLibName.startsWith(QSL("lib")) ? iLibName.mid(3) : iLibName;
  const QFileInfo frameworkFile(QSL("/Library/Frameworks/%1.framework/%1").arg(frameworkName));

  if (frameworkFile.isFile())
  {
    return frameworkFile.absoluteFilePath();
  }
#endif

  return iLibName;
}

QString locate_sdrplay_library()
{
  const QString libName = QSL("sdrplay_api");

#ifdef Q_OS_WIN
#if defined(Q_PROCESSOR_ARM_64)
  const QString archDir = QSL("/arm64");
#elif defined(Q_PROCESSOR_X86_64)
  const QString archDir = QSL("/x64");
#else
  const QString archDir = QSL("/x86");
#endif

  const QStringList registryKeys{
    QSL("HKEY_LOCAL_MACHINE\\SOFTWARE\\SDRplay\\Service\\API"),
    QSL("HKEY_LOCAL_MACHINE\\SOFTWARE\\WOW6432Node\\SDRplay\\Service\\API"),
  };
  QStringList dirs;

  for (const QString& registryKey : registryKeys)
  {
    const QString installDir = QSettings(registryKey, QSettings::NativeFormat).value(QSL("Install_Dir")).toString();

    if (!installDir.isEmpty())
    {
      dirs << QDir::fromNativeSeparators(installDir) + archDir;
    }
  }

  const QString programFilesDir = qEnvironmentVariable("ProgramFiles");

  if (!programFilesDir.isEmpty())
  {
    dirs << QDir::fromNativeSeparators(programFilesDir) + QSL("/SDRplay/API") + archDir;
  }

  const QString path = locate_library_in_dirs(libName, dirs, { QSL(".dll") });

  if (path != libName)
  {
    return path;
  }
#endif

  return locate_library(libName);
}
