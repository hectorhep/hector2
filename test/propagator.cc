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

#include "Hector/Apertures/ApertureFactory.h"
#include "Hector/Beamline.h"
#include "Hector/Elements/ElementsFactory.h"
#include "Hector/Exception.h"
#include "Hector/Propagator.h"
#include "Hector/Utils/Test.h"
#include "fixtures.h"

using namespace hector;
using fixtures::shoot;
using fixtures::stoppedBy;

namespace {
  element::ElementPtr make(const std::string& type, const std::string& name, double s, double length, double k = 0.) {
    return ElementsFactory::get().build(type, name, s, length, k);
  }
}  // namespace

/// \test Propagation of a particle (or a collection of them) through a hand-made beamline
int main() {
  H_TEST_EXIT_GUARD;
  Exception::setLoggingThreshold(ExceptionType::fatal);

  //--- IP, 10 m drift, 2 m quadrupole with a +-2 cm aperture, 8 m drift, monitor
  auto ip = make("marker", "IP", 0., 0.);
  Beamline raw(30., ip);
  raw.add(ip);
  auto quad = make("hquadrupole", "Q1", 10., 2., -0.01);
  quad->setAperture(AperturesFactory::get().build("rectangular", {0.02, 0.02}, TwoVector()));
  raw.add(quad);
  raw.add(make("monitor", "BPM", 20., 0.));
  const auto bl = Beamline::sequencedBeamline(raw);
  const Propagator prop(bl.get());

  //--- free flight through the drifts, and the first aperture
  auto part = shoot(1.e-3, 0., 1.e-4, 6500.);
  H_TEST(stoppedBy(prop, part, 20.).empty(), "particle inside the aperture goes through");
  H_TEST_SET_PRECISION(1.e-9);

  // stopped() inspects the trajectory of a particle, which must first be propagated (here, ignoring the apertures)
  auto lost = shoot(0.05, 0., 0., 6500.);
  H_TEST_EQUAL(stoppedBy(prop, lost, 20.), "Q1", "particle outside the aperture is stopped");
  auto crossing = shoot(0.05, 0., 0., 6500.);
  const Propagator transparent(bl.get(), Propagator::Options{false});
  H_TEST(stoppedBy(transparent, crossing, 20.).empty(), "apertures can be ignored");
  H_TEST(prop.stopped(crossing, 20.), "stopped(): trajectory outside the aperture");
  H_TEST(!prop.stopped(part, 20.), "stopped(): particle inside the aperture");
  H_TEST(!prop.stopped(part, 5.), "stopped(): limited to the beginning of the beamline");

  //--- limit of the propagation: nothing is computed after s_max
  auto short_range = shoot(1.e-3, 0., 1.e-4, 6500.);
  H_TEST(stoppedBy(prop, short_range, 8.).empty(), "propagation stopped before the first element");
  H_TEST(short_range.lastS() <= 10., "no position stored after s_max");

  //--- a collection of particles is propagated in place
  Particles parts = {shoot(1.e-3, 0., 0., 6500.), shoot(-1.e-3, 0., 0., 6500.), shoot(1.e-3, 0., 0., 6500.)};
  prop.propagate(parts, 20.);
  for (const auto& p : parts)
    H_TEST(p.lastS() >= 12., "collection: particle propagated through the quadrupole");
  H_TEST_EQUIV(
      parts.at(0).stateVectorAt(20.).x(), -parts.at(1).stateVectorAt(20.).x(), "collection: symmetry of the optics");
  H_TEST_EQUIV(parts.at(0).stateVectorAt(20.).x(), parts.at(2).stateVectorAt(20.).x(), "collection: reproducibility");

  //--- a beamline too short to propagate through is left alone
  Beamline tiny(10., ip);
  tiny.add(ip);
  const Propagator tiny_prop(&tiny);
  auto untouched = shoot(1.e-3, 0., 1.e-4, 6500.);
  tiny_prop.propagate(untouched, 10.);
  H_TEST_EQUAL(untouched.lastS(), 0., "beamline with a single element: nothing to propagate through");

  H_TEST_SUMMARY();
}
