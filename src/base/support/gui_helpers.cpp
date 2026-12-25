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
#include "gui_helpers.h"
#include "glob_data_types.h"
#include "qt_compat.h"
#include <sstream>
#include <cassert>
#include <algorithm>
#include <QFileInfo>
#include <QDir>
#include <QUrl>
#include <QProcess>
#include <QDesktopServices>
#include <QPainter>
#include <QFontMetrics>
#include <QRegularExpression>
// #include <QDebug>

namespace {

void _calc_adjusted_bg_colors(QColor& oBgBaseColor1, QColor& oBgBaseColor2, const QColor& iBgBaseColor, const f32 iRefLuminance)
{
  constexpr f32 cGradientFactor = 0.69f;

  static_assert(cGradientFactor >= 0.0f && cGradientFactor <= 1.0f, "Gradient factor must be between 0 and 1");

  f32 r1 = iBgBaseColor.red();
  f32 g1 = iBgBaseColor.green();
  f32 b1 = iBgBaseColor.blue();
  // const f32 luminance = (r1 * 0.299f + g1 * 0.587f + b1 * 0.114f) / 255.0f; // BT.601
  const f32 luminance = (r1 * 0.2126f + g1 * 0.7152f + b1 * 0.0722f) / 255.0f; // BT.709
  const f32 corrFac = iRefLuminance / luminance;

  // qDebug() << "luminance=" << luminance << corrFac;

  if (corrFac > 1) // only allow to bright up, keep already bright colors               
  {
    r1 = r1 * corrFac;
    g1 = g1 * corrFac;
    b1 = b1 * corrFac;

    // is any value > 255?
    f32 corrClip = 1.0f;
    corrClip = std::min(255.0f / (f32)r1, corrClip);
    corrClip = std::min(255.0f / (f32)g1, corrClip);
    corrClip = std::min(255.0f / (f32)b1, corrClip);

    if (corrClip < 1.0f)
    {
      r1 = r1 * corrClip;
      g1 = g1 * corrClip;
      b1 = b1 * corrClip;
      // qDebug() << "Clamped color components" << r1 << g1 << b1 << corrClip;
    }
  }
  oBgBaseColor1 = QColor((int)r1, (int)g1, (int)b1);

  const i32 r2 = (i32)(r1 * cGradientFactor);
  const i32 g2 = (i32)(g1 * cGradientFactor);
  const i32 b2 = (i32)(b1 * cGradientFactor);
  oBgBaseColor2 = QColor(r2, g2, b2);
}

void _calc_disabled_bg_colors(QColor& oBgDisabled1, QColor& oBgDisabled2)
{
  // Disabled: a uniform neutral gray (around the disabled color in globstyle.qss) for all colored buttons,
  // so the inactive state is clearly visible. The gradient keeps the 3D look of the enabled buttons.
  oBgDisabled1 = QColor(0x48, 0x4c, 0x54);
  oBgDisabled2 = QColor(0x32, 0x36, 0x3c);
}

std::string _get_disabled_gradient()
{
  QColor bgDisabled1, bgDisabled2;
  _calc_disabled_bg_colors(bgDisabled1, bgDisabled2);
  return "qlineargradient(x1:1, y1:0, x2:1, y2:1, stop:0 " + bgDisabled1.name().toStdString() + ", stop:1 " + bgDisabled2.name().toStdString() + ")";
}

QString _build_bg_style_sheet(const std::string& iBgGradient, const QColor& iFgBaseColor)
{
  std::stringstream ts; // QTextStream did not work well here?!
  ts << "QWidget { background-color: " << iBgGradient << "; color: " << iFgBaseColor.name().toStdString() << "; } "
     << "QWidget:disabled { background-color: " << _get_disabled_gradient() << "; color: #787878; } "
     << "QToolTip { color: black; background-color: #ffffdc; border: 1px solid black; }"; // add original tooltip color again (works unfortunately only here, not global)
  // qDebug() <<  "*** Style sheet:" << ts.str().c_str();

  return { ts.str().c_str() };
}
}

QString get_bg_style_sheet(const QColor& iBgBaseColor, const QColor& iFgBaseColor /*= "black"*/, const f32 iRefLuminance /*= 0.60f*/)
{
  QColor bgBaseColor1, bgBaseColor2;
  _calc_adjusted_bg_colors(bgBaseColor1, bgBaseColor2, iBgBaseColor, iRefLuminance);

  const std::string grad = "qlineargradient(x1:1, y1:0, x2:1, y2:1, stop:0 " + bgBaseColor1.name().toStdString() + ", stop:1 " + bgBaseColor2.name().toStdString() + ")";

  return _build_bg_style_sheet(grad, iFgBaseColor);
}

QString get_progress_bg_style_sheet(const QColor& iBgBaseColor, const f32 iProgress, const QColor& iFgBaseColor /*= Qt::white*/, const f32 iRefLuminance /*= 0.55f*/)
{
  QColor bgBaseColor1, bgBaseColor2;
  _calc_adjusted_bg_colors(bgBaseColor1, bgBaseColor2, iBgBaseColor, iRefLuminance);

  // horizontal gradient with a hard edge at the progress position: the done part uses the bright, the remaining part the dark color
  constexpr f32 cEdgeWidth = 0.001f;
  const f32 edge1 = std::clamp(iProgress, 0.0f, 1.0f - cEdgeWidth);
  const f32 edge2 = edge1 + cEdgeWidth;
  const std::string colDone = bgBaseColor1.name().toStdString();
  const std::string colRest = bgBaseColor2.name().toStdString();

  std::stringstream gs;
  gs << "qlineargradient(x1:0, y1:0, x2:1, y2:0, stop:0 " << colDone << ", stop:" << edge1 << " " << colDone
     << ", stop:" << edge2 << " " << colRest << ", stop:1 " << colRest << ")";

  return _build_bg_style_sheet(gs.str(), iFgBaseColor);
}

QString get_active_dump_style_sheet()
{
  // used for the dump buttons while recording, same red as the mute button
  return get_bg_style_sheet(0xFF3C3C);
}

QString get_filter_chip_style_sheet()
{
  return QSL("QPushButton { background-color: #2a2e36; color: #a0a6b0; border: 1px solid #3a3f48; border-radius: 9px; padding: 1px 8px; min-height: 16px; }"
             "QPushButton:checked { background-color: #3d5f8a; color: white; border-color: #3d5f8a; }"
             "QPushButton:hover { border-color: #6c9bd2; }");
}

QString get_combo_style_sheet(const QColor& iBgBaseColor, const QColor& iFgBaseColor /*= Qt::white*/, f32 iRefLuminance /*= 0.60f*/)
{
  QColor bgBaseColor1, bgBaseColor2, bgDisabled1, bgDisabled2;

  _calc_adjusted_bg_colors(bgBaseColor1, bgBaseColor2, iBgBaseColor, iRefLuminance);
  _calc_disabled_bg_colors(bgDisabled1, bgDisabled2);

  // Selection highlight: brighten the base color slightly for the item view
  constexpr f32 cSelectionFactor = 1.3f;
  const i32 rs = std::min(255, (i32)(bgBaseColor1.red()   * cSelectionFactor));
  const i32 gs = std::min(255, (i32)(bgBaseColor1.green() * cSelectionFactor));
  const i32 bs = std::min(255, (i32)(bgBaseColor1.blue()  * cSelectionFactor));
  const QColor bgSelection(rs, gs, bs);

  const std::string grad    = "qlineargradient(x1:1, y1:0, x2:1, y2:1, stop:0 " + bgBaseColor1.name().toStdString() + ", stop:1 " + bgBaseColor2.name().toStdString() + ")";
  const std::string gradDis = "qlineargradient(x1:1, y1:0, x2:1, y2:1, stop:0 " + bgDisabled1.name().toStdString() + ", stop:1 " + bgDisabled2.name().toStdString() + ")";
  const std::string fg      = iFgBaseColor.name().toStdString();

  std::stringstream ts;
  ts << "QComboBox { background-color: " << grad << "; color: " << fg << "; border: 1px solid #555; border-radius: 3px; padding: 1px 4px; } "
     << "QComboBox:disabled { background-color: " << gradDis << "; color: #787878; } "
     << "QComboBox::drop-down { border: none; background: transparent; } "
     << "QComboBox QAbstractItemView { background-color: #2a2a2a; color: #e0e0e0; "
     <<   "selection-background-color: " << bgSelection.name().toStdString() << "; selection-color: " << fg << "; "
     <<   "border: 1px solid #555; } "
     << "QToolTip { color: black; background-color: #ffffdc; border: 1px solid black; }";

  return { ts.str().c_str() };
}

void open_folder_and_select_file(const QString& iFilePath, const QString& iFallbackDir)
{
  const QFileInfo fileInfo(iFilePath);
  const QString targetDir = fileInfo.exists() ? fileInfo.absolutePath() : iFallbackDir;

  if (!iFilePath.isEmpty() && fileInfo.exists())
  {
#if defined(Q_OS_WIN)
    const QString winPath = QDir::toNativeSeparators(fileInfo.absoluteFilePath());
    if (QProcess::startDetached("explorer.exe", QStringList() << ("/select," + winPath)))
    {
      return;
    }
#elif defined(Q_OS_MACOS)
    if (QProcess::startDetached("open", QStringList() << "-R" << fileInfo.absoluteFilePath()))
    {
      return;
    }
#elif defined(Q_OS_LINUX)
    const QString fileUrl = QUrl::fromLocalFile(fileInfo.absoluteFilePath()).toString();
    const QStringList args = {
      "--session",
      "--dest=org.freedesktop.FileManager1",
      "--type=method_call",
      "/org/freedesktop/FileManager1",
      "org.freedesktop.FileManager1.ShowItems",
      "array:string:" + fileUrl,
      "string:"
    };
    if (QProcess::execute("dbus-send", args) == 0)
    {
      return;
    }
#endif
  }

  // Fallback to opening directory
  if (QDir(targetDir).exists())
  {
    QDesktopServices::openUrl(QUrl::fromLocalFile(targetDir));
  }
}

namespace {

// Splits a service label into words, separated by any non-letter/non-digit character
QStringList _split_label_into_words(const QString& iServiceLabel)
{
  QStringList words;
  QString curWord;

  for (const QChar c : iServiceLabel)
  {
    if (c.isLetterOrNumber())
    {
      curWord += c;
    }
    else if (!curWord.isEmpty())
    {
      words.append(curWord);
      curWord.clear();
    }
  }

  if (!curWord.isEmpty())
  {
    words.append(curWord);
  }
  return words;
}

}

QString get_fm_frequencies_str(const std::vector<i32>& iFrequencies_kHz, const i32 iNumPerLine /*= 0*/)
{
  QString str;
  i32 count = 0;
  for (const i32 freq_kHz : iFrequencies_kHz)
  {
    if (count > 0)
    {
      str += (iNumPerLine > 0 && count % iNumPerLine == 0) ? QSL(" ·\n") : QSL(" · ");
    }
    str += QString::number(freq_kHz / 1000.0, 'f', 1);
    ++count;
  }
  return str.isEmpty() ? str : str + QSL(" MHz");
}

QString get_logo_initials(const QString& iServiceLabel)
{
  const QStringList words = _split_label_into_words(iServiceLabel);

  if (words.isEmpty())
  {
    return {};
  }

  const QString& firstWord = words.front();
  QString initials = firstWord.front().toUpper();

  if (words.size() >= 2)
  {
    initials += words.at(1).front().toUpper();
  }
  else // single word: append the first digit (if any) to distinguish e.g. "SWR1" and "SWR3"
  {
    for (i32 i = 1; i < firstWord.size(); ++i)
    {
      if (firstWord.at(i).isDigit())
      {
        initials += firstWord.at(i);
        break;
      }
    }
  }
  return initials;
}

QString get_logo_color_key(const QString& iServiceLabel)
{
  const QStringList words = _split_label_into_words(iServiceLabel);
  return (words.isEmpty() ? iServiceLabel : words.front().toLower());
}

void draw_logo_placeholder(QPainter& ioPainter, const QRect& iRect, const QString& iServiceLabel, const QFont& iFont, const f32 iCornerRadius)
{
  ioPainter.setPen(Qt::NoPen);
  ioPainter.setBrush(QColor::fromHsv((i32)(qHash(get_logo_color_key(iServiceLabel)) % 360), 110, 140));
  ioPainter.drawRoundedRect(iRect, iCornerRadius, iCornerRadius);

  const QString initials = get_logo_initials(iServiceLabel);
  QFont font = iFont;
  font.setBold(true);
  const i32 maxTextWidth = iRect.width() * 85 / 100;
  const i32 textWidth = QFontMetrics(font).horizontalAdvance(initials);

  if (textWidth > maxTextWidth && textWidth > 0)
  {
    const qreal pointSize = (font.pointSizeF() > 0 ? font.pointSizeF() : QFontInfo(font).pointSizeF());
    font.setPointSizeF(std::max<qreal>(1, pointSize * maxTextWidth / textWidth));
  }

  ioPainter.setFont(font);
  ioPainter.setPen(Qt::white);
  ioPainter.drawText(iRect, Qt::AlignCenter, initials);
}

QString find_first_link_word(const QString& iText)
{
  QString cleanText = iText;
  cleanText.remove(QChar('\0'));

  // Allow uppercase also in top-level-domain as some texts are overall in uppercase letters.
  // Allow also umlauts as part of the URL, maybe there are more special letters valid for an URL outside...
  static const QRegularExpression regexLink(R"([\w\-äöüÄÖÜ]{2,}\.[a-zA-Z]{2}[a-zA-Z0-9/\.]{0,}$)");
  static const QRegularExpression regexSpace(QSL("\\s+")); // match any whitespace

  const QStringList wordList = cleanText.split(regexSpace, Qt::SkipEmptyParts);

  for (const QString& word : wordList)
  {
    if (word.contains('@')) // e-mail addresses are no homepage
    {
      continue;
    }
    if (regexLink.match(word).hasMatch())
    {
      return word;
    }
  }
  return {};
}

QString make_link_target(const QString& iWord)
{
  if (iWord.indexOf('@', 1) > 0)
  {
    return QSL("mailto:") + iWord;
  }
  if (!iWord.startsWith(QSL("http")))
  {
    return QSL("https://") + iWord; // could be only http: but almost should by quite seldom nowadays
  }
  return iWord;
}
