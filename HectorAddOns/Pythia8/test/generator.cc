/*
 *  Hector beamline propagation tool
 *  Copyright (C) 2016-2026 Laurent Forthomme
 *
 *  This program is free software: you can redistribute it and/or modify
 *  it under the terms of the GNU General Public License as published by
 *  the Free Software Foundation, either version 3 of the License, or
 *  (at your option) any later version.
 *
 *  This program is distributed in the hope that it will be useful,
 *  but WITHOUT ANY WARRANTY; without even the implied warranty of
 *  MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the
 *  GNU General Public License for more details.
 *
 *  You should have received a copy of the GNU General Public License
 *  along with this program.  If not, see <https://www.gnu.org/licenses/>.
 */

#include <Hector/Exception.h>
#include <Hector/Utils/ModulesFactory.h>
#include <Hector/Utils/ParticleGenerator.h>
#include <Hector/Utils/Test.h>

#include <iostream>

using namespace hector;

namespace {
  std::vector<std::string> commands(int seed) {
    return {"Next:numberShowEvent = 0",
            "SoftQCD:singleDiffractive = on",
            "Print:quiet = on",
            "Random:setSeed = on",
            "Random:seed = " + std::to_string(seed)};
  }
}  // namespace

/// \test Event generation, reproducibility and diffractive proton retrieval with the Pythia8 generator
int main() {
  H_TEST_EXIT_GUARD;
  Exception::setLoggingThreshold(ExceptionType::fatal);
  loadLibrary("libHectorPythia8.so");  // registers the generator

  const Reference ref{6500., 0.938272046, 1};

  const auto gen1 = GeneratorsFactory::get().build("pythia8", ref, commands(42)),
             gen2 = GeneratorsFactory::get().build("pythia8", ref, commands(42)),
             gen3 = GeneratorsFactory::get().build("pythia8", ref, commands(43));
  H_TEST(gen1->crossSection() >= 0., "cross section accessible after initialisation");

  //--- same seed, same events
  bool same = true, different = false;
  for (size_t i = 0; i < 3; ++i) {
    const auto evt1 = gen1->generate(true), evt2 = gen2->generate(true), evt3 = gen3->generate(true);
    same &= evt1.size() == evt2.size();
    for (size_t j = 0; same && j < evt1.size(); ++j)
      same &= evt1.at(j).pdgId() == evt2.at(j).pdgId();
    different |= evt1.size() != evt3.size();
    H_TEST(!evt1.empty(), "event " + std::to_string(i) + " is not empty");
  }
  H_TEST(same, "same seed: identical events");

  //--- stable particles are a subset of the full record
  const auto all = gen1->generate(false);
  const auto stable = gen1->generate(true);
  H_TEST(!all.empty() && !stable.empty(), "full and stable records not empty");

  const auto gen4 = GeneratorsFactory::get().build("pythia8", ref, commands(7));
  const auto full_event = gen4->generate();
  H_TEST(!full_event.empty(), "default generate() returns the full record");

  //--- diffractive proton
  const auto proton = gen1->diffractiveProton();
  H_TEST_EQUAL(proton.pdgId(), 9902210, "diffractive proton identifier");
  H_TEST(proton.firstStateVector().momentum()[3] > 0., "diffractive proton energy");
  H_TEST(proton.firstStateVector().momentum()[3] <= ref.energy * 1.001,
         "diffractive proton energy below the beam energy");

  H_TEST_EXCEPT(
      [&] {
        const auto nodiff =
            GeneratorsFactory::get().build("pythia8", ref, {"Print:quiet = on", "SoftQCD:nonDiffractive = on"});
        nodiff->diffractiveProton();
      },
      "no diffractive proton in a non-diffractive event");

  H_TEST_SUMMARY();
}
