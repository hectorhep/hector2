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

#include "Hector/Elements/ElementsFactory.h"
#include "Hector/Reference.h"
#include "Hector/Utils/StateVector.h"
#include "Hector/Utils/Test.h"

using namespace hector;

namespace {
  /// Determinant of the 2x2 block (u, u') of a transfer matrix: it must be 1, as the transport is symplectic
  double det(const Matrix& m, int u, int du) { return m(u, u) * m(du, du) - m(u, du) * m(du, u); }

  ElementsFactory::Ptr build(const std::string& type, double length, double strength) {
    return ElementsFactory::get().build(type, "elem", 0., length, strength);
  }
}  // namespace

/// \test Transfer matrices of the elements
int main() {
  H_TEST_EXIT_GUARD;
  H_TEST_SET_PRECISION(1.e-5);  // the transfer matrices are in single precision
  const double L = 2.5;
  LatticeContext ctx;  // default beam: 6.5 TeV protons, dipoles bending, kickers off

  //--- drift-like elements
  for (const std::string type : {"drift", "marker", "monitor", "instrument", "collimator"}) {
    const auto m = build(type, L, 0.)->matrix(ctx, 0.);
    H_TEST_EQUIV(m(StateVector::X, StateVector::TX), L, type + ": x-tx coupling");
    H_TEST_EQUIV(m(StateVector::Y, StateVector::TY), L, type + ": y-ty coupling");
    H_TEST_EQUIV(m.trace(), 6., type + ": identity diagonal");
    H_TEST_EQUIV(m(StateVector::TX, StateVector::X), 0., type + ": no focusing");
  }
  H_TEST_EQUIV(element::driftMatrix(L)(StateVector::X, StateVector::TX), L, "shared drift matrix");

  //--- quadrupoles
  {
    const double k = 0.01, omega = L * std::sqrt(k);
    const auto h = build("hquadrupole", L, -k)->matrix(ctx, 0.);
    H_TEST_EQUIV(h(StateVector::X, StateVector::X), std::cos(omega), "hquad: horizontal focusing (cos)");
    H_TEST_EQUIV(h(StateVector::X, StateVector::TX), std::sin(omega) / std::sqrt(k), "hquad: x-tx coupling");
    H_TEST_EQUIV(h(StateVector::TX, StateVector::X), -std::sqrt(k) * std::sin(omega), "hquad: tx-x kick");
    H_TEST_EQUIV(h(StateVector::Y, StateVector::Y), std::cosh(omega), "hquad: vertical defocusing (cosh)");
    H_TEST_EQUIV(det(h, StateVector::X, StateVector::TX), 1., "hquad: x block symplectic");
    H_TEST_EQUIV(det(h, StateVector::Y, StateVector::TY), 1., "hquad: y block symplectic");

    const auto v = build("vquadrupole", L, k)->matrix(ctx, 0.);
    H_TEST_EQUIV(v(StateVector::Y, StateVector::Y), std::cos(omega), "vquad: vertical focusing");
    H_TEST_EQUIV(v(StateVector::X, StateVector::X), std::cosh(omega), "vquad: horizontal defocusing");
    H_TEST_EQUIV(det(v, StateVector::Y, StateVector::TY), 1., "vquad: y block symplectic");

    // thin lens limit: M(tx, x) -> -k L
    const auto thin = build("hquadrupole", 1.e-4, -k)->matrix(ctx, 0.);
    H_TEST_EQUIV(thin(StateVector::TX, StateVector::X), -k * 1.e-4, "hquad: thin-lens limit");

    // no field: simple drift
    H_TEST_EQUIV(build("hquadrupole", L, 0.)->matrix(ctx, 0.)(StateVector::X, StateVector::TX), L, "hquad: zero field");
    // wrong sign of the strength for the focusing plane
    H_TEST_EXCEPT([&] { build("hquadrupole", L, +k)->matrix(ctx, 0.); }, "hquad: positive strength rejected");
    H_TEST_EXCEPT([&] { build("vquadrupole", L, -k)->matrix(ctx, 0.); }, "vquad: negative strength rejected");

    // a particle of opposite charge sees the opposite field, a lower-energy one a stronger field
    const auto quad = build("hquadrupole", L, -k);
    H_TEST_EQUIV(quad->fieldStrength(ctx, 0., -1., -1), +k, "field strength: charge reversal");
    H_TEST(std::fabs(quad->fieldStrength(ctx, 500.)) > k, "field strength: momentum loss increases the field");
    H_TEST_EXCEPT([&] { quad->fieldStrength(ctx, -1.); }, "field strength: invalid energy loss");
  }

  //--- dipoles
  for (const std::string type : {"rdipole", "sdipole"}) {
    const double k = 1.e-3, theta = k * L;  // 1/radius
    const auto dip = build(type, L, k);
    ctx.model.dipoles = false;
    H_TEST_EQUIV(dip->matrix(ctx, 0.)(StateVector::X, StateVector::TX), L, type + ": bending off gives a drift");
    ctx.model.dipoles = true;
    ctx.model.relative_energy = false;
    const auto m = dip->matrix(ctx, 0.);
    H_TEST_EQUIV(m(StateVector::X, StateVector::X), std::cos(theta), type + ": cos(theta)");
    H_TEST_EQUIV(m(StateVector::X, StateVector::TX), std::sin(theta) / k, type + ": radius * sin(theta)");
    H_TEST_EQUIV(det(m, StateVector::X, StateVector::TX), 1., type + ": x block symplectic");
    ctx.model.relative_energy = true;
    H_TEST(dip->matrix(ctx, 0.)(StateVector::X, StateVector::E) > 0., type + ": dispersion generated");
    H_TEST_EQUIV(build(type, L, 0.)->matrix(ctx, 0.)(StateVector::X, StateVector::TX), L, type + ": zero field");
  }

  //--- kickers
  {
    const double kick = 1.e-4;
    const auto hk = build("hkicker", L, kick);
    H_TEST_EQUIV(hk->matrix(ctx, 0.)(StateVector::TX, StateVector::K), 0., "hkicker: disabled by default");
    ctx.model.kickers = true;
    const auto m = hk->matrix(ctx, 0.);
    H_TEST_EQUIV(m(StateVector::TX, StateVector::K), -kick, "hkicker: angular kick");
    H_TEST_EQUIV(m(StateVector::X, StateVector::K), -L * std::tan(kick) * 0.5, "hkicker: position shift");
    H_TEST_EQUIV(m(StateVector::TY, StateVector::K), 0., "hkicker: no vertical kick");
    const auto mv = build("vkicker", L, kick)->matrix(ctx, 0.);
    H_TEST_EQUIV(mv(StateVector::TY, StateVector::K), -kick, "vkicker: angular kick");
    H_TEST_EQUIV(mv(StateVector::TX, StateVector::K), 0., "vkicker: no horizontal kick");
  }

  //--- clones
  {
    const auto quad = build("vquadrupole", L, 0.01);
    const auto clone = quad->clone();
    H_TEST(clone->type() == quad->type() && clone->length() == L && clone->magneticStrength() == 0.01, "clone");
    H_TEST(clone.get() != quad.get(), "clone is a distinct object");
  }

  H_TEST_SUMMARY();
}
