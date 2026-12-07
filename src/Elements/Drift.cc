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

#include "Hector/Elements/Element.h"
#include "Hector/Elements/ElementsFactory.h"

namespace hector::element {
  /// Drift object builder
  class Drift : public Element {
  public:
    explicit Drift(const std::string& name, double spos = 0., double length = 0.)
        : Element(aDrift, name, spos, length) {}
    explicit Drift(const std::string& name, const Type& type, double spos = 0., double length = 0.)
        : Element(type, name, spos, length) {}

    ElementPtr clone() const override { return ElementPtr(new Drift(*this)); }
    Matrix matrix(const LatticeContext&, double = -1., double = -1., int = 0) const override {
      return driftMatrix(length_);
    }
  };

  /// Marker object builder
  class Marker : public Drift {
  public:
    explicit Marker(const std::string& name, double spos, double length = 0.) : Drift(name, aMarker, spos, length) {}

    ElementPtr clone() const override { return ElementPtr(new Marker(*this)); }
  };

  /// Collimator object builder
  /// \note Treated as a simple drift with a finite aperture opening
  class Collimator : public Drift {
  public:
    explicit Collimator(const std::string& name, double spos = 0., double length = 0.) : Drift(name, spos, length) {}

    ElementPtr clone() const override { return ElementPtr(new Collimator(*this)); }
  };
}  // namespace hector::element

REGISTER_ELEMENT("drift", hector::element::Drift, "Field-free drift space");
REGISTER_ELEMENT("marker", hector::element::Marker, "Marker (zero-length or drift-like reference point)");
REGISTER_ELEMENT("collimator", hector::element::Collimator, "Collimator (drift with a finite aperture)");
H_REGISTER_MODULE(
    hector::ElementsFactory,
    "monitor",
    [](const std::string& n, double s, double l, double) -> std::unique_ptr<hector::element::Element> {
      return std::make_unique<hector::element::Drift>(n, hector::element::aMonitor, s, l);
    },
    "Monitor (treated as a drift)");
H_REGISTER_MODULE(
    hector::ElementsFactory,
    "instrument",
    [](const std::string& n, double s, double l, double) -> std::unique_ptr<hector::element::Element> {
      return std::make_unique<hector::element::Drift>(n, hector::element::anInstrument, s, l);
    },
    "Instrument (treated as a drift)");
