/*
 * Copyright (c) 2026 by Thomas Neder (https://github.com/tomneda)
 *
 * DABstar is free software; you can redistribute it and/or modify it under
 * the terms of the GNU General Public License as published by the Free Software
 * Foundation; either version 2 of the License, or (at your option) any later version.
 *
 * DABstar is distributed in the hope that it will be useful, but WITHOUT ANY WARRANTY;
 * without even the implied warranty of MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.
 * See the GNU General Public License for more details.
 *
 * You should have received a copy of the GNU General Public License along with DABstar.
 * If not, write to the Free Software Foundation, Inc. 59 Temple Place, Suite 330, Boston, MA 02111-1307 USA
 */
#include "tooltip_translation.h"
#include "qt_compat.h"
#include <QCoreApplication>
#include <QDebug>
#include <QTranslator>

namespace TooltipTranslation
{
QLocale::Language get_language(const QString& iSetting, const QLocale::Language iSystemLanguage)
{
  if (iSetting == cLanguageEnglish)
  {
    return QLocale::English;
  }
  if (iSetting == cLanguageGerman)
  {
    return QLocale::German;
  }
  return (iSystemLanguage == QLocale::German ? QLocale::German : QLocale::English);
}

void install(const QString& iSetting)
{
  // the UI language can differ from the language of the number and date formats
  const QStringList uiLanguages = QLocale::system().uiLanguages();
  const QLocale::Language systemLanguage = (uiLanguages.isEmpty() ? QLocale::system() : QLocale(uiLanguages.first())).language();

  if (get_language(iSetting, systemLanguage) != QLocale::German)
  {
    return; // the source texts are in English
  }

  auto* const pTranslator = new QTranslator(QCoreApplication::instance());

  if (!pTranslator->load(QSL(":/i18n/dabstar_tooltips_de.qm")))
  {
    qWarning() << "German tooltips are not available in this build, using English";
    delete pTranslator;
    return;
  }
  QCoreApplication::installTranslator(pTranslator);
}
}
