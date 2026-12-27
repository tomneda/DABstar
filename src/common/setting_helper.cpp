/*
 * Copyright (c) 2024 by Thomas Neder (https://github.com/tomneda)
 *
 * This project was originally forked from the project Qt-DAB by Jan van Katwijk. See https://github.com/JvanKatwijk/qt-dab.
 * Due to massive changes it got the new name DABstar. See: https://github.com/tomneda/DABstar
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

#include "setting_helper.h"
#include "qt_compat.h"
#include <QWidget>
#include <QObject>
#include <QVariant>
#include <QCheckBox>
#include <QSpinBox>
#include <QDoubleSpinBox>
#include <QComboBox>
#include <QSlider>
#include <QTimer>
#include <QDateTime>
#include <QDebug>
#include <QLineEdit>
#include <algorithm>


namespace Settings
{

// here all the definitions of the ini file objects are done via macro filters
#define FILTER_DEFINITIONS
#include "setting_helper.cnf.h"
#undef FILTER_DEFINITIONS

Variant::Variant(const QString& cat, const QString& key)
  : mKey(cat + "/" + key)
{}

Variant::Variant(const QString& cat, const QString& key, const QVariant& iDefaultValue)
  : mKey(cat + "/" + key)
  , mDefaultValue(iDefaultValue)
{}

void Variant::define_default_value(const QVariant& iDefaultValue)
{
  assert(!mDefaultValue.isValid()); // is it really not initialized yet?
  mDefaultValue = iDefaultValue;
}

QVariant Variant::read() const
{
  assert(mDefaultValue.isValid()); // is it really initialized yet?
  return Storage::instance().value(mKey, mDefaultValue);
}

void Variant::write(const QVariant& iValue) const
{
  return Storage::instance().setValue(mKey, iValue);
}


Widget::Widget(const QString& cat, const QString& key)
  : mKey(cat + "/" + key)
{
}

Widget::~Widget()
{
  delete mpDeferTimer;
}

void Widget::register_widget_and_update_ui_from_setting(QWidget* const ipWidget, const QVariant& iDefaultValue)
{
  if (mpDeferTimer != nullptr && mpDeferTimer->isActive())
  {
    // a value of a former widget is still not written, do this before the setting is read for the new widget
    mpDeferTimer->stop();
    _write_pending_value();
  }

  mpWidget = ipWidget;
  mDefaultValue = iDefaultValue;
  _update_ui_state_from_setting();

  if (const auto* const pD = dynamic_cast<QCheckBox*>(mpWidget.data()); pD != nullptr)
  {
    connect(pD, &QCheckBox::stateChangedSubst, [this](i32 /*iState*/){ _update_ui_state_to_setting(); });
    return;
  }

  if (const auto* const pD = dynamic_cast<QComboBox*>(mpWidget.data()); pD != nullptr)
  {
    connect(pD, &QComboBox::currentIndexChanged, [this](i32){ _update_ui_state_to_setting_deferred(); });
    return;
  }

  if (const auto* const pD = dynamic_cast<QSpinBox*>(mpWidget.data()); pD != nullptr)
  {
    connect(pD, &QSpinBox::valueChanged, [this](i32 /*iValue*/){ _update_ui_state_to_setting_deferred(); });
    return;
  }

  if (const auto* const pD = dynamic_cast<QDoubleSpinBox*>(mpWidget.data()); pD != nullptr)
  {
    connect(pD, &QDoubleSpinBox::valueChanged, [this](f64 /*iValue*/){ _update_ui_state_to_setting_deferred(); });
    return;
  }

  if (const auto* const pD = dynamic_cast<QSlider*>(mpWidget.data()); pD != nullptr)
  {
    connect(pD, &QSlider::valueChanged, [this](i32 /*iValue*/){ _update_ui_state_to_setting_deferred(); });
    return;
  }

  if (const auto* const pD = dynamic_cast<QLineEdit*>(mpWidget.data()); pD != nullptr)
  {
    connect(pD, &QLineEdit::textChanged, [this](const QString& /*iValue*/){ _update_ui_state_to_setting_deferred(); });
    return;
  }

  qFatal("Pointer to mpWidget not handled (1)");
}

QVariant Widget::read() const
{
  return Storage::instance().value(mKey, mDefaultValue);
}

i32 Widget::get_combobox_index() const
{
  auto* const pD = dynamic_cast<QComboBox*>(mpWidget.data());
  assert(pD != nullptr); // only for comboboxes
  const QString var = read().toString();
  return pD->findText(var);
}

void Widget::_update_ui_state_from_setting()
{
  assert(mpWidget != nullptr); // only one-time registration necessary

  if (auto* const pD = dynamic_cast<QCheckBox*>(mpWidget.data()); pD != nullptr)
  {
    const i32 var = Storage::instance().value(mKey, mDefaultValue).toInt();
    if (var != Qt::Unchecked && var != Qt::Checked)
    {
      qWarning() << "Unexpected check box value" << var << "for setting" << mKey << ", treat it as checked";
    }
    pD->setCheckState(var != Qt::Unchecked ? Qt::Checked : Qt::Unchecked); // no check box is tristate, so never set Qt::PartiallyChecked
    return;
  }

  if (auto* const pD = dynamic_cast<QComboBox*>(mpWidget.data()); pD != nullptr)
  {
    const QString var = Storage::instance().value(mKey, mDefaultValue).toString();
    const i32 k = pD->findText(var);
    if (k >= 0)
    {
      pD->setCurrentIndex(k);
    }
    return;
  }

  if (auto* const pD = dynamic_cast<QSpinBox*>(mpWidget.data()); pD != nullptr)
  {
    const i32 var = Storage::instance().value(mKey, mDefaultValue).toInt();
    pD->setValue(var);
    return;
  }

  if (auto* const pD = dynamic_cast<QDoubleSpinBox*>(mpWidget.data()); pD != nullptr)
  {
    const f64 var = Storage::instance().value(mKey, mDefaultValue).toDouble();
    pD->setValue(var);
    return;
  }

  if (auto* const pD = dynamic_cast<QSlider*>(mpWidget.data()); pD != nullptr)
  {
    const i32 var = Storage::instance().value(mKey, mDefaultValue).toInt();
    pD->setValue(var);
    return;
  }

  if (auto* const pD = dynamic_cast<QLineEdit*>(mpWidget.data()); pD != nullptr)
  {
    const QString var = Storage::instance().value(mKey, mDefaultValue).toString();
    pD->setText(var);
    return;
  }

  qFatal("Pointer to mpWidget not handled (2)");
}

QVariant Widget::_get_ui_state() const
{
  assert(mpWidget != nullptr); // only one-time registration necessary

  if (auto* const pD = dynamic_cast<QCheckBox*>(mpWidget.data()); pD != nullptr)
  {
    return pD->checkState();
  }

  if (auto* const pD = dynamic_cast<QComboBox*>(mpWidget.data()); pD != nullptr)
  {
    return pD->currentText();
  }

  if (auto* const pD = dynamic_cast<QSpinBox*>(mpWidget.data()); pD != nullptr)
  {
    return pD->value();
  }

  if (auto* const pD = dynamic_cast<QDoubleSpinBox*>(mpWidget.data()); pD != nullptr)
  {
    return pD->value();
  }

  if (auto* const pD = dynamic_cast<QSlider*>(mpWidget.data()); pD != nullptr)
  {
    return pD->value();
  }

  if (auto* const pD = dynamic_cast<QLineEdit*>(mpWidget.data()); pD != nullptr)
  {
    return pD->text();
  }

  qFatal("Pointer to pWidget not handled (3)");
  return {};
}

void Widget::_update_ui_state_to_setting() const
{
  Storage::instance().setValue(mKey, _get_ui_state());
}

void Widget::_write_pending_value()
{
  // The widget could have been deleted since the timer was started, then take the value remembered at the last change.
  Storage::instance().setValue(mKey, mpWidget != nullptr ? _get_ui_state() : mPendingValue);
}

/**
 * @brief Triggers a deferred update to synchronize the UI state with the current setting.
 *
 * This method internally manages a timer to delay the UI update operation by a fixed interval.
 * If the timer is not already created, it initializes the timer and sets it up to operate in
 * single-shot mode with an interval of 500 milliseconds. The method ensures that each call
 * starts the timer, scheduling the `_write_pending_value` method to execute after the
 * timeout. This prevents frequent immediate updates and consolidates them into a single
 * update after the specified delay.
 */
void Widget::_update_ui_state_to_setting_deferred()
{
  if (mpDeferTimer == nullptr)
  {
    mpDeferTimer = new QTimer(this);
    mpDeferTimer->setSingleShot(true);
    mpDeferTimer->setInterval(500);
    connect(mpDeferTimer, &QTimer::timeout, [this](){ _write_pending_value(); });
  }
  mPendingValue = _get_ui_state();
  mpDeferTimer->start();
}

void reset_to_defaults(const std::vector<QString>& iKeepKeys)
{
  QSettings& settings = Storage::instance();
  std::vector<std::pair<QString, QVariant>> keptEntries;

  for (const QString& key : iKeepKeys)
  {
    if (settings.contains(key))
    {
      keptEntries.emplace_back(key, settings.value(key));
    }
  }

  settings.clear();

  for (const auto& [key, value] : keptEntries)
  {
    settings.setValue(key, value);
  }

  settings.sync();
}

bool is_window_geometry_key(const QString& iKey)
{
  const QString name = iKey.section('/', -1); // the key name without the category

  // PosAndSize entries ("posAndSize-x", "posAndSizeChMode-w", ...) and older device handler entries ("position-x", "position-y")
  static const QStringList geometrySuffixes = { QSL("-x"), QSL("-y"), QSL("-w"), QSL("-h") };
  for (const QString& suffix : geometrySuffixes)
  {
    if (name.endsWith(suffix) && (name.startsWith(QSL("posAndSize")) || name.startsWith(QSL("position"))))
    {
      return true;
    }
  }

  return name.startsWith(QSL("varSplitterState"));
}

std::vector<QString> get_window_geometry_keys()
{
  std::vector<QString> keys;
  const QStringList allKeys = Storage::instance().allKeys();

  for (const QString& key : allKeys)
  {
    if (is_window_geometry_key(key))
    {
      keys.emplace_back(key);
    }
  }

  return keys;
}

std::vector<QString> get_group_keys(const QString& iGroup)
{
  std::vector<QString> keys;
  const QString prefix = iGroup + "/";
  const QStringList allKeys = Storage::instance().allKeys();

  for (const QString& key : allKeys)
  {
    if (key.startsWith(prefix))
    {
      keys.emplace_back(key);
    }
  }

  return keys;
}

void remove_keys(const std::vector<QString>& iKeys)
{
  QSettings& settings = Storage::instance();

  for (const QString& key : iKeys)
  {
    settings.remove(key);
  }

  settings.sync();
}

PosAndSize::PosAndSize(const QString& iCat)
: mKey(iCat + "/posAndSize")
{}

PosAndSize::PosAndSize(const QString& iCat, const QString& iName)
: mKey(iCat + "/" + iName)
{}

void PosAndSize::read_widget_geometry(QWidget* const iopWidget, const bool iIsFixedWidth /*= false*/, const bool iIsFixedHeight /*= false*/, const i32 iMinDefaultWidth /*= 0*/, const i32 iHeightOffs /*= 0*/) const
{
  if (iopWidget == nullptr)
  {
    return;
  }

  // Check if position keys exist rather than checking x >= 0 && y >= 0.
  // Negative coordinates are valid in multi-monitor setups (e.g. secondary monitor located to the left or above the primary monitor).
  // Using contains() also avoids collisions with sentinel values.
  const bool hasPos = Storage::instance().contains(mKey + "-x") && Storage::instance().contains(mKey + "-y");
  const i32 x = Storage::instance().value(mKey + "-x", 0).toInt();
  const i32 y = Storage::instance().value(mKey + "-y", 0).toInt();
  const i32 w = Storage::instance().value(mKey + "-w", -1).toInt();
  const i32 h = Storage::instance().value(mKey + "-h", -1).toInt();

  if (hasPos)
  {
    iopWidget->move(QPoint(x, y));
  }

  // const i32 curWidth = iopWidget->width();
  // const i32 curHeight = iopWidget->height();
  iopWidget->adjustSize();
  i32 newWidth = iopWidget->width();
  const i32 newHeight = iopWidget->height();

  // qDebug() << "Window adjustment" << iopWidget->objectName() << curWidth << curHeight << "->" << newWidth << newHeight << iHeightOffs;

  if (iIsFixedWidth)
  {
    iopWidget->setFixedWidth(newWidth);
  }
  else if (w > 0)
  {
    iopWidget->resize(QSize(w, newHeight));
    newWidth = iopWidget->width();
    // qDebug() << "Window width adjustment" << iopWidget->objectName() << w << newWidth << newHeight;
  }
  else
  {
    iopWidget->resize(QSize(std::max(newWidth, iMinDefaultWidth), newHeight)); // no stored width yet, use at least the given default width
    newWidth = iopWidget->width();
    // qDebug() << "Window height adjustment (w invalid)" << w << newWidth << newHeight;
  }

  if (iIsFixedHeight)
  {
    iopWidget->setFixedHeight(newHeight + iHeightOffs); // the extra height is for dynamic elements which are not known yet
  }
  else if (h > 0)
  {
    iopWidget->resize(QSize(newWidth, h)); // iHeightOffs is already included in h
    // newHeight = iopWidget->height();
    // qDebug() << "Window height adjustment" << iopWidget->objectName() << h << newWidth << newHeight;
  }
  else
  {
    iopWidget->resize(QSize(newWidth, newHeight + iHeightOffs));
    // newHeight = iopWidget->height();
    // qDebug() << "Window height adjustment (h invalid)" << iopWidget->objectName() << h << newWidth << newHeight;
  }
}

void PosAndSize::write_widget_geometry(const QWidget* const ipWidget) const
{
  if (ipWidget == nullptr)
  {
    return;
  }

  Storage::instance().setValue(mKey + "-x", ipWidget->pos().x());
  Storage::instance().setValue(mKey + "-y", ipWidget->pos().y());
  Storage::instance().setValue(mKey + "-w", ipWidget->width());
  Storage::instance().setValue(mKey + "-h", ipWidget->height());
}

} // namespace Settings
