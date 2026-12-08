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

#include "Hector/Apertures/ApertureFactory.h"
#include "Hector/Utils/Test.h"

using namespace hector;

/// \test Aperture shapes: acceptance, limits, and clones
int main() {
  H_TEST_EXIT_GUARD;
  H_TEST_SET_PRECISION(1.e-6);
  const TwoVector centre(0.01, -0.02);
  const auto make = [&](const std::string& name, const std::vector<double>& shape) {
    return AperturesFactory::get().build(name, shape, centre);
  };
  const auto at = [&](double dx, double dy) { return TwoVector(centre.x() + dx, centre.y() + dy); };

  {  // circular: radius 5 cm
    const auto a = make("circular", {0.05});
    H_TEST(a->contains(centre), "circular: centre");
    H_TEST(a->contains(at(0.049, 0.)) && a->contains(at(0., -0.049)), "circular: inside");
    H_TEST(!a->contains(at(0.051, 0.)) && !a->contains(at(0.04, 0.04)), "circular: outside (the corner is out)");
    H_TEST_EQUIV(a->limits().x(), 0.05, "circular: limit x");
    H_TEST_EQUIV(a->limits().y(), 0.05, "circular: limit y");
  }
  {  // elliptic: 5 x 2 cm
    const auto a = make("elliptic", {0.05, 0.02});
    H_TEST(a->contains(at(0.049, 0.)) && !a->contains(at(0.051, 0.)), "elliptic: x axis");
    H_TEST(a->contains(at(0., 0.019)) && !a->contains(at(0., 0.021)), "elliptic: y axis");
    H_TEST(!a->contains(at(0.04, 0.02 * 0.7)), "elliptic: outside the ellipse, inside the bounding box");
    H_TEST_EQUIV(a->limits().y(), 0.02, "elliptic: limit y");
  }
  {  // rectangular: 5 x 2 cm
    const auto a = make("rectangular", {0.05, 0.02});
    H_TEST(a->contains(at(0.049, 0.019)), "rectangular: corner inside");
    H_TEST(!a->contains(at(0.051, 0.)) && !a->contains(at(0., 0.021)), "rectangular: outside");
    H_TEST_EQUIV(a->limits().x(), 0.05, "rectangular: limit x");
  }
  {  // rect-elliptic: rectangle 5 x 4 cm, ellipse 3 x 6 cm
    const auto a = make("rect-elliptic", {0.05, 0.04, 0.03, 0.06});
    H_TEST(a->contains(at(0.02, 0.)), "rect-elliptic: inside both");
    H_TEST(!a->contains(at(0.04, 0.)), "rect-elliptic: outside the ellipse only");
    H_TEST(!a->contains(at(0., 0.05)), "rect-elliptic: outside the rectangle only");
  }
  {  // rect-circular: rectangle 5 x 4 cm, circle of 3 cm
    const auto a = make("rect-circular", {0.05, 0.04, 0.03});
    H_TEST(a->contains(at(0.02, 0.02)), "rect-circular: inside both");
    H_TEST(!a->contains(at(0.035, 0.)), "rect-circular: outside the circle only");
  }
  {  // rect-elliptic: extension is the smallest of the rectangle and ellipse half-sizes, along each axis
    const auto a = make("rect-elliptic", {0.05, 0.04, 0.03, 0.06});
    H_TEST_EQUIV(a->limits().x(), 0.03, "rect-elliptic: limit x (ellipse)");
    H_TEST_EQUIV(a->limits().y(), 0.04, "rect-elliptic: limit y (rectangle)");
    H_TEST(a->contains(at(0.0299, 0.)) && !a->contains(at(0.0301, 0.)), "rect-elliptic: extension reached");
    H_TEST(a->contains(at(0., 0.0399)) && !a->contains(at(0., 0.0401)), "rect-elliptic: extension reached (y)");
    const auto c = make("rect-circular", {0.05, 0.04, 0.03});
    H_TEST_EQUIV(c->limits().x(), 0.03, "rect-circular: limit x");
    H_TEST_EQUIV(c->limits().y(), 0.03, "rect-circular: limit y");
  }
  {  // race-track: corner circles centred at (+-3, +-1) cm, with a 1 cm radius
    const auto a = make("racetrack", {0.03, 0.01, 0.01});
    H_TEST_EQUIV(a->limits().x(), 0.04, "racetrack: limit x");
    H_TEST_EQUIV(a->limits().y(), 0.02, "racetrack: limit y");
    H_TEST(a->contains(at(0.039, 0.)) && !a->contains(at(0.041, 0.)), "racetrack: flat part along x");
    H_TEST(a->contains(at(0.02, 0.019)) && !a->contains(at(0.02, 0.021)), "racetrack: flat part along y");
    H_TEST(a->contains(at(0.03 + 0.007, 0.01 + 0.007)), "racetrack: inside the rounded corner");
    H_TEST(!a->contains(at(0.03 + 0.0075, 0.01 + 0.0075)), "racetrack: outside the rounded corner");
    H_TEST(a->contains(at(-0.03 - 0.007, -0.01 - 0.007)) && !a->contains(at(-0.04, -0.02)), "racetrack: symmetry");
  }
  {  // polygon: right-angled triangle (concave check below)
    const auto tri = make("polygon", {0., 0., 0.04, 0., 0., 0.02});
    H_TEST(tri->contains(at(0.01, 0.005)) && !tri->contains(at(0.03, 0.015)), "polygon: triangle");
    H_TEST(!tri->contains(at(-0.001, 0.005)) && !tri->contains(at(0.01, -0.001)), "polygon: outside the legs");
    H_TEST_EQUIV(tri->limits().x(), 0.04, "polygon: limit x");
    H_TEST_EQUIV(tri->limits().y(), 0.02, "polygon: limit y");
    // octagon: 4 x 3 cm rectangle with 1 cm corner cuts
    const auto oct = make("polygon", {0.04, 0.02, 0.03, 0.03, -0.03, 0.03, -0.04, 0.02, -0.04, -0.02, -0.03, -0.03, 0.03, -0.03, 0.04, -0.02});
    H_TEST(oct->contains(at(0.039, 0.)) && oct->contains(at(0.025, 0.025)), "polygon: octagon, inside");
    H_TEST(!oct->contains(at(0.039, 0.029)) && !oct->contains(at(-0.039, -0.029)), "polygon: octagon, cut corners");
    // concave "L" shape
    const auto ell = make("polygon", {0., 0., 0.04, 0., 0.04, 0.01, 0.01, 0.01, 0.01, 0.04, 0., 0.04});
    H_TEST(ell->contains(at(0.03, 0.005)) && ell->contains(at(0.005, 0.03)), "polygon: concave, both arms");
    H_TEST(!ell->contains(at(0.03, 0.03)), "polygon: concave, notch");
  }
  {  // invalid definitions are refused
    H_TEST_EXCEPT([&] { make("circular", {0.}); }, "circular: null radius");
    H_TEST_EXCEPT([&] { make("rectangular", {0.05, -0.01}); }, "rectangular: negative half-size");
    H_TEST_EXCEPT([&] { make("rect-elliptic", {0.05, 0.04, 0., 0.06}); }, "rect-elliptic: null half-axis");
    H_TEST_EXCEPT([&] { make("racetrack", {0.03, 0.01}); }, "racetrack: missing radius");
    H_TEST_EXCEPT([&] { make("polygon", {0., 0., 1., 1.}); }, "polygon: two vertices");
    H_TEST_EXCEPT([&] { make("polygon", {0., 0., 1., 0., 1.}); }, "polygon: odd number of coordinates");
  }
  {  // clone and position
    const auto a = make("circular", {0.05});
    const auto b = a->clone();
    H_TEST(b.get() != a.get() && b->type() == a->type(), "aperture: clone");
    H_TEST_EQUIV(b->x(), centre.x(), "aperture: position x");
    H_TEST_EQUIV(b->y(), centre.y(), "aperture: position y");
  }

  H_TEST_SUMMARY();
}
