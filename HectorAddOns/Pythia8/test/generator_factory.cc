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

#include <Hector/Utils/ParticleGenerator.h>
#include <Hector/Utils/Test.h>

#include <iostream>
#include <typeinfo>

#include "HectorAddOns/Pythia8/Pythia8Generator.h"

using namespace hector;

/// \test The Pythia8 generator is registered in the generators factory when its add-on is built
int main() {
  H_TEST_EXIT_GUARD;
  // the type reference keeps the add-on library from being dropped by the linker (--as-needed), which
  // would also drop its registration; applications otherwise load it with hector::loadLibrary
  (void)typeid(Pythia8Generator);

  H_TEST(GeneratorsFactory::get().has("pythia8"), "pythia8 generator registered");
  H_TEST(!GeneratorsFactory::get().describe("pythia8").empty(), "pythia8 generator description");

  const Reference ref{6500., 0.938272046, 1};
  const std::vector<std::string> commands{"Next:numberShowEvent = 0",
                                          "SoftQCD:singleDiffractive = on",
                                          "Print:quiet = on",
                                          "Random:setSeed = on",
                                          "Random:seed = 42"};
  try {
    const auto gen = GeneratorsFactory::get().build("pythia8", ref, commands);
    const auto evt = gen->generate();
    H_TEST(!evt.empty(), "pythia8: event generated through the factory");
  } catch (const Exception& e) {
    e.dump(std::cerr);
    H_TEST(false, "pythia8: event generated through the factory");
  }
  H_TEST_EXCEPT([&] { GeneratorsFactory::get().build("pythia8", ref, {"Not:aSetting = on"}); },
                "pythia8: invalid command");

  H_TEST_SUMMARY();
}
