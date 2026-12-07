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
#include "Hector/Elements/ElementFwd.h"
#include "Hector/Elements/ElementsFactory.h"
#include "Hector/Exception.h"
#include "Hector/Utils/StateVector.h"

namespace hector::element {
  /// A generic dipole object
  class Dipole : public Element {
  public:
    explicit Dipole(const Type& type, const std::string& name, double spos, double length, double mag_str)
        : Element(type, name, spos, length) {
      setMagneticStrength(mag_str);
    }
  };

  /// Rectangular dipole object builder
  class RectangularDipole : public Dipole {
  public:
    explicit RectangularDipole(const std::string& name, double spos, double length, double mag_str)
        : Dipole(aRectangularDipole, name, spos, length, mag_str) {}

    ElementPtr clone() const override { return std::make_shared<RectangularDipole>(*this); }
    /** \note \f$
     * \mathbf{M} = \left(
     * \begin{array}{cccccc}
     * \cos{\theta} & r \sin{\theta} & 0 & 0 & \frac{2r}{E_{\mathrm{b}}} \sin^2{\frac{\theta}{2}} & 0\\
     * \frac{-1}{r} \sin{\theta} & \cos{\theta} & 0 & 0 & \frac{1}{E_{\mathrm{b}}}\sin{\theta} & 0\\
     * 0 & 0 & 1 & L & 0 & 0\\
     * 0 & 0 & 0 & 1 & 0 & 0\\
     * 0 & 0 & 0 & 0 & 1 &0\\
     * 0 & 0 & 0 & 0 & 0 & 1\\
     * \end{array}
     * \right)
     * \f$
     * assuming \f$\theta = {L\over r}\f$, \f$ {1\over r} \equiv k = k_{0} \cdot \frac{p_{0}}{p_{0} - \mathrm{d}p} \cdot \frac{q_{\mathrm{part}}}{q_{\mathrm{b}}} \f$, and \f$ E_{\mathrm{b}}\f$ = 7000 GeV.
     */
    /// \note Numerical sensitivity (~\f$10^{-8}\f$ relative precision on a 64-bit Intel machine) expected with \f$ \frac{r}{E_{\mathrm{b}}} \left(1-\cos{\theta}\right)\f$.
    ///  Using \f$ \cos{2x} = 1-2\sin^{2}{x} \f$ to transform this term (see the variable called "simp")
    Matrix matrix(const LatticeContext& ctx, double eloss, double mp = -1., int qp = 0) const override {
      Matrix mat = Drift::genericMatrix(length_);

      if (!ctx.model.dipoles)
        return mat;

      const double ke = fieldStrength(ctx, eloss, mp, qp);
      if (ke == 0.) {  // simple drift matrix
        H_DEBUG << "Rectangular dipole " << name_ << " has no effect. Treating it as a drift.";
        return mat;
      }

      const double radius = 1. / ke;
      const double theta = length_ * ke, s_theta = sin(theta), c_theta = cos(theta);
      //std::cout << name_ << "|" << eloss << "|" << radius << "|" << ke << "|" << theta << "|" << s_theta << "|" << c_theta << std::endl;
      const double inv_energy = 1. / ctx.reference.energy;
      // numerically stable version of ( r/E₀ )*( 1-cos θ )
      const double simp = 2. * radius * pow(sin(theta * 0.5), 2) * inv_energy;

      mat(StateVector::X, StateVector::X) = c_theta;
      mat(StateVector::X, StateVector::TX) = s_theta * radius;
      mat(StateVector::TX, StateVector::X) = s_theta * (-ke);
      mat(StateVector::TX, StateVector::TX) = c_theta;
      mat(StateVector::X, StateVector::E) = simp;
      mat(StateVector::TX, StateVector::E) = s_theta * inv_energy;

      if (ctx.model.relative_energy) {
        Matrix ef_matrix = Matrix::Identity(6, 6);
        const double t_theta_half_ke = ke * tan(theta * 0.5);
        ef_matrix(StateVector::TX, StateVector::X) = +t_theta_half_ke;
        ef_matrix(StateVector::TY, StateVector::Y) = -t_theta_half_ke;
        return ef_matrix * mat * ef_matrix;
      }

      return mat;
    }
  };

  /// Sector dipole object builder
  class SectorDipole : public Dipole {
  public:
    explicit SectorDipole(const std::string& name, double spos, double length, double mag_str)
        : Dipole(aSectorDipole, name, spos, length, mag_str) {}

    ElementPtr clone() const override { return std::make_shared<SectorDipole>(*this); }

    /// \note Matrix depends if the bending is on or off.
    /** \note \f$
     * \mathbf{M}_{\mathrm{no~bend.}} = \left(
     * \begin{array}{cccccc}
     * \cos{\theta} & r \sin{\theta} & 0 & 0 & 0 & 0\\
     * \frac{-1}{r} \sin{\theta} & \cos{\theta} & 0 & 0 & 0 & 0\\
     * 0 & 0 & 1 & L & 0 & 0\\
     * 0 & 0 & 0 & 1 & 0 & 0\\
     * 0 & 0 & 0 & 0 & 1 & 0\\
     * 0 & 0 & 0 & 0 & 0 & 1\\
     * \end{array}
     * \right),
     * \f$\f$
     * \mathbf{M}_{\mathrm{bend.}} = \left(
     * \begin{array}{cccccc}
     * \cos{\theta} & r \sin{\theta} & 0 & 0 & \frac{2r}{E_{\mathrm{b}}} \sin^2{\frac{\theta}{2}} & 0\\
     * \frac{-1}{r} \sin{\theta} & \cos{\theta} & 0 & 0 & \frac{1}{E_{\mathrm{b}}} \sin{\theta} & 0\\
     * 0 & 0 & 1 & L & 0 &0\\
     * 0 & 0 & 0 & 1 & 0 &0\\
     * 0 & 0 & 0 & 0 & 1 & 0\\
     * 0 & 0 & 0 & 0 & 0 & 1\\
     * \end{array}
     * \right)
     * \f$
     * assuming \f$\theta = {L\over r}\f$, \f$ {1\over r} \equiv k =  k_{0} \cdot \frac{p_{0}}{p_{0} - \mathrm{d}p} \cdot \frac{q_{\mathrm{part}}}{q_{\mathrm{b}}} \f$
     */
    Matrix matrix(const LatticeContext& ctx, double eloss, double mp = -1., int qp = 0) const override {
      Matrix mat = Drift::genericMatrix(length_);
      if (!ctx.model.dipoles)
        return mat;

      const double ke = fieldStrength(ctx, eloss, mp, qp);
      if (ke == 0.) {  // simple drift matrix
        H_DEBUG << "Sector dipole " << name_ << " has no effect. Treating it as a drift.";
        return mat;
      }

      const double radius = 1. / ke;
      const double theta = length_ * ke, s_theta = sin(theta), c_theta = cos(theta);
      const double inv_energy = 1. / ctx.reference.energy;

      mat(StateVector::X, StateVector::X) = c_theta;
      mat(StateVector::X, StateVector::TX) = s_theta * radius;
      mat(StateVector::TX, StateVector::X) = s_theta * (-ke);
      mat(StateVector::TX, StateVector::TX) = c_theta;
      if (ctx.model.relative_energy) {
        const double simp = 2. * radius * pow(sin(theta * 0.5), 2) * inv_energy;
        // numerically stable version of ( r/E₀ )*( 1-cos θ )
        mat(StateVector::X, StateVector::E) = simp;
        mat(StateVector::TX, StateVector::E) = s_theta * inv_energy;
      }
      return mat;
    }
  };
}  // namespace hector::element
REGISTER_MAGNETIC_ELEMENT("rdipole", hector::element::RectangularDipole, "Rectangular dipole");
REGISTER_MAGNETIC_ELEMENT("sdipole", hector::element::SectorDipole, "Sector dipole");
