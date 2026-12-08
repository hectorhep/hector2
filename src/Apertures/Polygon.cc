/*
 *  Hector: a beamline propagation tool
 *  Copyright (C) 2026  Laurent Forthomme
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

#include <algorithm>
#include <cmath>

#include "Hector/Apertures/Aperture.h"
#include "Hector/Apertures/ApertureFactory.h"
#include "Hector/Exception.h"

namespace hector::aperture {
  /// Closed polygon aperture, defined by its vertices (relative to the aperture position)
  /// This covers any shape that is not a combination of the elementary ones (octagons, hexagons, beam screens...)
  class Polygon : public Aperture {
  public:
    explicit Polygon(const std::vector<double>& coords, const TwoVector& pos = TwoVector{})
        : Aperture(aPolygonAperture, pos, coords) {
      if (coords.size() < 6 || coords.size() % 2 != 0)
        throw H_ERROR << "A polygon aperture requires at least three vertices, given as a list of (x, y) pairs; got "
                      << coords.size() << " value(s).";
      for (auto c : coords)
        if (!std::isfinite(c))
          throw H_ERROR << "A polygon aperture requires finite vertex coordinates.";
    }

    AperturePtr clone() const override { return AperturePtr(new Polygon(*this)); }

    bool contains(const TwoVector& pos) const override {
      // even-odd (ray casting) rule, for convex and concave polygons alike
      const double x = pos.x() - pos_.x(), y = pos.y() - pos_.y();
      const size_t n = param_.size() / 2;
      bool inside = false;
      for (size_t i = 0, j = n - 1; i < n; j = i++) {
        const double xi = param_[2 * i], yi = param_[2 * i + 1], xj = param_[2 * j], yj = param_[2 * j + 1];
        if ((yi > y) != (yj > y) && x < (xj - xi) * (y - yi) / (yj - yi) + xi)
          inside = !inside;
      }
      return inside;
    }
    TwoVector limits() const override {
      double max_x = 0., max_y = 0.;
      for (size_t i = 0; i < param_.size() / 2; ++i) {
        max_x = std::max(max_x, std::fabs(param_[2 * i]));
        max_y = std::max(max_y, std::fabs(param_[2 * i + 1]));
      }
      return TwoVector(max_x, max_y);
    }
  };
}  // namespace hector::aperture

H_REGISTER_MODULE(
    hector::AperturesFactory,
    "polygon",
    [](const std::vector<double>& p, const hector::TwoVector& pos) -> std::unique_ptr<hector::aperture::Aperture> {
      return std::make_unique<hector::aperture::Polygon>(p, pos);
    },
    "Closed polygon: vertex coordinates x0, y0, x1, y1, ... (at least three vertices), in m")
