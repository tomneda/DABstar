/*
 * This file is adapted by Thomas Neder (https://github.com/tomneda)
 *
 * This project was originally forked from the project Qt-DAB by Jan van Katwijk. See https://github.com/JvanKatwijk/qt-dab.
 * Due to massive changes it got the new name DABstar. See: https://github.com/tomneda/DABstar
 *
 * The original copyright information is preserved below and is acknowledged.
 */

/*
 *    Copyright (C)  2015, 2016, 2017, 2018, 2019, 2020, 2021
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
 */

#include <QSettings>
#include "techdata.h"
#include "dabradio.h"
#include "audio_display.h"
#include "dab_tables.h"
#include "band_handler.h"
#include "color_selector.h"
#include "gui_helpers.h"
#include "setting_helper.h"
#include "qt_compat.h"

TechData::TechData(DabRadio* mr, RingBuffer<i16>* ipAudioBuffer)
  : Ui_technical_data(),
    mpRadioInterface(mr)
  , mFrame()
{
  mpAudioBuffer = ipAudioBuffer;

  setupUi(&mFrame);
  mFrame.setWindowTitle(PRJ_NAME " - " + mFrame.windowTitle());
  mFrame.setWindowFlag(Qt::Tool, true); // does not generate a task bar icon
  mFrame.hide();

  Settings::TechDataViewer::posAndSize.read_widget_geometry(&mFrame);
  mSavedPlotWindowHeight = (mFrame.height() >= cMinPlotWindowHeight) ? mFrame.height() : cDefaultPlotWindowHeight;

  formLayoutAudio->setLabelAlignment(Qt::AlignLeft);
  formLayoutReception->setLabelAlignment(Qt::AlignLeft);
  formLayoutMultiplex->setLabelAlignment(Qt::AlignLeft);

  mpAudioDisplay = new AudioDisplay(mr, plotAudioFft, &Settings::Storage::instance());

  cmbAudioPlotMode->addItems(AudioDisplay::get_plot_mode_names());
  // cmbAudioPlotMode->setStyleSheet(get_combo_style_sheet(0x985256));

  connect(cmbAudioPlotMode, qOverload<i32>(&QComboBox::currentIndexChanged), this, [this](const i32 index)
  {
    _update_audio_plot_mode(static_cast<EAudioPlotMode>(index));
  });

  Settings::TechDataViewer::cmbAudioPlotMode.register_widget_and_update_ui_from_setting(cmbAudioPlotMode, AudioDisplay::get_plot_mode_names().first());
  _update_audio_plot_mode(static_cast<EAudioPlotMode>(cmbAudioPlotMode->currentIndex()));

  cleanUp();
}

TechData::~TechData()
{
  Settings::TechDataViewer::posAndSize.write_widget_geometry(&mFrame);

  mFrame.hide();

  delete mpAudioDisplay;
}

void TechData::cleanUp()
{
  const QString es("-");
  mIsDabPlus = false;
  mBitRate = 0;
  mSampleRate = 0;
  mSbrUsed = false;
  mPsUsed = false;

  lblProgramName->setText(es);
  lblCodec->setText(es);
  lblBitrate->setText(es);
  lblLanguage->setText(es);
  lblServiceId->setText(es);
  lblSubChId->setText(es);
  lblCuRange->setText(es);
  lblProtection->setText(es);
  _show_fm({});
  _show_dab({});
  slot_show_rs_corrections(0, 0); // call via this method to consider color change
  slot_show_rs_errors(0);
}

void TechData::show_service_data(const SAudioData* const ipAD)
{
  mIsDabPlus = (ipAD->ASCTy == 0x3F);
  mBitRate = ipAD->bitRate;

  lblProgramName->setText(ipAD->serviceLabel);
  lblServiceId->setText(QString::asprintf("0x%X", ipAD->SId));
  lblSubChId->setText(QString::number(ipAD->SubChId));
  lblCuRange->setText(QString("Start %1 · Size %2").arg(ipAD->CuStartAddr).arg(ipAD->CuSize));
  lblProtection->setText(QString("%1 (CR %2)").arg(getProtectionLevel(ipAD->shortForm, ipAD->protLevel), getCodeRate(ipAD->shortForm, ipAD->protLevel)));

  _update_codec();
  _update_bitrate();

  if (mIsDabPlus)
  {
    slot_show_rs_corrections(0, 0);
    slot_show_rs_errors(0);
  }
  else
  {
    _set_reception_not_available();
  }
}

void TechData::show_service_data_addon(const SAudioDataAddOns* const ipADAO) const
{
  slot_show_language(ipADAO->language.value_or(0));
  _show_fm(ipADAO->fmInfo);
  _show_dab(ipADAO->dabInfoVec);
}

void TechData::show()
{
  mFrame.show();
}

void TechData::hide()
{
  mFrame.hide();
}

bool TechData::isHidden() const
{
  return mFrame.isHidden();
}

void TechData::_set_error_count(QLabel* const ipLbl, const i32 iVal, const char* const iColor)
{
  // highlight non-zero values with the given color
  ipLbl->setStyleSheet(iVal > 0 ? QString("font-weight: bold; color: %1;").arg(iColor) : QString("font-weight: bold;"));
  ipLbl->setText(QString::number(iVal));
}

void TechData::_set_reception_not_available() const
{
  for (QLabel* const pLbl : { lblRsCorrections, lblRsUncorrectable, lblLostFrames })
  {
    pLbl->setStyleSheet("font-weight: bold;");
    pLbl->setText("n/a");
  }
}

void TechData::slot_show_rs_corrections(const i32 iRsCorrections, const i32 iCrcErrors) const
{
  _set_error_count(lblRsCorrections, iRsCorrections, cColorWarning);
  _set_error_count(lblLostFrames, iCrcErrors, cColorError);
}

void TechData::slot_show_rs_errors(const i32 iRsErrors) const
{
  _set_error_count(lblRsUncorrectable, iRsErrors, cColorError);
}

void TechData::_update_codec() const
{
  QString codec;

  if (!mIsDabPlus)
  {
    codec = "DAB · MPEG-1 Layer II";
  }
  else if (mSampleRate == 0)
  {
    codec = "DAB+ · AAC"; // audio flags not yet known
  }
  else if (mPsUsed)
  {
    codec = "DAB+ · HE-AAC v2 (SBR+PS)";
  }
  else if (mSbrUsed)
  {
    codec = "DAB+ · HE-AAC (SBR)";
  }
  else
  {
    codec = "DAB+ · AAC-LC";
  }

  lblCodec->setText(codec);
}

void TechData::_update_bitrate() const
{
  QString s = (mBitRate > 0 ? QString("%1 kbps").arg(mBitRate) : QString("-"));

  if (mSampleRate > 0)
  {
    s += QString(" · %1 kHz").arg(mSampleRate / 1000.0, 0, 'g', 4);
  }

  lblBitrate->setText(s);
}

void TechData::slot_show_language(const i32 l) const
{
  lblLanguage->setText(getLanguage(l));
}

void TechData::_show_fm(const SFmInfo& iFmInfo) const
{
  lblFmCaption->setVisible(iFmInfo.isOnFm);
  lblFmFrequency->setVisible(iFmInfo.isOnFm);

  // fixed line breaks, as the window does not adapt its height to an automatic word wrap
  constexpr i32 cNumFreqPerLine = 3;
  lblFmFrequency->setText(iFmInfo.frequencies_kHz.empty() ? QSL("yes (no\nfrequencies sent)") : get_fm_frequencies_str(iFmInfo.frequencies_kHz, cNumFreqPerLine));
}

void TechData::_show_dab(const std::vector<SDabInfo>& iDabInfoVec) const
{
  lblDabCaption->setVisible(!iDabInfoVec.empty());
  lblDabChannels->setVisible(!iDabInfoVec.empty());

  constexpr i32 cNumChannelsPerLine = 4; // fixed line breaks, see _show_fm()
  lblDabChannels->setText(BandHandler::get_dab_info_str(iDabInfoVec, cNumChannelsPerLine));
}

void TechData::_update_audio_plot_mode(const EAudioPlotMode iMode)
{
  if (iMode == EAudioPlotMode::OFF)
  {
    if (!plotAudioFft->isHidden())
    {
      if (mFrame.height() >= cMinPlotWindowHeight)
      {
        mSavedPlotWindowHeight = mFrame.height();
      }
      const i32 currentWidth = mFrame.width();
      plotAudioFft->hide();
      mFrame.adjustSize();
      mFrame.resize(currentWidth, mFrame.height());
    }
  }
  else
  {
    if (plotAudioFft->isHidden())
    {
      plotAudioFft->show();
      const i32 targetHeight = (mSavedPlotWindowHeight >= cMinPlotWindowHeight) ? mSavedPlotWindowHeight : cDefaultPlotWindowHeight;
      mFrame.resize(mFrame.width(), targetHeight);
    }
  }
  mpAudioDisplay->set_plot_mode(iMode);
}

void TechData::slot_audio_data_available(i32 /*iNumSamples*/, i32 iSampleRate) const
{
  constexpr i32 cNumNeededSample = 1024;

  if (mpAudioBuffer->get_ring_buffer_read_available() < cNumNeededSample)
  {
    return;
  }

  if (!mFrame.isHidden() && mpAudioDisplay->get_plot_mode() != EAudioPlotMode::OFF)
  {
    const auto buffer = make_vla_span(i16, cNumNeededSample);
    mpAudioBuffer->get_data_from_ring_buffer(buffer.data(), cNumNeededSample); // get 512 stereo samples
    mpAudioDisplay->plot_spectrum(buffer, iSampleRate);
  }

  mpAudioBuffer->flush_ring_buffer();
}

void TechData::slot_show_sample_rate_and_audio_flags(const i32 iSampleRate, const bool iSbrUsed, const bool iPsUsed)
{
  mSampleRate = iSampleRate;
  mSbrUsed = iSbrUsed;
  mPsUsed = iPsUsed;
  _update_codec();
  _update_bitrate();
}
