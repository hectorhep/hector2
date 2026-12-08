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
  {  // clone and position
    const auto a = make("circular", {0.05});
    const auto b = a->clone();
    H_TEST(b.get() != a.get() && b->type() == a->type(), "aperture: clone");
    H_TEST_EQUIV(b->x(), centre.x(), "aperture: position x");
    H_TEST_EQUIV(b->y(), centre.y(), "aperture: position y");
  }

  H_TEST_SUMMARY();
}
