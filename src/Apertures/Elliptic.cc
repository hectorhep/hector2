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
  /// Elliptic shape aperture
  class Elliptic : public Aperture {
  public:
    /// Class constructor
    explicit Elliptic(double ell_length, double ell_height, const TwoVector& pos = TwoVector{})
        : Aperture(anEllipticAperture, pos, {{ell_length, ell_height, 0.f, 0.f}}) {}

    AperturePtr clone() const override { return std::make_shared<Elliptic>(*this); }

    bool contains(const TwoVector& pos) const override {
      const TwoVector vec((pos.x() - pos_.x()) / p(0), (pos.y() - pos_.y()) / p(1));
      return vec.norm() < 1.;
    }
    TwoVector limits() const override { return TwoVector(p(0), p(1)); }
  };
  /// Round shape aperture
  class Circular : public Elliptic {
  public:
    explicit Circular(double radius, const TwoVector& pos = TwoVector{}) : Elliptic(radius, radius, pos) {
      type_ = aCircularAperture;
    }

    AperturePtr clone() const override { return std::make_shared<Circular>(*this); }
  };
}  // namespace hector::aperture

REGISTER_APERTURE(
    "elliptic",
    2,
    [](const std::vector<double>& p, const hector::TwoVector& pos) {
      return std::make_unique<hector::aperture::Elliptic>(p[0], p[1], pos);
    },
    "Elliptic aperture: half-axes a and b (m)");
REGISTER_APERTURE(
    "circular",
    1,
    [](const std::vector<double>& p, const hector::TwoVector& pos) {
      return std::make_unique<hector::aperture::Circular>(p[0], pos);
    },
    "Circular aperture: radius (m)");
