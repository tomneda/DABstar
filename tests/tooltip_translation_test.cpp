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

#include <QDirIterator>
#include <QFile>
#include <QMap>
#include <QRegularExpression>
#include <QSet>
#include <QString>
#include <QXmlStreamReader>
#include <cstdio>

namespace
{
bool check(const char* const iName, const bool iCondition)
{
  if (iCondition)
  {
    return true;
  }
  std::fprintf(stderr, "%s failed\n", iName);
  return false;
}

bool check_text(const char* const iName, const QString& iText, const bool iCondition)
{
  if (iCondition)
  {
    return true;
  }
  std::fprintf(stderr, "%s failed: %s\n", iName, qPrintable(iText));
  return false;
}

// returns the sorted matches, as the sequence can differ in the translation
QStringList find_sorted(const QString& iText, const QString& iPattern)
{
  QStringList list;
  auto it = QRegularExpression(iPattern).globalMatch(iText);
  while (it.hasNext())
  {
    list << it.next().captured();
  }
  list.sort();
  return list;
}

// collects all translatable texts of the .ui files which are not used as tooltip, per context (= class name)
QMap<QString, QSet<QString>> read_non_tooltip_ui_texts()
{
  QMap<QString, QSet<QString>> texts;
  QDirIterator it(QStringLiteral(DABSTAR_SOURCE_DIR "/src"), { QStringLiteral("*.ui") }, QDir::Files, QDirIterator::Subdirectories);

  while (it.hasNext())
  {
    QFile file(it.next());
    if (!file.open(QFile::ReadOnly))
    {
      continue;
    }
    QXmlStreamReader xml(&file);
    QString context;
    QString property;

    while (!xml.atEnd())
    {
      if (xml.readNext() != QXmlStreamReader::StartElement)
      {
        continue;
      }
      if (xml.name() == QStringLiteral("class") && context.isEmpty())
      {
        context = xml.readElementText();
      }
      else if (xml.name() == QStringLiteral("property") || xml.name() == QStringLiteral("attribute"))
      {
        property = xml.attributes().value(QStringLiteral("name")).toString();
      }
      else if (xml.name() == QStringLiteral("string") && property != QStringLiteral("toolTip"))
      {
        texts[context].insert(xml.readElementText());
      }
    }
  }
  return texts;
}

bool check_language_selection()
{
  using TooltipTranslation::get_language;
  bool ok = true;
  ok &= check("System, German", get_language(QStringLiteral("System"), QLocale::German) == QLocale::German);
  ok &= check("System, English", get_language(QStringLiteral("System"), QLocale::English) == QLocale::English);
  ok &= check("System, not translated language", get_language(QStringLiteral("System"), QLocale::French) == QLocale::English);
  ok &= check("English on German system", get_language(QStringLiteral("English"), QLocale::German) == QLocale::English);
  ok &= check("Deutsch on English system", get_language(QStringLiteral("Deutsch"), QLocale::English) == QLocale::German);
  ok &= check("no setting yet", get_language(QString(), QLocale::German) == QLocale::German);
  ok &= check("unknown setting", get_language(QStringLiteral("Klingon"), QLocale::English) == QLocale::English);
  return ok;
}

bool check_translation_file(const QString& iFileName)
{
  QFile file(iFileName);
  if (!check("open translation file", file.open(QFile::ReadOnly)))
  {
    return false;
  }

  const QMap<QString, QSet<QString>> nonTooltipTexts = read_non_tooltip_ui_texts();
  bool ok = check("found .ui files", !nonTooltipTexts.isEmpty());
  qsizetype numTexts = 0;
  QXmlStreamReader xml(&file);
  QString context;
  QString source;

  while (!xml.atEnd())
  {
    if (xml.readNext() != QXmlStreamReader::StartElement)
    {
      continue;
    }
    if (xml.name() == QStringLiteral("name"))
    {
      context = xml.readElementText();
    }
    else if (xml.name() == QStringLiteral("source"))
    {
      source = xml.readElementText();
    }
    else if (xml.name() == QStringLiteral("translation"))
    {
      const bool isFinished = !xml.attributes().hasAttribute(QStringLiteral("type"));
      const QString translation = xml.readElementText();
      ++numTexts;
      ok &= check_text("translation available", source, isFinished && !translation.isEmpty());
      ok &= check_text("same HTML tags", source, find_sorted(source, QStringLiteral("<[^>]*>")) == find_sorted(translation, QStringLiteral("<[^>]*>")));
      ok &= check_text("same placeholders", source, find_sorted(source, QStringLiteral("%\\d")) == find_sorted(translation, QStringLiteral("%\\d")));
      ok &= check_text("only tooltips are translated", source, !nonTooltipTexts.value(context).contains(source));
    }
  }
  ok &= check("valid XML", !xml.hasError());
  ok &= check("found translations", numTexts > 0);
  return ok;
}
}

int main()
{
  bool ok = check_language_selection();
  ok &= check_translation_file(QStringLiteral(DABSTAR_SOURCE_DIR "/res/i18n/dabstar_tooltips_de.ts"));
  return ok ? 0 : 1;
}
