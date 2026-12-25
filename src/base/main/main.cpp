/*
 * This file is adapted by Thomas Neder (https://github.com/tomneda)
 *
 * This project was originally forked from the project Qt-DAB by Jan van Katwijk. See https://github.com/JvanKatwijk/qt-dab.
 * Due to massive changes it got the new name DABstar. See: https://github.com/tomneda/DABstar
 *
 * The original copyright information is preserved below and is acknowledged.
 */

/*
 *    Copyright (C) 2014 .. 2020
 *    Jan van Katwijk (J.vanKatwijk@gmail.com)
 *    Lazy Chair Computing
 *
 *    This file is part of the Qt-DAB
 *
 *    Qt-DAB is free software; you can redistribute it and/or modify
 *    it under the terms of the GNU General Public License as published by
 *    the Free Software Foundation; either version 2 of the License, or
 *    (at your option) any later version.
 *
 *    Qt-DAB is distributed in the hope that it will be useful,
 *    but WITHOUT ANY WARRANTY; without even the implied warranty of
 *    MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the
 *    GNU General Public License for more details.
 *
 *    You should have received a copy of the GNU General Public License
 *    along with Qt-DAB; if not, write to the Free Software
 *    Foundation, Inc., 59 Temple Place, Suite 330, Boston, MA  02111-1307  USA
 *
 *      Main program
 */
#include "setting_helper.h"
#include "dabradio.h"
#include "dab_database.h"
#include "app_paths.h"
#include "git_hash.h"
#include "qt_compat.h"
#include "tooltip_translation.h"
#include <QApplication>
#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QImageReader>
#include <QMessageBox>
#include <QPalette>
#include <QProcess>
#include <QSettings>
#include <QSslSocket>
#include <QString>
#include <QStyle>
#include <QStyleFactory>
#include <fftw3.h>
#ifdef _WIN32
  #include <windows.h>
#endif

// The "windows11" style (default on Windows 11 since Qt 6.7) uses larger item margins for painting than it reserves in
// the item size hint, so ResizeToContents columns of the table views are too narrow and their text gets elided.
// Use the "windowsvista" style (default on Windows 10) instead. It exists only on Windows, on other platforms the
// default style is kept. A style given by the user via "-style" or QT_STYLE_OVERRIDE has priority.
static bool is_style_overridden_by_user(const i32 iArgc, char** const ipArgv)
{
  if (!qEnvironmentVariableIsEmpty("QT_STYLE_OVERRIDE"))
  {
    return true;
  }

  for (i32 argIdx = 1; argIdx < iArgc; ++argIdx)
  {
    const QByteArray arg(ipArgv[argIdx]);
    if (arg == "-style" || arg == "--style" || arg.startsWith("-style=") || arg.startsWith("--style="))
    {
      return true;
    }
  }
  return false;
}

static void set_preferred_style()
{
  const QString preferredStyle = QSL("windowsvista");

  if (!QStyleFactory::keys().contains(preferredStyle, Qt::CaseInsensitive))
  {
#ifdef _WIN32
    // on Windows the style should exist, it is missing e.g. if the style plugin was not deployed
    qWarning() << "Style" << preferredStyle << "not available, keeping style" << QApplication::style()->name();
#endif
    return; // not available on this platform (e.g. Linux), keep the default style
  }

  if (QApplication::setStyle(preferredStyle) == nullptr)
  {
    qWarning() << "Could not set style" << preferredStyle;
  }
}

// Log the style and Qt runtime information, as the style sheet rendering depends on the active base style and Qt version
// (e.g. to analyze user reports with missing or wrong drawn widgets).
static void log_style_info(const bool iStyleOverriddenByUser)
{
  qInfo() << "Qt runtime version:" << qVersion() << "(built with" << QT_VERSION_STR ")";
  qInfo().nospace() << "Active style: " << QApplication::style()->name() << (iStyleOverriddenByUser ? " (given by user)" : "")
                    << ", available styles: " << QStyleFactory::keys();
  // the font is given by the platform theme (if available) and influences the minimum window width
  qInfo().nospace() << "Application font: " << QApplication::font().family() << ", " << QApplication::font().pointSizeF() << " pt";

  if (const QByteArray styleOverride = qgetenv("QT_STYLE_OVERRIDE");
      !styleOverride.isEmpty())
  {
    qInfo() << "QT_STYLE_OVERRIDE is set to" << styleOverride;
  }

  // the check boxes are drawn with SVG images, this needs the Qt SVG plugin
  for (const QString& fileName : { QSL(":/res/icons/cb_on.svg"), QSL(":/res/icons/cb_off.svg") })
  {
    QImageReader reader(fileName);
    if (reader.read().isNull())
    {
      qWarning() << "Could not load image" << fileName << ":" << reader.errorString();
    }
  }
}

// FFTW wisdom stores the results of the FFTW_MEASURE planning, so the (slow) measuring has to be done only once.
// The string/callback API is used instead of the FILE* or filename variants to avoid C runtime mismatches with the
// FFTW DLL on Windows and to handle non-ASCII paths via QFile. FFTW rejects wisdom of a different version/build itself.
static void import_fftw_wisdom(const QString& iFileName)
{
  QFile file(iFileName);
  if (!file.open(QFile::ReadOnly | QFile::Text))
  {
    qInfo() << "No FFTW wisdom file found, FFT planning will take a while:" << iFileName;
    return;
  }
  const QByteArray wisdom = file.readAll();
  if (fftwf_import_wisdom_from_string(wisdom.constData()) == 0)
  {
    qWarning() << "Could not import FFTW wisdom file, it will be rewritten:" << iFileName;
  }
}

static void export_fftw_wisdom(const QString& iFileName)
{
  QByteArray wisdom;
  fftwf_export_wisdom([](char c, void* ipData) { static_cast<QByteArray*>(ipData)->append(c); }, &wisdom);

  // the cache folder could have been deleted in the meantime (or not yet exist)
  QDir().mkpath(QFileInfo(iFileName).absolutePath());

  QFile file(iFileName);
  if (!file.open(QFile::WriteOnly | QFile::Truncate | QFile::Text) || file.write(wisdom) != wisdom.size())
  {
    qWarning() << "Could not write FFTW wisdom file:" << iFileName;
  }
}

i32 main(i32 argc, char** argv)
{
  // Enable ANSI escape codes for Windows console
#ifdef _WIN32
  HANDLE hOut = GetStdHandle(STD_OUTPUT_HANDLE);
  DWORD dwMode = 0;
  GetConsoleMode(hOut, &dwMode);
  SetConsoleMode(hOut, dwMode | ENABLE_VIRTUAL_TERMINAL_PROCESSING);
#endif

  qRegisterMetaType<QVector<i32>>("QVector<i32>");  // windows needs that...
  qRegisterMetaType<OfdmDecoder::SLcdData>("OfdmDecoder::SLcdData");

  const QString configPath = QDir::homePath() + QSL("/.config/" APP_NAME "/");
  if (!QDir().mkpath(configPath))
  {
    qFatal("Could not create directory: %s", qUtf8Printable(configPath)); // the stream form qFatal() << ... needs Qt 6.5
    return -1;
  }

  const QString initFileName02 = QDir::toNativeSeparators(configPath +  QSL("settings02.ini"));
  const QString initFileName03 = QDir::toNativeSeparators(configPath +  QSL("settings03.ini"));
  const QString dbFileName = QDir::toNativeSeparators(configPath + QSL("dabstar07.db"));
  // the FFTW wisdom can be generated anew at any time, so it is stored in the cache folder (if known)
  const QString cacheDir = get_app_cache_dir();
  const QString fftwWisdomFileName = QDir::toNativeSeparators(QDir(cacheDir.isEmpty() ? configPath : cacheDir).filePath(QSL("fftwf_wisdom.txt")));

  // former versions stored the FFTW wisdom in the config folder, remove this file (it is generated anew in the cache folder)
  if (!cacheDir.isEmpty())
  {
    const QString oldFftwWisdomFileName = configPath + QSL("fftwf_wisdom.txt");
    if (QFile::exists(oldFftwWisdomFileName) && !QFile::remove(oldFftwWisdomFileName))
    {
      qWarning() << "Could not delete former FFTW wisdom file:" << oldFftwWisdomFileName;
    }
  }

  // Default values
  i32 dataPort = 8888;

  QCoreApplication::setApplicationName(PRJ_NAME);
  QCoreApplication::setApplicationVersion(QSL(PRJ_VERS " Git: " GITHASH));

#if defined(HAVE_SOAPY) && defined(_WIN32)
   qputenv("SOAPY_SDR_PLUGIN_PATH", ".");
#endif

  // must be checked before getopt() permutes argv and QApplication removes the Qt options from it
  const bool isStyleOverriddenByUser = is_style_overridden_by_user(argc, argv);

  i32 opt;
  while ((opt = getopt(argc, argv, "P:")) != -1)
  {
    switch (opt)
    {
    case 'P': dataPort = atoi(optarg);
      break;
    default: ;
    }
  }

  const auto dabSettings03(std::make_unique<QSettings>(initFileName03, QSettings::IniFormat));
  Settings::Storage::instance(dabSettings03.get()); // create instance of settingstorage

  QApplication a(argc, argv);

  if (!isStyleOverriddenByUser)
  {
    set_preferred_style(); // before setting the stylesheet and the palette, as setStyle() resets the palette
  }

  if (qgetenv("QT_MESSAGE_PATTERN").isNull())
  {
    // qSetMessagePattern("[%{time yyyy-MM-dd hh:mm:ss.zzz}] %{message}");
    // qSetMessagePattern("[%{time hh:mm:ss.zzz}] [%{type}] [%{function}]: %{message}");
#ifdef NDEBUG
    qSetMessagePattern("\033[94m[%{time hh:mm:ss.zzz}] \033[0m" // Blue prefix
#else
    qSetMessagePattern("\033[94m[%{time hh:mm:ss.zzz}] [%{type}] [%{function}] \033[0m" // Blue prefix
#endif
      "%{if-debug}\033[97m%{endif}"       // White for debug
      "%{if-info}\033[96m%{endif}"        // Cyan for info
      "%{if-warning}\033[93m%{endif}"     // Yellow for warning
      "%{if-critical}\033[91m%{endif}"    // Red for critical
      "%{if-fatal}\033[91;1m%{endif}"     // Bright red for fatal
      "%{message}\033[0m");               // Reset color at end

    // qDebug() << "This is a debug message";
    // qInfo() << "This is an info message";
    // qWarning() << "This is a warning message";
    // qCritical() << "This is a critical message";
    // qFatal() << "This is a fatal message";
  }

  log_style_info(isStyleOverriddenByUser); // after setting the message pattern and before setting the stylesheet (it wraps the style)

  // Some map tile servers (e.g. Sentinel-2 of EOX) accept only TLS 1.3, which the Schannel backend (Qt default on Windows)
  // does not support on Windows 10. So prefer OpenSSL if its backend plugin and libraries are available.
  if (QSslSocket::availableBackends().contains(QSL("openssl")))
  {
    QSslSocket::setActiveBackend(QSL("openssl"));
  }
  qInfo() << "TLS backend:" << QSslSocket::activeBackend() << "available:" << QSslSocket::availableBackends();

  TooltipTranslation::install(Settings::Config::cmbToolTipLanguage.read().toString()); // before any widget is created

  // read stylesheet from resource file
  if (QFile file(":res/globstyle.qss");
      file.open(QFile::ReadOnly | QFile::Text))
  {
    a.setStyleSheet(file.readAll());
    file.close();
  }
  else
  {
    qFatal("Could not open stylesheet resource");
  }

  // Rich text (e.g. the markdown of the update dialog) takes its link color from the application
  // palette and writes it directly into the character formats. A style sheet cannot override that
  // afterwards, so set the app's accent blue here to keep links readable on the dark background.
  {
    QPalette pal = QApplication::palette();
    pal.setColor(QPalette::Link, QColor("#2f9fff"));
    pal.setColor(QPalette::LinkVisited, QColor("#2f9fff"));
    QApplication::setPalette(pal);
  }

  QApplication::setWindowIcon(QIcon(QSL(":res/logo/dabstar.png")));

  // we changed the setting file name, so inform the user who already used DABstar in a former version
  if (!QFile::exists(initFileName03) && QFile::exists(initFileName02)) // no new file yet but had already the former file?
  {
    QMessageBox::warning(nullptr, QSL("Warning"), QSL("The setting configurations have changed. "
                         "Therefore, some settings need to be re-entered, "
                         "such as the map coordinates."));
  }

  import_fftw_wisdom(fftwWisdomFileName); // must happen before any FFTW plan is created

  DabDatabase dabDatabase(dbFileName); // must live longer than radioInterface

  switch (dabDatabase.open_db())
  {
  case DabDatabase::EOpenResult::Ok:
    break;
  case DabDatabase::EOpenResult::NewerSchemaVersion:
    QMessageBox::critical(nullptr, QSL("Error"), QSL("The database\n%1\nwas created by a newer version of %2 and cannot be used with this version.\n\n"
                                                     "Please use the newer version or delete the database (the ensemble list, the service list "
                                                     "and the favorites will be lost).").arg(dbFileName, QSL(PRJ_NAME)));
    return 1;
  case DabDatabase::EOpenResult::Failed:
    QMessageBox::critical(nullptr, QSL("Error"), QSL("The database\n%1\ncould not be opened:\n%2\n\n"
                                                     "Is %3 already running?").arg(dbFileName, dabDatabase.get_last_error(), QSL(PRJ_NAME)));
    return 1;
  }

  auto radioInterface(std::make_unique<DabRadio>(dabSettings03.get(), dabDatabase, dataPort, nullptr));
  radioInterface->show();

  const i32 exitCode = QApplication::exec();
  const SSetToDefaultsOptions setToDefaultsOptions = radioInterface->get_set_to_defaults_options();

  radioInterface.reset(); // all components have written their last settings after that

  if (exitCode == DabRadio::cExitCodeSetToDefaults)
  {
    const std::vector<QString> homeLocationKeys = { Settings::Config::varLatitude.get_key(), Settings::Config::varLongitude.get_key() };
    const std::vector<QString> windowGeometryKeys = Settings::get_window_geometry_keys();
    const std::vector<QString> userPresetKeys = Settings::get_group_keys(Settings::cAudioEffectsUserPresetsGroup);

    if (setToDefaultsOptions.resetSettings)
    {
      // keep the (calibrated) peak level delay and, if not selected for reset, the home coordinates, the audio effects user presets and the window geometries,
      // the TII database is a separate file and is not touched
      std::vector<QString> keepKeys = { Settings::Config::sbPeakLevelDelay.get_key() };
      if (!setToDefaultsOptions.resetHomeLocation)
      {
        keepKeys.insert(keepKeys.end(), homeLocationKeys.begin(), homeLocationKeys.end());
      }
      if (!setToDefaultsOptions.resetAudioEffectsUserPresets)
      {
        keepKeys.insert(keepKeys.end(), userPresetKeys.begin(), userPresetKeys.end());
      }
      if (!setToDefaultsOptions.resetWindowGeometry)
      {
        keepKeys.insert(keepKeys.end(), windowGeometryKeys.begin(), windowGeometryKeys.end());
      }
      Settings::reset_to_defaults(keepKeys);
    }
    else
    {
      if (setToDefaultsOptions.resetHomeLocation)
      {
        Settings::remove_keys(homeLocationKeys);
      }
      if (setToDefaultsOptions.resetAudioEffectsUserPresets)
      {
        Settings::remove_keys(userPresetKeys);
      }
      if (setToDefaultsOptions.resetWindowGeometry)
      {
        Settings::remove_keys(windowGeometryKeys);
      }
    }

    if (setToDefaultsOptions.deleteFftwWisdom)
    {
      // the FFTW wisdom is not exported but deleted, so it is generated anew
      if (QFile::exists(fftwWisdomFileName) && !QFile::remove(fftwWisdomFileName))
      {
        qWarning() << "Could not delete FFTW wisdom file:" << fftwWisdomFileName;
      }
    }
    else
    {
      export_fftw_wisdom(fftwWisdomFileName);
    }

    // all users of the database are gone with radioInterface, so the file can be deleted, it is created anew with the restart
    if (setToDefaultsOptions.deleteDatabase && !dabDatabase.delete_db_file())
    {
      qWarning() << "Could not delete the database:" << dabDatabase.get_last_error();
    }

    // all cache users (logos, EPG, map tiles) are gone with radioInterface, the folders are created anew when needed
    if (setToDefaultsOptions.deleteCache)
    {
      if (!cacheDir.isEmpty() && QDir(cacheDir).exists() && !QDir(cacheDir).removeRecursively())
      {
        qWarning() << "Could not (completely) delete the cache folder:" << cacheDir;
      }
    }

    qInfo() << "Selected settings are set to their defaults, restarting" << PRJ_NAME;

    // within an AppImage the application file path points to a temporary mount point, so restart the AppImage itself
    const QString appImagePath = qEnvironmentVariable("APPIMAGE");
    const QString program = appImagePath.isEmpty() ? QCoreApplication::applicationFilePath() : appImagePath;
    if (!QProcess::startDetached(program, QCoreApplication::arguments().mid(1)))
    {
      qWarning() << "Could not restart" << program;
    }
  }
  else
  {
    export_fftw_wisdom(fftwWisdomFileName);
  }

  fflush(stdout);
  fflush(stderr);
  qDebug("It is done\n");
  return 0;
}
