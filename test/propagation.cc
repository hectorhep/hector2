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

#include "Hector/Beamline.h"
#include "Hector/Exception.h"
#include "Hector/IO/TwissHandler.h"
#include "Hector/Propagator.h"
#include "Hector/Utils/Test.h"
#include "fixtures.h"

using namespace hector;
using fixtures::shoot;
using fixtures::stoppedBy;

/// \test Propagation of particles through the parsed lattices
int main() {
  H_TEST_EXIT_GUARD;
  Exception::setLoggingThreshold(ExceptionType::fatal);

  //--- synthetic lattice: a 10 m drift, then a 2 m quadrupole (k=0.01 m^-2): focusing in x, defocusing in y
  const io::Twiss synth(fixtures::synthetic, "IP5");
  const Propagator prop(synth.beamline());
  auto part = shoot(1.e-4, 2.e-4, 5.e-6, 6500.);
  H_TEST(stoppedBy(prop, part, 112.).empty(), "nominal particle reaches the end of the beamline");
  const double k = 0.01, omega = 2. * std::sqrt(k);
  const double x0 = 1.e-4 + 10. * 5.e-6, tx0 = 5.e-6, y0 = 2.e-4;
  const auto exit = part.stateVectorAt(12.);
  H_TEST_SET_PRECISION(1.e-9);
  H_TEST_EQUIV(exit.x(), x0 * std::cos(omega) + tx0 * std::sin(omega) / std::sqrt(k), "x at the quadrupole exit");
  H_TEST_EQUIV(exit.y(), y0 * std::cosh(omega), "y at the quadrupole exit");

  //--- apertures
  auto outside = shoot(0.05, 0., 0., 6500.);
  H_TEST_EQUAL(stoppedBy(prop, outside, 112.), "MQ.A.R5", "particle outside the first aperture is stopped there");
  auto inside = shoot(0.035, 0., 0., 6500.);
  H_TEST(stoppedBy(prop, inside, 112.).empty(), "particle inside all apertures goes through");
  const Propagator no_apertures(synth.beamline(), Propagator::Options{false});
  auto ignored = shoot(0.05, 0., 0., 6500.);
  H_TEST(stoppedBy(no_apertures, ignored, 112.).empty(), "apertures ignored on request");

  //--- LHC optics (no apertures): regression on the position and angle at the end of the parsed section
  const io::Twiss lhc(fixtures::lhc, "IP5", 250.);
  const Propagator lhc_prop(lhc.beamline());
  auto crossing = shoot(0., 0., 191.5e-6, 6800.);
  H_TEST(stoppedBy(lhc_prop, crossing, 250.).empty(), "LHC: particle reaches s=250 m");
  const auto end = crossing.stateVectorAt(250.);
  H_TEST_SET_PRECISION(1.e-3 * 0.075921);
  H_TEST_EQUIV(end.x(), -0.075921, "LHC: x at s=250 m");
  H_TEST_SET_PRECISION(1.e-3 * 2.4663e-5);
  H_TEST_EQUIV(end.Tx(), -2.4663e-5, "LHC: Tx at s=250 m");

  H_TEST_SUMMARY();
}
