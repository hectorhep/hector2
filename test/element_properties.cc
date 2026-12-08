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

#include <sstream>
#include <vector>

#include "Hector/Apertures/ApertureFactory.h"
#include "Hector/Elements/ElementsFactory.h"
#include "Hector/Exception.h"
#include "Hector/Utils/Test.h"

using namespace hector;

namespace {
  template <typename T>
  std::string str(const T& obj) {
    std::ostringstream os;
    os << obj;
    return os.str();
  }
}  // namespace

/// \test Properties, comparison and printing of elements and apertures
int main() {
  H_TEST_EXIT_GUARD;
  Exception::setLoggingThreshold(ExceptionType::fatal);

  //--- every element type has its own printable name
  const std::vector<element::Type> element_types = {element::aMarker,
                                                    element::aDrift,
                                                    element::aMonitor,
                                                    element::aRectangularDipole,
                                                    element::aSectorDipole,
                                                    element::aVerticalQuadrupole,
                                                    element::anHorizontalQuadrupole,
                                                    element::aVerticalKicker,
                                                    element::anHorizontalKicker,
                                                    element::aCollimator,
                                                    element::anInstrument};
  std::vector<std::string> names;
  for (const auto& type : element_types) {
    const auto name = str(type);
    H_TEST(!name.empty(), "element type " + std::to_string((int)type) + " has a name");
    H_TEST(std::find(names.begin(), names.end(), name) == names.end(), "element type name \"" + name + "\" is unique");
    names.emplace_back(name);
  }
  const std::vector<aperture::Type> aperture_types = {aperture::aRectangularAperture,
                                                      aperture::anEllipticAperture,
                                                      aperture::aCircularAperture,
                                                      aperture::aRectEllipticAperture,
                                                      aperture::aRectCircularAperture};
  names.clear();
  for (const auto& type : aperture_types) {
    const auto name = str(type);
    H_TEST(!name.empty(), "aperture type " + std::to_string((int)type) + " has a name");
    H_TEST(std::find(names.begin(), names.end(), name) == names.end(), "aperture type name \"" + name + "\" is unique");
    names.emplace_back(name);
  }

  //--- elements: comparison, copies and printing
  auto quad = ElementsFactory::get().build("hquadrupole", "Q1", 10., 2., -0.01);
  quad->setAperture(AperturesFactory::get().build("rectangular", {0.02, 0.03}, TwoVector()));
  auto same = ElementsFactory::get().build("hquadrupole", "Q1", 10., 2., -0.01);
  same->setAperture(AperturesFactory::get().build("rectangular", {0.02, 0.03}, TwoVector()));
  H_TEST(*quad == *same, "identical elements are equal");
  same->setName("Q2");
  H_TEST(!(*quad == *same), "elements with different names differ");
  const auto clone = quad->clone();
  H_TEST(*clone == *quad, "clone is equal to the original");
  clone->setName("Q3");
  clone->setLength(3.);
  H_TEST_EQUAL(quad->name(), "Q1", "renaming a clone does not rename the original");
  H_TEST_EQUAL(quad->length(), 2., "resizing a clone does not resize the original");

  const auto text = str(*quad);
  H_TEST(text.find("Q1") != std::string::npos, "printing: element name");
  H_TEST(text.find("aperture") != std::string::npos, "printing: aperture");
  H_TEST(str(*ElementsFactory::get().build("drift", "D", 0., 1., 0.)).find("no aperture") != std::string::npos,
         "printing: no aperture");
  H_TEST_EQUAL(quad->typeName(), str(quad->type()), "type name");

  //--- apertures: comparison, geometry and printing
  const auto circle = AperturesFactory::get().build("circular", {0.05}, TwoVector(0.01, 0.));
  const auto same_circle = AperturesFactory::get().build("circular", {0.05}, TwoVector(0.01, 0.));
  const auto other_circle = AperturesFactory::get().build("circular", {0.06}, TwoVector(0.01, 0.));
  H_TEST(*circle == *same_circle, "identical apertures are equal");
  H_TEST(*circle != *other_circle, "apertures with another radius differ");
  H_TEST(*circle != *AperturesFactory::get().build("circular", {0.05}, TwoVector()),
         "apertures with another position differ");
  H_TEST_EQUAL(circle->typeName(), str(circle->type()), "aperture type name");
  H_TEST(str(*circle).find("center at") != std::string::npos, "printing: aperture centre");

  H_TEST_SET_PRECISION(1.e-9);
  circle->offset(TwoVector(0.02, -0.01));
  H_TEST_EQUIV(circle->position().x(), 0.03, "offset: horizontal position");
  H_TEST_EQUIV(circle->position().y(), -0.01, "offset: vertical position");
  H_TEST(circle->contains(TwoVector(0.03 + 0.049, -0.01)), "offset: inside the moved aperture");
  H_TEST(!circle->contains(TwoVector(0.03 + 0.051, -0.01)), "offset: outside the moved aperture");
  H_TEST_EQUIV(circle->limits().x(), 0.05, "limits: half-width");

  //--- shapes with the wrong number of parameters are refused
  H_TEST_EXCEPT([] { AperturesFactory::get().build("circular", {}, TwoVector()); }, "circular: no radius");
  H_TEST_EXCEPT([] { AperturesFactory::get().build("elliptic", {0.05}, TwoVector()); }, "elliptic: one parameter");
  H_TEST_EXCEPT([] { AperturesFactory::get().build("rect-circular", {0.05, 0.02}, TwoVector()); },
                "rect-circular: two parameters");

  H_TEST_SUMMARY();
}
