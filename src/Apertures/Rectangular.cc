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

#include "Hector/Apertures/Aperture.h"
#include "Hector/Apertures/ApertureFactory.h"

namespace hector::aperture {
  /// Rectangular shape aperture
  class Rectangular : public Aperture {
  public:
    explicit Rectangular(double rect_length, double rect_height, const TwoVector& pos = TwoVector{})
        : Aperture(aRectangularAperture, pos, {{rect_length, rect_height, 0., 0.}}) {}

    AperturePtr clone() const override { return AperturePtr(new Rectangular(*this)); }

    bool contains(const TwoVector& pos) const override {
      const TwoVector vec(pos - pos_);
      return std::fabs(vec.x()) < p(0) && std::fabs(vec.y()) < p(1);
    }
    TwoVector limits() const override { return TwoVector(p(0), p(1)); }
  };
}  // namespace hector::aperture

REGISTER_APERTURE(
    "rectangular",
    2,
    [](const std::vector<double>& p, const hector::TwoVector& pos) {
      return std::make_unique<hector::aperture::Rectangular>(p[0], p[1], pos);
    },
    "Rectangular aperture: half-sizes a (x) and b (y) (m)");
