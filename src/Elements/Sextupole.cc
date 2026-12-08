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

#include "Hector/Elements/Element.h"
#include "Hector/Elements/ElementsFactory.h"
#include "Hector/Utils/StateVector.h"

namespace hector::element {
  /// Sextupole object modelling
  /// \note Non-linear field -> cannot be described by a transfer matrix -> drift, with thin-lens kick
  ///  applied in its middle
  /// \note Field strength: (MAD-X convention) \f$ k_2 = K_2L/L \f$, in m\f$^{-3}\f$.
  class Sextupole : public Element {
  public:
    explicit Sextupole(const std::string& name, double spos, double length, double k2)
        : Element(aSextupole, name, spos, length) {
      setMagneticStrength(k2);
    }

    ElementPtr clone() const override { return ElementPtr(new Sextupole(*this)); }
    Matrix matrix(const LatticeContext&, double = -1., double = -1., int = 0) const override {
      return driftMatrix(length_);
    }
    bool hasKick() const override { return magnetic_strength_ != 0.; }
    /// \note \f$ \Delta x' = -\frac{k_2 L}{2}\left(x^2-y^2\right) \f$ and \f$ \Delta y' = k_2 L\,x y \f$,
    ///  with \f$ k_2 \f$ rescaled for the particle momentum and charge
    void kick(Vector& state, const LatticeContext& ctx, double eloss, double mp = -1., int qp = 0) const override {
      const double k2l = fieldStrength(ctx, eloss, mp, qp) * length_;
      const double x = state(StateVector::X), y = state(StateVector::Y);
      state(StateVector::TX) -= 0.5 * k2l * (x * x - y * y);
      state(StateVector::TY) += k2l * x * y;
    }
  };
}  // namespace hector::element

REGISTER_MAGNETIC_ELEMENT("sextupole", hector::element::Sextupole, "Sextupole (drift with a thin-lens kick)");
