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

#include <iostream>
#include <sstream>

#include "Hector/Apertures/ApertureFactory.h"
#include "Hector/Beamline.h"
#include "Hector/Elements/ElementsFactory.h"
#include "Hector/Exception.h"
#include "Hector/Utils/Test.h"

using namespace hector;

namespace {
  element::ElementPtr make(const std::string& type, const std::string& name, double s, double length, double k = 0.) {
    return ElementsFactory::get().build(type, name, s, length, k);
  }
  /// Largest absolute difference between two matrices
  double maxDiff(const Matrix& a, const Matrix& b) { return (a - b).cwiseAbs().maxCoeff(); }
}  // namespace

/// \test Beamline content: lookups, misalignments, overlaps and total transfer matrix
int main() {
  H_TEST_EXIT_GUARD;
  Exception::setLoggingThreshold(ExceptionType::fatal);
  H_TEST_SET_PRECISION(1.e-9);

  //--- IP, a quadrupole with an aperture, and a monitor
  auto ip = make("marker", "IP", 0., 0.);
  Beamline bl(30., ip);
  bl.add(ip);
  auto quad = make("hquadrupole", "QUAD1", 10., 2., -0.01);
  quad->setAperture(AperturesFactory::get().build("rectangular", {0.02, 0.03}, TwoVector()));
  bl.add(quad);
  bl.add(make("monitor", "BPM1", 20., 0.));
  H_TEST_EQUAL(bl.numElements(), 3, "number of elements");
  H_TEST_EQUIV(bl.length(), 20., "length: end of the last element");

  //--- lookups
  H_TEST_EQUAL(bl.find("^QUAD").size(), 1, "find: one match");
  H_TEST_EQUAL(bl.find("1$").size(), 2, "find: several matches");
  H_TEST(bl.find("^nothing$").empty(), "find: no match");
  H_TEST_EXCEPT([&] { bl.find("(unbalanced"); }, "find: invalid regular expression");
  H_TEST_EQUAL(bl.get("BPM1")->name(), "BPM1", "get by name");
  H_TEST_EQUAL(bl.get(11.)->name(), "QUAD1", "get by position (inside an element)");

  //--- misalignments are applied to the elements after a given s, and to their apertures
  bl.offsetElementsAfter(5., TwoVector(1.e-3, 2.e-3));
  H_TEST_EQUIV(bl.get("QUAD1")->position().x(), 1.e-3, "offset: element x");
  H_TEST_EQUIV(bl.get("QUAD1")->position().y(), 2.e-3, "offset: element y");
  H_TEST_EQUIV(bl.get("QUAD1")->aperture()->position().x(), 1.e-3, "offset: aperture follows the element");
  H_TEST_EQUIV(bl.get("BPM1")->position().x(), 1.e-3, "offset: later elements");
  H_TEST_EQUIV(bl.get("IP")->position().x(), 0., "offset: earlier elements untouched");
  H_TEST(bl.get("QUAD1")->aperture()->contains(TwoVector(0.0205, 2.e-3)), "offset: moved aperture (inside)");
  H_TEST(!bl.get("QUAD1")->aperture()->contains(TwoVector(-0.0195, 2.e-3)), "offset: moved aperture (outside)");
  bl.tiltElementsAfter(5., TwoVector(1.e-5, -2.e-5));
  H_TEST_EQUIV(bl.get("QUAD1")->angles().x(), 1.e-5, "tilt: element angle");
  H_TEST_EQUIV(bl.get("QUAD1")->angles().y(), -2.e-5, "tilt: element angle");
  H_TEST_EQUIV(bl.get("IP")->angles().x(), 0., "tilt: earlier elements untouched");

  //--- total transfer matrix: product of the element matrices, in the order of the beamline
  const auto seq = Beamline::sequencedBeamline(&bl);
  Matrix expected = Matrix::Identity(6, 6);
  for (const auto& elem : seq->elements())
    expected = expected * elem->matrix(seq->context(), 0.);
  H_TEST_EQUIV(maxDiff(seq->matrix(0.), expected), 0., "total matrix");
  H_TEST_EQUAL(seq->matrix(0.).rows(), 6, "total matrix size");

  //--- overlaps: an element inside another one splits it in two, which keep the original end point
  Beamline overlapping(50.);
  overlapping.add(make("hquadrupole", "Q", 10., 10., -0.01));
  overlapping.add(make("monitor", "B", 14., 2.));
  H_TEST_EQUAL(overlapping.numElements(), 3, "overlap: element split in two");
  H_TEST_EQUAL(overlapping.get("Q/1")->name(), "Q/1", "overlap: first part");
  H_TEST_EQUIV(overlapping.get("Q/1")->length(), 4., "overlap: first part length");
  H_TEST_EQUIV(overlapping.get("Q/2")->s(), 16., "overlap: second part start");
  H_TEST_EQUIV(overlapping.get("Q/2")->s() + overlapping.get("Q/2")->length(), 20., "overlap: second part end");

  Beamline strict(50.);
  strict.setCorrectOverlaps(false);
  strict.add(make("hquadrupole", "Q", 10., 10., -0.01));
  H_TEST_EXCEPT([&] { strict.add(make("monitor", "B", 14., 2.)); }, "overlap: error when corrections are disabled");

  //--- printing
  std::ostringstream os;
  bl.dump(os, false);
  H_TEST(os.str().find("QUAD1") != std::string::npos, "dump: lists the elements");
  H_TEST(os.str().find("drift") == std::string::npos, "dump: hides the drifts on request");

  H_TEST_SUMMARY();
}
