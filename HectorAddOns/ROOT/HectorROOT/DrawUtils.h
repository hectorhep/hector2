/*
 *  Hector: a beamline propagation tool
 *  Copyright (C) 2016-2023  Laurent Forthomme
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

#ifndef HectorAddOns_ROOT_DrawUtils_h
#define HectorAddOns_ROOT_DrawUtils_h

#include <TColor.h>
#include <TLegend.h>
#include <TPave.h>

#include <map>

#include "Canvas.h"
#include "Hector/Elements/ElementFwd.h"

namespace hector::root {
  void fillElementStyle(const hector::element::ElementPtr& elem, Color_t& col, Style_t& style);

  //static const float alpha = 0.8;
  static const float alpha = 1.0;

  /// Draw the elements of a beamline along s, with their name
  /// \param[in] draw_apertures Also draw the transverse boundaries of the apertures (thick lines) along the beamline:
  ///   the extension of each aperture is shown in the plot coordinates, i.e. what a trajectory has to stay within
  /// \param[in] aperture_colour Colour of the aperture boundaries
  void drawBeamline(const char axis,
                    const Beamline* bl,
                    const unsigned short beam,
                    const char* ip = "IP5",
                    float scale = 0.2,
                    float min_s = -999.,
                    float max_s = 999.,
                    bool draw_apertures = false,
                    Color_t aperture_colour = kGray + 2);

  /// Helper class to build a beamline legend in ROOT
  class ElementsLegend : public TLegend {
  public:
    /// Build a helper producer with attributes
    /// \params[in] bl Hector beamline to parse
    explicit ElementsLegend(
        const Beamline* bl = nullptr, float xmin = 0.05, float ymin = 0.05, float xmax = 0.95, float ymax = 0.95);

    void feedBeamline(const hector::Beamline* bl);

  private:
    std::map<hector::element::Type, std::unique_ptr<TPave> > already_in_;
  };
}  // namespace hector::root

#endif
