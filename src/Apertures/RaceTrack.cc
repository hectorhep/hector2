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

namespace hector::aperture {
  /// Race-track shape aperture: a rectangle with rounded corners, in the MAD-X convention
  class RaceTrack : public Aperture {
  public:
    explicit RaceTrack(double a, double b, double r, const TwoVector& pos = TwoVector{})
        : Aperture(aRaceTrackAperture, pos, {{a, b, r}}) {}

    AperturePtr clone() const override { return std::make_shared<RaceTrack>(*this); }

    bool contains(const TwoVector& pos) const override {
      // distance to the rectangle spanned by the centres of the corner circles
      const double dx = std::max(std::fabs(pos.x() - pos_.x()) - p(0), 0.),
                   dy = std::max(std::fabs(pos.y() - pos_.y()) - p(1), 0.);
      return dx * dx + dy * dy < p(2) * p(2);
    }
    TwoVector limits() const override { return TwoVector(p(0) + p(2), p(1) + p(2)); }
  };
}  // namespace hector::aperture

REGISTER_APERTURE(
    "racetrack",
    3,
    [](const std::vector<double>& p, const hector::TwoVector& pos) {
      return std::make_unique<hector::aperture::RaceTrack>(p[0], p[1], p[2], pos);
    },
    "Rectangle with rounded corners: horizontal and vertical positions (a, b) of the corner circle centres, and "
    "their radius r (m)");
