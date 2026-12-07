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

#include "Hector/Elements/Drift.h"
#include "Hector/Elements/Element.h"
#include "Hector/Elements/ElementsFactory.h"
#include "Hector/Exception.h"
#include "Hector/Utils/StateVector.h"

namespace hector::element {
  /// A generic quadrupole object
  class Quadrupole : public Element {
  public:
    explicit Quadrupole(const Type& type, const std::string& name, double spos, double length, double mag_str)
        : Element(type, name, spos, length) {
      setMagneticStrength(mag_str);
    }
  };

  /// Horizontal quadrupole object builder
  class HorizontalQuadrupole : public Quadrupole {
  public:
    explicit HorizontalQuadrupole(const std::string& name, double spos, double length, double mag_str)
        : Quadrupole(anHorizontalQuadrupole, name, spos, length, mag_str) {}

    ElementPtr clone() const override { return ElementPtr(new HorizontalQuadrupole(*this)); }
    /** \note \f$
     * \mathbf{M} = \left(
     * \begin{array}{cccccc}
     * \cos{\omega} & \frac{1}{\sqrt{k}}\sin{\omega} & 0 & 0 & 0 & 0\\
     * -\sqrt{k}\sin{\omega} & \cos{\omega} & 0 & 0 & 0 & 0\\
     * 0 & 0 & \cosh{\omega} & \frac{1}{\sqrt{k}}\sinh{\omega} & 0 & 0\\
     * 0 & 0 & \sqrt{k}\sinh{\omega} & \cosh{\omega} & 0 & 0\\
     * 0 & 0 & 0 & 0 & 1 & 0\\
     * 0 & 0 & 0 & 0 & 0 & 1\\
     * \end{array}
     * \right)
     * \f$
     * assuming \f$ k =  k_{0} \cdot \frac{p_{0}}{p_{0} - \mathrm{d}p} \cdot \frac{q_{\mathrm{part}}}{q_{\mathrm{b}}} \f$ and \f$ \omega \equiv \omega(k,L) = L \sqrt{|k|} \f$
     */
    Matrix matrix(const LatticeContext& ctx, double eloss, double mp = -1., int qp = 0) const override {
      Matrix mat = Drift::genericMatrix(length_);

      const double ke = fieldStrength(ctx, eloss, mp, qp);  // should be negative
      if (ke > 0.)
        throw H_ERROR << "Magnetic strength for horizontal quadrupole " << name_ << " should be negative!\n\t"
                      << "Value = " << ke << ".";
      if (ke == 0.) {  // simple drift matrix
        H_DEBUG << "Quadrupole " << name_ << " has no effect. Treating it as a drift.";
        return mat;
      }

      const double sq_k = sqrt(-ke), inv_sq_k = 1. / sq_k;
      const double omega = sq_k * length_;
      const double s_omega = sin(omega), c_omega = cos(omega), sh_omega = sinh(omega), ch_omega = cosh(omega);

      // Focussing Twiss matrix for the horizontal component
      mat(StateVector::X, StateVector::X) = c_omega;
      mat(StateVector::X, StateVector::TX) = s_omega * inv_sq_k;
      mat(StateVector::TX, StateVector::X) = s_omega * (-sq_k);
      mat(StateVector::TX, StateVector::TX) = c_omega;
      // Defocussing Twiss matrix for the vertical component
      mat(StateVector::Y, StateVector::Y) = ch_omega;
      mat(StateVector::Y, StateVector::TY) = sh_omega * inv_sq_k;
      mat(StateVector::TY, StateVector::Y) = sh_omega * sq_k;
      mat(StateVector::TY, StateVector::TY) = ch_omega;
      return mat;
    }
  };

  /// Vertical quadrupole object builder
  class VerticalQuadrupole : public Quadrupole {
  public:
    explicit VerticalQuadrupole(const std::string& name, double spos, double length, double mag_str)
        : Quadrupole(aVerticalQuadrupole, name, spos, length, mag_str) {}

    ElementPtr clone() const override { return ElementPtr(new VerticalQuadrupole(*this)); }
    /** \note \f$
     * \mathbf{M} = \left(
     * \begin{array}{cccccc}
     * \cosh{\omega} & \frac{1}{\sqrt{k}}\sinh{\omega} & 0 & 0 & 0 & 0\\
     * \sqrt{k}\sinh{\omega} & \cosh{\omega} & 0 & 0 & 0 & 0\\
     * 0 & 0 & \cos{\omega} & \frac{1}{\sqrt{k}}\sin{\omega} & 0 & 0\\
     * 0 & 0 & -\sqrt{k}\sin{\omega} & \cos{\omega} & 0 & 0\\
     * 0 & 0 & 0 & 0 & 1 & 0\\
     * 0 & 0 & 0 & 0 & 0 & 1\\
     * \end{array}
     * \right)
     * \f$
     * assuming \f$ k =  k_{0} \cdot \frac{p_{0}}{p_{0} - \mathrm{d}p} \cdot \frac{q_{\mathrm{part}}}{q_{\mathrm{b}}} \f$ and \f$ \omega \equiv \omega(k,l) = L \sqrt{|k|} \f$
     */
    Matrix matrix(const LatticeContext& ctx, double eloss, double mp = -1., int qp = 0) const override {
      Matrix mat = Drift::genericMatrix(length_);

      const double ke = fieldStrength(ctx, eloss, mp, qp);
      if (ke < 0.)
        throw H_ERROR << "Magnetic strength for vertical quadrupole " << name_ << " should be positive!\n\t"
                      << "Value = " << ke << ".";
      if (ke == 0.) {  // simple drift matrix
        H_DEBUG << "Quadrupole " << name_ << " has no effect. Treating it as a drift.";
        return mat;
      }

      const double sq_k = sqrt(ke), inv_sq_k = 1. / sq_k;
      const double omega = sq_k * length_;
      const double s_omega = sin(omega), c_omega = cos(omega), sh_omega = sinh(omega), ch_omega = cosh(omega);

      // Defocussing Twiss matrix for the horizontal component
      mat(StateVector::X, StateVector::X) = ch_omega;
      mat(StateVector::X, StateVector::TX) = sh_omega * inv_sq_k;
      mat(StateVector::TX, StateVector::X) = sh_omega * sq_k;
      mat(StateVector::TX, StateVector::TX) = ch_omega;
      // Focussing Twiss matrix for the vertical component
      mat(StateVector::Y, StateVector::Y) = c_omega;
      mat(StateVector::Y, StateVector::TY) = s_omega * inv_sq_k;
      mat(StateVector::TY, StateVector::Y) = s_omega * (-sq_k);
      mat(StateVector::TY, StateVector::TY) = c_omega;
      return mat;
    }
  };
}  // namespace hector::element
REGISTER_MAGNETIC_ELEMENT("hquadrupole",
                          hector::element::HorizontalQuadrupole,
                          "Horizontally focusing quadrupole (strength < 0)");
REGISTER_MAGNETIC_ELEMENT("vquadrupole",
                          hector::element::VerticalQuadrupole,
                          "Vertically focusing quadrupole (strength < 0)");
