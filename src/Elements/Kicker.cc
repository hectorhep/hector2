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

#include <cmath>

#include "Hector/Elements/Element.h"
#include "Hector/Elements/ElementsFactory.h"
#include "Hector/Utils/StateVector.h"

namespace hector::element {
  /// A generic kicker object
  class Kicker : public Element {
  public:
    explicit Kicker(const Type& type, const std::string& name, double spos, double length, double mag_str)
        : Element(type, name, spos, length) {
      setMagneticStrength(mag_str);
    }
  };

  /// Horizontal kicker object builder
  class HorizontalKicker : public Kicker {
  public:
    explicit HorizontalKicker(const std::string& name, double spos, double length, double mag_str)
        : Kicker(anHorizontalKicker, name, spos, length, mag_str) {}

    ElementPtr clone() const override { return ElementPtr(new HorizontalKicker(*this)); }
    /** \note \f$
     * \mathbf{M} = \left(
     * \begin{array}{cccccc}
     * 1 & L & 0 & 0 & 0 & \frac{L}{2} \tan{k}\\
     * 0 & 1 & 0 & 0 & 0 & k\\
     * 0 & 0 & 1 & L & 0 & 0\\
     * 0 & 0 & 0 & 1 & 0 & 0\\
     * 0 & 0 & 0 & 0 & 1 & 0\\
     * 0 & 0 & 0 & 0 & 0 & 1\\
     * \end{array}
     * \right)
     * \f$
     * assuming \f$ k =  k_{0} \cdot \frac{p_{0}}{p_{0} - \mathrm{d}p} \cdot \frac{q_{\mathrm{particle}}}{q_{\mathrm{beam}}} \f$
     */
    Matrix matrix(const LatticeContext& ctx, double eloss, double mp = -1., int qp = 0) const override {
      Matrix mat = driftMatrix(length_);
      if (!ctx.model.kickers)
        return mat;
      const double ke = -fieldStrength(ctx, eloss, mp, qp);
      if (ke == 0.)
        return mat;
      mat(StateVector::X, StateVector::K) = length_ * std::tan(ke) * 0.5;
      mat(StateVector::TX, StateVector::K) = ke;
      return mat;
    }
  };

  /// Vertical kicker object builder
  class VerticalKicker : public Kicker {
  public:
    explicit VerticalKicker(const std::string& name, double spos, double length, double mag_str)
        : Kicker(aVerticalKicker, name, spos, length, mag_str) {}

    ElementPtr clone() const override { return ElementPtr(new VerticalKicker(*this)); }
    /** \note \f$
     * \mathbf{M} = \left(
     * \begin{array}{cccccc}
     * 1 & L & 0 & 0 & 0 & 0\\
     * 0 & 1 & 0 & 0 & 0 & 0\\
     * 0 & 0 & 1 & L & 0 & \frac{L}{2} \tan{k}\\
     * 0 & 0 & 0 & 1 & 0 & k\\
     * 0 & 0 & 0 & 0 & 1 & 0\\
     * 0 & 0 & 0 & 0 & 0 & 1\\
     * \end{array}
     * \right)
     * \f$
     * assuming \f$ k =  k_{0} \cdot \frac{p_{0}}{p_{0} - \mathrm{d}p} \cdot \frac{q_{\mathrm{particle}}}{q_{\mathrm{beam}}} \f$
     */
    Matrix matrix(const LatticeContext& ctx, double eloss, double mp = -1., int qp = 0) const override {
      Matrix mat = driftMatrix(length_);
      if (!ctx.model.kickers)
        return mat;
      const double ke = -fieldStrength(ctx, eloss, mp, qp);
      if (ke == 0.)
        return mat;
      mat(StateVector::Y, StateVector::K) = length_ * std::tan(ke) * 0.5;
      mat(StateVector::TY, StateVector::K) = ke;
      return mat;
    }
  };
}  // namespace hector::element

REGISTER_MAGNETIC_ELEMENT("hkicker", hector::element::HorizontalKicker, "Horizontal kicker (strength in rad)");
REGISTER_MAGNETIC_ELEMENT("vkicker", hector::element::VerticalKicker, "Vertical kicker (strength in rad)");
