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

#include <cstdio>
#include <filesystem>

#include "Hector/Beamline.h"
#include "Hector/Exception.h"
#include "Hector/IO/BeamlineFactory.h"
#include "Hector/IO/HBLFileHandler.h"
#include "Hector/IO/TwissHandler.h"
#include "Hector/Utils/Test.h"
#include "fixtures.h"

using namespace hector;

/// \test HBL file round trip, and construction of beamlines through the builders factory
int main() {
  H_TEST_EXIT_GUARD;
  Exception::setLoggingThreshold(ExceptionType::fatal);

  const io::Twiss twiss(fixtures::synthetic, "IP5");
  const auto* original = twiss.beamline();
  const auto path = (std::filesystem::temp_directory_path() / "hector_test_hbl.hbl").string();

  io::HBL::write(original, path);
  const io::HBL hbl(path);
  const auto* read = hbl.beamline();
  H_TEST_EQUAL(read->numElements(), original->numElements(), "number of elements");
  H_TEST_EQUIV(read->reference().energy, 6500., "reference energy");
  H_TEST_SET_PRECISION(1.e-5);
  for (const auto& elem : original->elements()) {
    const auto other = read->get(elem->name());
    H_TEST(other != nullptr, "element " + elem->name() + " found");
    if (!other)
      continue;
    H_TEST(other->type() == elem->type(), "type of " + elem->name());
    H_TEST_EQUIV(other->s(), elem->s(), "position of " + elem->name());
    H_TEST_EQUIV(other->length(), elem->length(), "length of " + elem->name());
    H_TEST_EQUIV(other->magneticStrength(), elem->magneticStrength(), "strength of " + elem->name());
    H_TEST_EQUAL(other->aperture() != nullptr, elem->aperture() != nullptr, "aperture of " + elem->name());
  }

  //--- the same beamlines through the builders
  const auto from_hbl = BeamlinesFactory::get().build("hbl", path, "", LatticeContext());
  H_TEST_EQUAL(from_hbl->numElements(), original->numElements(), "HBL builder");
  const auto from_twiss = BeamlinesFactory::get().build("twiss", fixtures::synthetic, "IP5", LatticeContext());
  H_TEST_EQUAL(from_twiss->numElements(), original->numElements(), "Twiss builder");
  std::remove(path.c_str());

  H_TEST_EXCEPT([] { io::HBL("/nonexistent/beamline.hbl"); }, "missing file");

  H_TEST_SUMMARY();
}
