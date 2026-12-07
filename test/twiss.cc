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

#include "Hector/Beamline.h"
#include "Hector/Exception.h"
#include "Hector/IO/TwissHandler.h"
#include "Hector/Utils/Test.h"
#include "fixtures.h"

using namespace hector;

/// \test Parsing of Twiss files: MAD-X-like (synthetic lattice) and Xsuite-like (LHC) flavours
int main() {
  H_TEST_EXIT_GUARD;
  Exception::setLoggingThreshold(ExceptionType::fatal);  // keep the logs of the checked failures quiet
  H_TEST_SET_PRECISION(1.e-3);

  //--- MAD-X-like table: the elements before the IP are dropped, and positions are relative to the IP
  io::Twiss synth(fixtures::synthetic, "IP5");
  H_TEST_EQUIV(synth.context().reference.energy, 6500., "synthetic: reference energy from the header");

  const std::vector<std::string> names = {"IP5", "MQ.A.R5", "MQ.B.R5", "MB.A.R5", "MCBH.R5", "BPM.R5", "MQ.C.R5", "MQ.D.R5"};
  const std::vector<element::Type> types = {element::aMarker,
                                            element::anHorizontalQuadrupole,
                                            element::aVerticalQuadrupole,
                                            element::aSectorDipole,
                                            element::anHorizontalKicker,
                                            element::aMonitor,
                                            element::anHorizontalQuadrupole,
                                            element::aVerticalQuadrupole};
  const std::vector<double> positions = {0., 10., 30., 50., 60., 80., 90., 110.};
  std::vector<element::ElementPtr> elems;  // non-drift elements
  for (const auto& elem : synth.rawBeamline()->elements())
    if (elem->type() != element::aDrift)
      elems.emplace_back(elem);
  H_TEST_EQUAL(elems.size(), names.size(), "synthetic: number of elements");
  for (size_t i = 0; i < std::min(elems.size(), names.size()); ++i) {
    H_TEST_EQUAL(elems.at(i)->name(), names.at(i), "synthetic: name of element " + std::to_string(i));
    H_TEST(elems.at(i)->type() == types.at(i), "synthetic: type of " + names.at(i));
    H_TEST_EQUIV(elems.at(i)->s(), positions.at(i), "synthetic: position of " + names.at(i));
  }
  const auto quad = synth.beamline()->get("MQ.A.R5");
  H_TEST_EQUIV(quad->magneticStrength(), -0.01, "synthetic: quadrupole strength (-k1l/l)");
  H_TEST(quad->aperture() != nullptr && quad->aperture()->type() == aperture::aRectangularAperture,
         "synthetic: quadrupole aperture");
  H_TEST(synth.beamline()->numElements() > synth.rawBeamline()->numElements(), "synthetic: drifts fill the gaps");

  //--- failures
  H_TEST_EXCEPT([] { io::Twiss("/nonexistent/twiss.tfs", "IP5"); }, "missing file");
  H_TEST_EXCEPT([] { io::Twiss(fixtures::synthetic, "IP9"); }, "unknown interaction point");

  //--- Xsuite-like table (energy in eV, no apertures)
  io::Twiss lhc(fixtures::lhc, "IP5", 250.);
  H_TEST_EQUIV(lhc.context().reference.energy, 6800., "LHC: reference energy from the header");
  H_TEST_EQUAL(lhc.rawBeamline()->numElements(), 17, "LHC: number of elements");
  H_TEST_EQUAL(lhc.beamline()->numElements(), 33, "LHC: number of elements with drifts");
  H_TEST_EQUAL(lhc.rawBeamline()->elements().front()->name(), "ip5", "LHC: first element");
  const auto triplet = lhc.beamline()->get("mqxa.1r5/b1");
  H_TEST(triplet->type() == element::aVerticalQuadrupole, "LHC: triplet quadrupole type");
  H_TEST_EQUIV(triplet->s(), 22.965, "LHC: triplet quadrupole position");
  H_TEST_EQUIV(triplet->length(), 6.37, "LHC: triplet quadrupole length");

  H_TEST_SUMMARY();
}
