#include "setting_helper.h"

#include <QApplication>
#include <QCheckBox>
#include <QFile>
#include <QImage>
#include <QImageReader>
#include <QRadioButton>
#include <QTemporaryDir>
#include <cstdio>

namespace
{
bool check(const QString& iName, const bool iCondition)
{
  if (!iCondition)
  {
    std::fprintf(stderr, "FAILED: %s\n", qUtf8Printable(iName));
  }
  return iCondition;
}

// the indicator is visible if there are enough pixels brighter than the dark window background
bool is_indicator_visible(QAbstractButton& ioButton)
{
  ioButton.resize(40, 24);
  const QImage image = ioButton.grab().toImage();
  i32 brightPixels = 0;

  for (i32 y = 0; y < image.height(); ++y)
  {
    for (i32 x = 0; x < image.width(); ++x)
    {
      if (image.pixelColor(x, y).lightness() > 90)
      {
        ++brightPixels;
      }
    }
  }
  return brightPixels > 20;
}

bool check_state_from_setting(const i32 iStoredValue, const Qt::CheckState iExpectedState)
{
  Settings::Storage::instance().setValue(Settings::Config::cbCloseDirect.get_key(), iStoredValue);
  QCheckBox checkBox;
  Settings::Config::cbCloseDirect.register_widget_and_update_ui_from_setting(&checkBox, 2);
  return check(QString("state from stored value %1").arg(iStoredValue), checkBox.checkState() == iExpectedState);
}

bool check_indicators(const QString& iName, const bool iWithUnchecked)
{
  bool ok = true;
  for (const bool enabled : { true, false })
  {
    for (const Qt::CheckState state : { Qt::Unchecked, Qt::PartiallyChecked, Qt::Checked })
    {
      if (state == Qt::Unchecked && !iWithUnchecked)
      {
        continue;
      }
      QCheckBox checkBox;
      checkBox.setCheckState(state);
      checkBox.setEnabled(enabled);
      ok &= check(QString("%1: check box visible, state %2, enabled %3").arg(iName).arg((i32)state).arg(enabled), is_indicator_visible(checkBox));
    }

    QRadioButton radioButton;
    radioButton.setChecked(true);
    radioButton.setEnabled(enabled);
    ok &= check(QString("%1: checked radio button visible, enabled %2").arg(iName).arg(enabled), is_indicator_visible(radioButton));
  }
  return ok;
}
} // namespace

int main(int argc, char** argv)
{
  QApplication app(argc, argv);

  const QTemporaryDir tempDir;
  if (!tempDir.isValid())
  {
    std::fprintf(stderr, "checkbox_state_test FAILED: no temporary directory\n");
    return 1;
  }

  QSettings settings(tempDir.filePath("settings.ini"), QSettings::IniFormat);
  Settings::Storage::instance(&settings);

  bool ok = true;
  ok &= check_state_from_setting(0, Qt::Unchecked);
  ok &= check_state_from_setting(1, Qt::Checked); // would be Qt::PartiallyChecked
  ok &= check_state_from_setting(2, Qt::Checked);

  QFile file(":res/globstyle.qss");
  if (!file.open(QFile::ReadOnly | QFile::Text))
  {
    std::fprintf(stderr, "checkbox_state_test FAILED: no style sheet\n");
    return 1;
  }
  QString styleSheet = file.readAll();

  // without the SVG plugin only the fallback for the checked state can be tested
  const bool hasSvg = QImageReader::supportedImageFormats().contains("svg");
  app.setStyleSheet(styleSheet);
  ok &= check_indicators("with images", hasSvg);

  app.setStyleSheet(styleSheet.replace("_on", "_missing"));
  ok &= check_indicators("missing images", false);

  if (!ok)
  {
    return 1;
  }
  std::printf("checkbox_state_test PASSED%s\n", hasSvg ? "" : " (without SVG images)");
  return 0;
}
