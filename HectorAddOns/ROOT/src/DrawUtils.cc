/*
 *  Hector: a beamline propagation tool
 *  Copyright (C) 2016-2026  Laurent Forthomme
 *
 *  This program is free software: you can redistribute it and/or modify
 *  it under the terms of the GNU General Public License as published by
 *  the Free Software Foundation, either version 3 of the License, or
 *  any later version.
 *
 *  This program is distributed in the hope that it will be useful,
 *  but WITHOUT ANY WARRANTY; without even the implied warranty of
 *  MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the
 *  GNU General Public License for more details.
 *
 *  You should have received a copy of the GNU General Public License
 *  along with this program.  If not, see <http://www.gnu.org/licenses/>.
 */

#include <Hector/Beamline.h>
#include <TArrow.h>
#include <TGraph.h>
#include <TLatex.h>
#include <TLine.h>
#include <TMarker.h>

#include "HectorROOT/DrawUtils.h"

namespace hector::root {
  void fillElementStyle(const element::ElementPtr& elem, Color_t& col, Style_t& style) {
    col = kWhite;
    style = 1001;
    switch (elem->type()) {
      case element::aMarker:
        col = kBlue + 3;
        break;
      case element::aDrift:
        col = kBlack;
        break;
      case element::aRectangularDipole:
        col = kRed;
        style = 3004;
        break;
      case element::aSectorDipole:
        col = kGreen;
        style = 3005;
        break;
      case element::aGenericQuadrupole: {
        col = (elem->magneticStrength() > 0.) ? kYellow  // horizontal quadrupole
                                              : kBlue;   // vertical quadrupole
      } break;
      case element::anHorizontalQuadrupole:
        col = kYellow;
        style = 3001;
        break;
      case element::aVerticalQuadrupole:
        col = kBlue;
        style = 3002;
        break;
      case element::aVerticalKicker:
        col = kMagenta;
        break;
      case element::anHorizontalKicker:
        col = kCyan;
        break;
      case element::aRectangularCollimator:
        col = 8;
        style = 3006;
        break;
      case element::anEllipticalCollimator:
        col = 9;
        style = 3007;
        break;
      case element::aCircularCollimator:
        col = 10;
        break;
      default:
        col = kWhite;
        break;
    }
  }

  void drawBeamline(const char axis,
                    const Beamline* beamline,
                    const unsigned short beam,
                    const char* ip,
                    float scale,
                    float min_s,
                    float max_s,
                    bool draw_apertures,
                    Color_t aperture_colour) {
    const float size_y = scale / 4.,  // general scale of the element x/y position
        scale_y = 0.8;                // element x/y displacement magnification factor

    TLatex txt;
    txt.SetTextFont(130 + 2);

    for (const auto& elemPtr : beamline->elements()) {
      if (elemPtr->type() == element::aDrift)
        continue;  // skip/do not draw drifts
      if (min_s != -999. && elemPtr->s() < min_s)
        continue;
      if (max_s != +999. && elemPtr->s() > max_s)
        break;
      const float pos_rel = (axis == 'x') ? elemPtr->x() : elemPtr->y(), pos_x_ini = elemPtr->s(),
                  pos_x_end = pos_x_ini + elemPtr->length(),
                  pos_y_low = ((beam == 1) ? -1 : 0) * size_y + pos_rel * scale_y /*+ offset*size_y*/,
                  pos_y_high = pos_y_low + size_y;
      if (draw_apertures) {
        if (const auto& aper = elemPtr->aperture(); aper && aper->type() != aperture::anInvalidAperture) {
          // the aperture is defined in the same (absolute) coordinates as the trajectories: its position is not shifted
          // by the element offset, and its extension is the half-size of the shape along the plotted axis
          const auto lim = aper->limits();
          const double centre = (axis == 'x') ? aper->x() : aper->y(), half = (axis == 'x') ? lim.x() : lim.y();
          for (const double edge : {centre - half, centre + half}) {
            auto line = new TLine(pos_x_ini, edge, std::max<double>(pos_x_end, pos_x_ini + 0.05), edge);
            line->SetLineColor(aperture_colour);
            line->SetLineWidth(4);
            line->Draw();
          }
        }
      }

      // ROOT and its brilliant memory management...
      auto elem_box = new TPave(pos_x_ini, pos_y_low, pos_x_end, pos_y_high, 1);
      elem_box->SetLineColor(kGray + 1);
      short fill_colour, fill_style;
      fillElementStyle(elemPtr, fill_colour, fill_style);
      elem_box->SetFillColor(fill_colour);
      elem_box->SetFillStyle(fill_style);
      elem_box->Draw();

      if (elemPtr->type() != element::aMarker || elemPtr->name() != ip) {
        txt.SetTextSize(0.012);
        txt.SetTextAngle(90.);
        txt.SetTextAlign(22);
        txt.DrawLatex(
            elemPtr->s() + elemPtr->length() / 2., 3.2 * ((beam == 0) ? -1 : +1) * size_y, elemPtr->name().c_str());
      } else {
        txt.SetTextSize(0.035);
        txt.SetTextAlign(12);
        txt.SetTextAngle(45.);
        txt.DrawLatex(pos_x_ini, 0., elemPtr->name().c_str());
      }
    }
  }

  ElementsLegend::ElementsLegend(const Beamline* beamline, float xmin, float ymin, float xmax, float ymax)
      : TLegend(xmin, ymin, xmax, ymax) {
    if (beamline)
      feedBeamline(beamline);
    TLegend::SetTextFont(font_type(2));
    TLegend::SetHeader("#font[32]{Elements legend}");
  }

  void ElementsLegend::feedBeamline(const Beamline* beamline) {
    for (const auto& elemPtr : beamline->elements()) {
      const element::Type type = elemPtr->type();
      // skip the markers and drifts
      if (type == element::aMarker)
        continue;
      if (type == element::anInstrument)
        continue;
      if (type == element::aMonitor)
        continue;
      if (type == element::aDrift)
        continue;
      // skip the elements already added
      if (already_in_.count(type) > 0)
        continue;

      auto pv = new TPave(0., 0., 0., 0., 0);
      short fill_colour, fill_style;
      fillElementStyle(elemPtr, fill_colour, fill_style);
      pv->SetFillColorAlpha(fill_colour, alpha);
      pv->SetFillStyle(fill_style);
      pv->SetLineColor(kGray);
      pv->SetLineWidth(4);
      TLegend::AddEntry(pv, elemPtr->typeName().c_str(), "f");
      already_in_[type].reset(pv);
    }
    if (already_in_.size() > 7)
      TLegend::SetNColumns(2);
  }
}  // namespace hector::root
