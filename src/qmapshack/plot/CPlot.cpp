/**********************************************************************************************
    Copyright (C) 2014-2015 Oliver Eichler <oliver.eichler@gmx.de>

    This program is free software: you can redistribute it and/or modify
    it under the terms of the GNU General Public License as published by
    the Free Software Foundation, either version 3 of the License, or
    (at your option) any later version.

    This program is distributed in the hope that it will be useful,
    but WITHOUT ANY WARRANTY; without even the implied warranty of
    MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the
    GNU General Public License for more details.

    You should have received a copy of the GNU General Public License
    along with this program.  If not, see <http://www.gnu.org/licenses/>.

**********************************************************************************************/

#include "plot/CPlot.h"

#include "helpers/CLimit.h"
#include "plot/CPlotAxisOld.h"

CPlot::CPlot(CGisItemTrk* trk, IPlot::mode_e mode, QWidget* parent)
    : IPlot(trk, CPlotDataOld::eAxisLinear, mode, parent) {}

void CPlot::setup(const CPropertyTrk::property_t& p) {
  if (p.axisType == CPropertyTrk::property_t::eAxisDistance) {
    data->setXAxisType(CPlotDataOld::eAxisLinear);

    qreal scale;
    QString unit;
    IUnit::self().meter2unit(trk->getTotalDistance(), scale, unit);
    setXTicScale(scale);
    setXLabel(tr("Distance [%1]").arg(unit));
  } else if (p.axisType == CPropertyTrk::property_t::eAxisTime) {
    data->setXAxisType(CPlotDataOld::eAxisTime);
    setXLabel(tr("Time"));
  }

  setYLabel(p.yLabel);
  factor = p.factor;
  getX = p.getX;
  getY = p.getY;

  // the plot of the range tool has no limits
  if (mode != eModeSimple) {
    if (limit != nullptr) {
      disconnect(limit, &CLimit::sigChanged, this, &CPlot::setLimits);
    }
    limit = &trk->getGraphLimit(p.key);
    connect(limit, &CLimit::sigChanged, this, &CPlot::setLimits);
  }

  updateData();
}

void CPlot::updateData() {
  clear();

  if (isHidden() || (getX == nullptr) || (getY == nullptr)) {
    resetZoom();
    update();
    return;
  }

  QPolygonF line;
  QVector<qint32> idxTotal;
  const CTrackData& t = trk->getTrackData();
  for (const CTrackData::trkpt_t& trkpt : t) {
    if (!trkpt.isHidden() && getY(trkpt) != NOFLOAT) {
      line << QPointF(getX(trkpt), getY(trkpt) * factor);
      idxTotal << trkpt.idxTotal;
    }
  }

  newLine(line, "GPS", idxTotal);
  setLimits();
}

void CPlot::setMouseFocus(const CTrackData::trkpt_t* ptMouseMove) {
  if (noOrBadData()) {
    return;
  }

  if (nullptr == ptMouseMove || ptMouseMove->isHidden() || getX == nullptr || getY == nullptr) {
    if (posMouse1 != NOPOINT) {
      posMouse1 = NOPOINT;
      needsRedraw = true;
    }
  } else {
    if (posMouse1 == NOPOINT) {
      needsRedraw = true;
    }

    posMouse1.rx() = left + data->x().val2pt(getX(*ptMouseMove));
    posMouse1.ry() = top + data->y().val2pt(getY(*ptMouseMove));
  }
  update();
}

void CPlot::setLimits() {
  IPlot::setLimits();
  if (limit != nullptr) {
    data->ymin = limit->getMin() == NOFLOAT ? data->ymin : limit->getMin();
    data->ymax = limit->getMax() == NOFLOAT ? data->ymax : limit->getMax();
  }

  data->y().setLimits(data->ymin, data->ymax);
  resetZoom();
  update();
}
