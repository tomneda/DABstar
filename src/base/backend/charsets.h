/*
 * This file is adapted by Thomas Neder (https://github.com/tomneda)
 *
 * This project was originally forked from the project Qt-DAB by Jan van Katwijk. See https://github.com/JvanKatwijk/qt-dab.
 * Due to massive changes it got the new name DABstar. See: https://github.com/tomneda/DABstar
 *
 * The original copyright information is preserved below and is acknowledged.
 */

/*
 *    Copyright (C) 2013
 *    Jan van Katwijk (J.vanKatwijk@gmail.com)
 *    Lazy Chair Computing
 *
 *    This file is part of the SDR-J (JSDR).
 *    SDR-J is free software; you can redistribute it and/or modify
 *    it under the terms of the GNU General Public License as published by
 *    the Free Software Foundation; either version 2 of the License, or
 *    (at your option) any later version.
 *
 *    SDR-J is distributed in the hope that it will be useful,
 *    but WITHOUT ANY WARRANTY; without even the implied warranty of
 *    MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the
 *    GNU General Public License for more details.
 *
 *    You should have received a copy of the GNU General Public License
 *    along with SDR-J; if not, write to the Free Software
 *    Foundation, Inc., 59 Temple Place, Suite 330, Boston, MA  02111-1307  USA
 *
 *	This charset handling was kindly added by Przemyslaw Wegrzyn	
 *	all rights acknowledged
 */
#pragma once

#include "glob_data_types.h"
#include <QString>
#include <QByteArray>

/*
 * Codes assigned to character sets, as defined
 * in ETSI TS 101 756 v1.6.1, section 5.2.
 */
enum class ECharacterSet
{
  Invalid     =   -1,
  EbuLatin    = 0x00, // Complete EBU Latin based repertoire - see annex C
  UnicodeUcs2 = 0x06,
  UnicodeUtf8 = 0x0F
};

inline bool is_charset_valid(ECharacterSet iCharset)
{
  return (iCharset == ECharacterSet::EbuLatin ||
          iCharset == ECharacterSet::UnicodeUcs2 ||
          iCharset == ECharacterSet::UnicodeUtf8);
}

/**
 * Converts the character string to QString, using a given character set.
 *
 * @param ipBuffer  buffer to convert, must be null-terminated if no size is given
 * @param iCharset  character set used in buffer
 * @param size      size of the buffer in bytes, it is mandatory for UnicodeUcs2 as this contains null bytes within the text
 * @return converted QString
 */
QString to_QString_using_charset(const QByteArray& iByteArray, ECharacterSet iCharset);
QString to_QString_using_charset(const char* ipBuffer, ECharacterSet iCharset, i32 size = -1);

