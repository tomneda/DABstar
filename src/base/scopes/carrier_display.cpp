/*
 * Copyright (c) 2023 by Thomas Neder (https://github.com/tomneda)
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

#include "glob_defs.h"
#include "carrier_display.h"
#include <QPen>
#include <QChart>
#include <cmath>

CarrierDisp::CarrierDisp(PlotWidget* ipPlot)
  : mpPlot(ipPlot)
{
  // Line series for LINES and STICKS styles
  mpLineSeries = new QLineSeries();
  mpLineSeries->setPen(QPen(Qt::yellow, 2.0));
  mpLineSeries->setUseOpenGL(false);
  mpPlot->chart()->addSeries(mpLineSeries);
  mpLineSeries->attachAxis(mpPlot->get_x_axis());
  mpLineSeries->attachAxis(mpPlot->get_y_axis());

  // Scatter series for DOTS style
  mpDotSeries = new QScatterSeries();
  mpDotSeries->setMarkerShape(QScatterSeries::MarkerShapeCircle);
  mpDotSeries->setMarkerSize(3.0);
  mpDotSeries->setColor(Qt::yellow);
  mpDotSeries->setBorderColor(Qt::transparent);
  mpDotSeries->setUseOpenGL(false);
  mpPlot->chart()->addSeries(mpDotSeries);
  mpDotSeries->attachAxis(mpPlot->get_x_axis());
  mpDotSeries->attachAxis(mpPlot->get_y_axis());

  // Horizontal Y-value marker lines
  mpMarkerSeries = new QLineSeries();
  mpMarkerSeries->setPen(QPen(0x606060));
  mpMarkerSeries->setUseOpenGL(false);
  mpPlot->chart()->addSeries(mpMarkerSeries);
  mpMarkerSeries->attachAxis(mpPlot->get_x_axis());
  mpMarkerSeries->attachAxis(mpPlot->get_y_axis());

  // Vertical TII segment boundary lines (major)
  mpTiiBlueSeries = new QLineSeries();
  mpTiiBlueSeries->setPen(QPen(QColor(0x5555BB), 0.0, Qt::SolidLine));
  mpTiiBlueSeries->setUseOpenGL(false);
  mpPlot->chart()->addSeries(mpTiiBlueSeries);
  mpTiiBlueSeries->attachAxis(mpPlot->get_x_axis());
  mpTiiBlueSeries->attachAxis(mpPlot->get_y_axis());

  // Vertical TII segment boundary lines (minor)
  mpTiiRedSeries = new QLineSeries();
  mpTiiRedSeries->setPen(QPen(QColor(0xAA4444), 0.0, Qt::SolidLine));
  mpTiiRedSeries->setUseOpenGL(false);
  mpPlot->chart()->addSeries(mpTiiRedSeries);
  mpTiiRedSeries->attachAxis(mpPlot->get_x_axis());
  mpTiiRedSeries->attachAxis(mpPlot->get_y_axis());

  mpPlot->get_x_axis()->setGridLineVisible(true);
  mpPlot->get_x_axis()->setMinorGridLineVisible(true);
  mpPlot->get_y_axis()->setGridLineVisible(true);
  mpPlot->get_y_axis()->setMinorGridLineVisible(false);

  mpPlot->setup_x_zoom(PlotWidget::SRange(-1536.0 / 2, 1536.0 / 2));

  connect(mpPlot->get_y_axis(), &QValueAxis::rangeChanged, this, [this](const f64 min, const f64 max)
  {
    if (!mInCustomizePlot)
    {
      _update_y_markers(min, max);
    }
  });

  connect(mpPlot->get_x_axis(), &QValueAxis::rangeChanged, this, [this](const f64 /*min*/, const f64 /*max*/)
  {
    if (!mInCustomizePlot)
    {
      _update_y_markers(mpPlot->get_y_axis()->min(), mpPlot->get_y_axis()->max());
    }
  });

  select_plot_type(ECarrierPlotType::DEFAULT);
}

void CarrierDisp::display_carrier_plot(const std::vector<f32>& iYValVec)
{
  if (mPlotTypeChanged) // we customize the plot here to avoid flickering while plot change
  {
    mPlotTypeChanged = false;
    _customize_plot(_get_plot_type_data(mPlotType.value()));
  }

  if (mDataSize != (i32)iYValVec.size())
  {
    mDataSize = (i32)iYValVec.size();
    _setup_x_axis();
  }

  if (mCurrentStyle == SCustPlot::EStyle::STICKS)
  {
    QList<QPointF> stickPts;
    stickPts.reserve(mDataSize * 3);

    for (i32 i = 0; i < mDataSize; i++)
    {
      stickPts.append(QPointF(mX_axis_vec[i], 0.0));
      stickPts.append(QPointF(mX_axis_vec[i], iYValVec[i]));
      stickPts.append(QPointF(mX_axis_vec[i], qQNaN())); // "lift" the pen
    }

    mpLineSeries->replace(stickPts);
    mpDotSeries->clear();
  }
  else
  {
    QList<QPointF> pts;
    pts.reserve(mDataSize);

    for (i32 i = 0; i < mDataSize; i++)
    {
      pts.append(QPointF(mX_axis_vec[i], iYValVec[i]));
    }

    if (mCurrentStyle == SCustPlot::EStyle::DOTS)
    {
      mpDotSeries->replace(pts);
      mpLineSeries->clear();
    }
    else // EStyle::LINES
    {
      mpLineSeries->replace(pts);
      mpDotSeries->clear();
    }
  }
}

void CarrierDisp::select_plot_type(const ECarrierPlotType iPlotType)
{
  if (!mPlotType.has_value() || mPlotType != iPlotType)
  {
    mPlotType = iPlotType;
    mPlotTypeChanged = true;
  }
}

void CarrierDisp::_clear_marker_lines()
{
  mpMarkerSeries->clear();
}

void CarrierDisp::_clear_tii_lines()
{
  mpTiiBlueSeries->clear();
  mpTiiRedSeries->clear();
}

void CarrierDisp::_update_y_markers(const f64 yMin, const f64 yMax)
{
  if (mCurrentCustPlot.MarkerYValueStep <= 0 || mCurrentCustPlot.YValueElementNo < 2)
  {
    _clear_marker_lines();
    return;
  }

  const f64 diffVal = (mCurrentCustPlot.YTopValue - mCurrentCustPlot.YBottomValue) / (mCurrentCustPlot.YValueElementNo - 1);
  const f64 baseStep = diffVal * mCurrentCustPlot.MarkerYValueStep;
  const f64 visibleSpan = yMax - yMin;

  // Subdivide baseStep by powers of 2 until at least 3 marker lines are visible,
  // then cap by doubling to avoid excessive lines when zoomed far out.
  constexpr i32 cMinMarkerCount = 3;
  constexpr i32 cMaxMarkerCount = 5;
  f64 step = baseStep;

  while (step > 0.0 && visibleSpan / step < cMinMarkerCount)
  {
    step *= 0.5;
  }

  while (step > 0.0 && visibleSpan / step > cMaxMarkerCount)
  {
    step *= 2.0;
  }

  if (step <= 0.0)
  {
    _clear_marker_lines();
    return;
  }

  // Align Y-axis ticks with the marker lines
  mpPlot->set_y_tick_dynamic(0.0, step);

  // The axis maximum is minimally widened (see PlotWidget::_widened_max) - the tolerance keeps that
  // from adding a marker line above the top value.
  constexpr f64 cIdxTolerance = 1e-6;
  const i64 firstIdx = (i64)std::floor(yMin / step) + 1;              // do not draw the bottom line (+1)
  const i64 lastIdx  = (i64)std::ceil(yMax / step - cIdxTolerance);   // but draw the top line

  const f64 xMin = mpPlot->get_x_axis()->min();
  const f64 xMax = mpPlot->get_x_axis()->max();

  QList<QPointF> markerPts;
  for (i64 idx = firstIdx; idx <= lastIdx; ++idx)
  {
    const f64 yVal = (f64)idx * step;
    markerPts.append(QPointF(xMin, yVal));
    markerPts.append(QPointF(xMax, yVal));
    markerPts.append(QPointF(qQNaN(), qQNaN()));
  }
  mpMarkerSeries->replace(markerPts);
}

void CarrierDisp::_customize_plot(const SCustPlot& iCustPlot)
{
  mpPlot->setToolTip(iCustPlot.ToolTip);
  mCurrentStyle = iCustPlot.Style;

  assert(iCustPlot.YTopValue > iCustPlot.YBottomValue);

  // Clear old overlays before zoom setup
  _clear_marker_lines();
  _clear_tii_lines();
  mCurrentCustPlot = iCustPlot;

  // Suppress rangeChanged slot execution in CarrierDisp during axis and zoom setup to
  // prevent intermediate and redundant tick recalculations and marker updates.
  mInCustomizePlot = true;
  mpPlot->setup_y_zoom(PlotWidget::SRange(iCustPlot.YBottomValue, iCustPlot.YTopValue,
                                          iCustPlot.YBottomValueRangeExt, iCustPlot.YTopValueRangeExt));
  mpPlot->reset_x_zoom();
  mpPlot->reset_y_zoom();

  mpPlot->get_x_axis()->setGridLineVisible(iCustPlot.DrawXGrid);
  mpPlot->get_x_axis()->setMinorGridLineVisible(iCustPlot.DrawXGrid);
  mpPlot->get_y_axis()->setGridLineVisible(iCustPlot.DrawYGrid);
  mInCustomizePlot = false;

  _update_y_markers(mpPlot->get_y_axis()->min(), mpPlot->get_y_axis()->max());

  // Vertical TII segment boundary lines
  if (iCustPlot.DrawTiiSegments)
  {
    std::array<f64, 4 * 8 - 1> xPoints;
    i32 c = 0;
    for (i32 j = -15; j <= -1; ++j) xPoints[c++] = 48.0 * j - 0.5;
    xPoints[c++] = 0;
    for (i32 j =   1; j <= 15; ++j) xPoints[c++] = 48.0 * j + 0.5;
    assert(c == (i32)xPoints.size());

    const f64 yLineMin = iCustPlot.YBottomValue + iCustPlot.YBottomValueRangeExt - 1.0;
    const f64 yLineMax = iCustPlot.YTopValue    + iCustPlot.YTopValueRangeExt    + 1.0;

    QList<QPointF> bluePts;
    QList<QPointF> redPts;
    for (i32 i = 0; i < (i32)xPoints.size(); ++i)
    {
      const bool isBlue = ((i - 15) % 8 == 0);
      auto& pts = isBlue ? bluePts : redPts;
      pts.append(QPointF(xPoints[i], yLineMin));
      pts.append(QPointF(xPoints[i], yLineMax));
      pts.append(QPointF(qQNaN(), qQNaN()));
    }
    mpTiiBlueSeries->replace(bluePts);
    mpTiiRedSeries->replace(redPts);
  }
}

void CarrierDisp::_setup_x_axis()
{
  const i32 displaySizeHalf = mDataSize / 2;
  mX_axis_vec.resize(mDataSize);

  for (i32 i = 0; i < displaySizeHalf; i++)
  {
    mX_axis_vec[i] = (f32)(i - displaySizeHalf);
    mX_axis_vec[i + displaySizeHalf] = (f32)(i + 1);
  }

  mpPlot->set_x_range(mX_axis_vec[0], mX_axis_vec[mX_axis_vec.size() - 1]);
}

CarrierDisp::SCustPlot CarrierDisp::_get_plot_type_data(const ECarrierPlotType iPlotType)
{
  SCustPlot cp;
  cp.PlotType = iPlotType;

  switch (iPlotType)
  {
  case ECarrierPlotType::SB_WEIGHT:
    cp.ToolTip = tr("Shows the soft-bit weight in percentage for each OFDM carrier.<p>This is used for the viterbi decoder data input.</p>");
    cp.Style = SCustPlot::EStyle::LINES;
    cp.Name = "Soft-bit weight (%)";
    cp.YTopValue = 100.0;
    cp.YBottomValue = 0.0;
    break;

  case ECarrierPlotType::EVM_PER:
    cp.ToolTip = tr("Shows the EVM (Error Vector Magnitude) in percentage of each OFDM carrier.");
    cp.Style = SCustPlot::EStyle::LINES;
    cp.Name = "EVM (%)";
    cp.YTopValue = 100.0;
    cp.YBottomValue = 0.0;
    break;

  case ECarrierPlotType::EVM_DB:
    cp.ToolTip = tr("Shows the EVM (Error Vector Magnitude) in dB of each OFDM carrier.");
    cp.Style = SCustPlot::EStyle::LINES;
    cp.Name = "EVM (dB)";
    cp.YTopValue = 0.0;
    cp.YBottomValue = -36.0;
    cp.YBottomValueRangeExt = -24.0;
    break;

  case ECarrierPlotType::STD_DEV:
    cp.ToolTip = tr("Shows the standard deviation of the absolute phase (mapped to first quadrant) in degrees of each OFDM carrier.");
    cp.Style = SCustPlot::EStyle::LINES;
    cp.Name = "Phase std. dev. (°)";
    cp.YTopValue = 45.0;
    cp.YBottomValue = 0.0;
    break;

  case ECarrierPlotType::PHASE_ERROR:
    cp.ToolTip = tr("Shows the phase correction (clock error and integrated phase error) in degree of each OFDM carrier.");
    cp.Style = SCustPlot::EStyle::LINES;
    cp.Name = "Phase correction (°)";
    cp.YTopValue = 60.0;
    cp.YBottomValue = -60.0;
    break;

  case ECarrierPlotType::PRS_PHASE:
    cp.ToolTip = tr("Shows the phase in degree of the decoded PRS symbols.");
    cp.Style = SCustPlot::EStyle::DOTS;
    cp.Name = "PRS phase (°)";
    cp.YTopValue = 180.0;
    cp.YBottomValue = -180.0;
    cp.YValueElementNo = 9;
    cp.MarkerYValueStep = 2;
    cp.DrawYGrid = false;
    break;

  case ECarrierPlotType::PRS_PHASE_UNWRAP:
    cp.ToolTip = tr("Shows the unwrapped phase in degree of the decoded PRS symbols.");
    cp.Style = SCustPlot::EStyle::LINES;
    cp.Name = "PRS phase, unwrapped (°)";
    cp.YTopValue = 180.0*100;
    cp.YBottomValue = -180.0*100;
    cp.YTopValueRangeExt = 180.0*1000;
    cp.YBottomValueRangeExt = -180.0*1000;
    cp.YValueElementNo = 9;
    cp.MarkerYValueStep = 2;
    cp.DrawYGrid = false;
    break;

  case ECarrierPlotType::FOUR_QUAD_PHASE:
    cp.ToolTip = tr("Shows the 4 phase segments in degree for each OFDM carrier.");
    cp.Style = SCustPlot::EStyle::DOTS;
    cp.Name = "4-quadrant phase (°)";
    cp.YTopValue = 180.0;
    cp.YBottomValue = -180.0;
    cp.YValueElementNo = 9;
    cp.MarkerYValueStep = 2;
    cp.DrawYGrid = false;
    break;

  case ECarrierPlotType::REL_POWER:
    cp.ToolTip = tr("Shows the relative signal power to the overall medium signal power in dB of each OFDM carrier.");
    cp.Style = SCustPlot::EStyle::LINES;
    cp.Name = "Relative power (dB)";
    cp.YTopValue = 12.0;
    cp.YTopValueRangeExt = 6.0;
    cp.YBottomValue = -24.0;
    cp.YBottomValueRangeExt = -26.0;
    break;

  case ECarrierPlotType::SNR:
    cp.ToolTip = tr("Shows the Signal-Noise-Ratio (SNR) in dB of each OFDM carrier.");
    cp.Style = SCustPlot::EStyle::LINES;
    cp.Name = "SNR (dB)";
    cp.YTopValue = 60.0;
    cp.YBottomValue = 0.0;
    break;

  case ECarrierPlotType::NULL_TII_LIN:
    cp.ToolTip = tr("Shows the averaged null symbol level with TII carriers in percentage of the maximum peak.");
    cp.Style = SCustPlot::EStyle::STICKS;
    cp.Name = "Null symbol, TII (%)";
    cp.YTopValue = 100.0;
    cp.YBottomValue = 0.0;
    cp.DrawTiiSegments = true;
    cp.DrawXGrid = false;
    break;

  case ECarrierPlotType::NULL_TII_LOG:
    cp.ToolTip = tr("Shows the averaged null symbol level with TII carriers in dB above noise level.");
    cp.Style = SCustPlot::EStyle::STICKS;
    cp.Name = "Null symbol, TII (dB)";
    cp.YTopValue = 50.0;
    cp.YTopValueRangeExt = 40.0;
    cp.YBottomValue = 0.0;
    cp.DrawTiiSegments = true;
    cp.DrawXGrid = false;
    break;

  case ECarrierPlotType::NULL_NO_TII:
    cp.ToolTip = tr("Shows the averaged null symbol level without TII carriers in percentage of the maximum peak.");
    cp.Style = SCustPlot::EStyle::LINES;
    cp.Name = "Null symbol, no TII (%)";
    cp.YTopValue = 100.0;
    cp.YBottomValue = 0.0;
    break;

  case ECarrierPlotType::NULL_OVR_POW:
    cp.ToolTip = tr("Shows the averaged null symbol (without TII) power relation to the averaged overall carrier power in dB."
                    "<p>This reveals disturbing (non-DAB) signals which can degrade decoding quality.</p>");
    cp.Style = SCustPlot::EStyle::LINES;
    cp.Name = "Null/signal power (dB)";
    cp.YTopValue = 6.0;
    cp.YBottomValue = -48.0;
    cp.YBottomValueRangeExt = -18.0;
    break;
  }

  cp.ToolTip += tr("<p>The carrier at index 0 is not really existing. The value is interpolated between the two neighbor carriers.</p>"
                   "<p><b>Zooming</b><br>"
                   "Press <b>&lt;CTRL&gt;</b> key for <b>vertical</b> zooming, panning and reset zoom.<br>"
                   "Press <b>&lt;SHIFT&gt;</b> key for <b>horizontal</b> zooming, panning and reset zoom.<br>"
                   "Use mouse wheel for zooming.<br>"
                   "Press left mouse button for panning.<br>Press right mouse button to reset zoom.</p>");

  return cp;
}

QStringList CarrierDisp::get_plot_type_names()
{
  QStringList sl;

  // ATTENTION: use same sequence as in ECarrierPlotType
  sl << _get_plot_type_data(ECarrierPlotType::SB_WEIGHT).Name;
  sl << _get_plot_type_data(ECarrierPlotType::EVM_PER).Name;
  sl << _get_plot_type_data(ECarrierPlotType::EVM_DB).Name;
  sl << _get_plot_type_data(ECarrierPlotType::STD_DEV).Name;
  sl << _get_plot_type_data(ECarrierPlotType::PHASE_ERROR).Name;
  sl << _get_plot_type_data(ECarrierPlotType::PRS_PHASE).Name;
  sl << _get_plot_type_data(ECarrierPlotType::PRS_PHASE_UNWRAP).Name;
  sl << _get_plot_type_data(ECarrierPlotType::FOUR_QUAD_PHASE).Name;
  sl << _get_plot_type_data(ECarrierPlotType::REL_POWER).Name;
  sl << _get_plot_type_data(ECarrierPlotType::SNR).Name;
  sl << _get_plot_type_data(ECarrierPlotType::NULL_TII_LIN).Name;
  sl << _get_plot_type_data(ECarrierPlotType::NULL_TII_LOG).Name;
  sl << _get_plot_type_data(ECarrierPlotType::NULL_NO_TII).Name;
  sl << _get_plot_type_data(ECarrierPlotType::NULL_OVR_POW).Name;

  return sl;
}
