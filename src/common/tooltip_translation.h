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
#pragma once

#include <QLocale>
#include <QString>

// Only the tooltips are translated, as longer words in the other GUI texts could break the layout.
// The translation files contain therefore only tooltip texts, all other texts stay in English.
namespace TooltipTranslation
{
// entries of the language combobox in the configuration (its text is stored in the settings)
constexpr char cLanguageSystem[]  = "System";
constexpr char cLanguageEnglish[] = "English";
constexpr char cLanguageGerman[]  = "Deutsch";

// returns the language to use, an empty or unknown setting is handled like "System"
[[nodiscard]] QLocale::Language get_language(const QString& iSetting, QLocale::Language iSystemLanguage);

// installs the translation for the given setting, must be called after creating QApplication and before creating any widget
void install(const QString& iSetting);
}
