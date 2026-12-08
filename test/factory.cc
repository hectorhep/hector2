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

#include <algorithm>
#include <thread>
#include <vector>

#include "Hector/Apertures/ApertureFactory.h"
#include "Hector/Beamline.h"
#include "Hector/Elements/ElementsFactory.h"
#include "Hector/IO/BeamlineFactory.h"
#include "Hector/IO/HBLFileHandler.h"
#include "Hector/Utils/BeamProducer.h"
#include "Hector/Utils/ParticleGenerator.h"
#include "Hector/Utils/Test.h"

using namespace hector;

/// \test Modules factories and registration
int main(int argc, char* argv[]) {
  H_TEST_EXIT_GUARD;

  //--- elements
  const auto elements = ElementsFactory::get().modules();
  for (const auto& name : {"drift",
                           "marker",
                           "monitor",
                           "instrument",
                           "collimator",
                           "hquadrupole",
                           "vquadrupole",
                           "rdipole",
                           "sdipole",
                           "hkicker",
                           "vkicker"})
    H_TEST(std::find(elements.begin(), elements.end(), name) != elements.end(),
           std::string("element registered: ") + name);
  for (const auto& name : elements) {
    const double strength = (name == "hquadrupole" || name == "vquadrupole") ? -0.01 : 1.e-3;
    const auto elem = ElementsFactory::get().build(name, "elem_" + name, 10., 2., strength);
    H_TEST(elem && elem->name() == "elem_" + name && elem->s() == 10. && elem->length() == 2., "build element " + name);
    H_TEST(!ElementsFactory::get().describe(name).empty(), "description of " + name);
  }
  H_TEST_EQUAL(ElementsFactory::get().build("monitor", "M", 0., 1., 0.)->type(), element::aMonitor, "monitor type");
  H_TEST_EQUAL(ElementsFactory::get().build("marker", "M", 0., 1., 0.)->type(), element::aMarker, "marker type");
  H_TEST_EQUAL(
      ElementsFactory::get().build("hquadrupole", "Q", 0., 1., -0.02)->magneticStrength(), -0.02, "magnetic strength");
  H_TEST_EXCEPT([] { ElementsFactory::get().build("nonexistent", "X", 0., 1., 0.); }, "unknown element");

  //--- apertures
  for (const auto& [name, shape] :
       std::vector<std::pair<std::string, std::vector<double> > >{{"circular", {0.05}},
                                                                  {"elliptic", {0.05, 0.03}},
                                                                  {"rectangular", {0.05, 0.03}},
                                                                  {"rect-elliptic", {0.05, 0.03, 0.04, 0.02}},
                                                                  {"rect-circular", {0.05, 0.03, 0.04}}}) {
    const auto aper = AperturesFactory::get().build(name, shape, TwoVector(0.001, 0.));
    H_TEST(aper && aper->contains(TwoVector(0.001, 0.)) && !aper->contains(TwoVector(0.5, 0.)),
           "build aperture " + name);
    H_TEST_EXCEPT([&] { AperturesFactory::get().build(name, {}, TwoVector()); }, "wrong parameters for " + name);
  }
  H_TEST_EXCEPT([] { AperturesFactory::get().build("triangular", {0.1}, TwoVector()); }, "unknown aperture");

  //--- registration rules
  {
    auto& factory = ElementsFactory::get();
    const auto dummy = [](const std::string&, double, double, double) { return std::unique_ptr<element::Element>(); };
    H_TEST_EXCEPT([&] { factory.registerModule("drift", dummy); }, "duplicate registration");
    H_TEST_EXCEPT([&] { factory.registerModule("", dummy); }, "empty name");
    H_TEST_EXCEPT([&] { factory.registerModule("custom", nullptr); }, "empty builder");
    H_TEST(factory.registerModule("custom", dummy, "A custom element") && factory.has("custom"), "custom module");
    H_TEST_EQUAL(factory.describe("custom"), std::string("A custom element"), "custom description");
  }

  //--- generators
  H_TEST(GeneratorsFactory::get().has("gun"), "gun generator registered");
  {
    const Reference ref{7000., 0.938272046, 1};
    auto gen = GeneratorsFactory::get().build("gun", ref, {});
    auto* gun = dynamic_cast<beam::GunGenerator*>(gen.get());
    H_TEST(gun != nullptr, "gun generator type");
    gun->setParameters({.xi = beam::Uniform{{0.02, 0.1}}});
    bool in_range = true;
    for (int i = 0; i < 50; ++i) {
      const auto evt = gen->generate();
      const double xi = 1. - evt.at(0).firstStateVector().energy() / ref.energy;
      in_range &= (evt.size() == 1 && xi >= 0.02 - 1.e-9 && xi <= 0.1 + 1.e-9);
    }
    H_TEST(in_range, "gun xi within bounds");
  }
  H_TEST_EXCEPT([] { loadLibrary("libdoes_not_exist.so"); }, "loading a missing library");

  //--- beamline builders
  H_TEST(BeamlinesFactory::get().has("hbl") && BeamlinesFactory::get().has("twiss"), "beamline builders registered");
  {
    Beamline bl(20.);
    bl.setReference(Reference{7000., 0.938272046, 1});
    bl.add(ElementsFactory::get().build("drift", "D1", 0., 2., 0.));
    auto quad = ElementsFactory::get().build("hquadrupole", "Q1", 2., 3., -0.02);
    quad->setAperture(AperturesFactory::get().build("rectangular", {0.05, 0.04}, TwoVector()));
    bl.add(std::move(quad));
    const std::string path = "test_factory_beamline.hbl";
    io::HBL::write(&bl, path);
    const auto bl2 = BeamlinesFactory::get().build("hbl", path, "", LatticeContext());
    std::remove(path.c_str());
    H_TEST_EQUAL(bl2->numElements(), 2, "HBL: number of elements");
    H_TEST_EQUAL(bl2->reference().energy, 7000., "HBL: reference energy");
    H_TEST(bl2->elements()[1]->name() == "Q1" && bl2->elements()[1]->aperture(), "HBL: element and aperture");
    H_TEST_EXCEPT([] { BeamlinesFactory::get().build("hbl", "/nonexistent.hbl", "", LatticeContext()); },
                  "HBL: missing file");
    H_TEST_EXCEPT([] { BeamlinesFactory::get().build("unknown", "file", "", LatticeContext()); }, "unknown builder");
    if (argc > 1) {  // optional: Twiss file
      const auto bl3 = BeamlinesFactory::get().build("twiss", argv[1], argc > 2 ? argv[2] : "IP5", LatticeContext());
      H_TEST(bl3->numElements() > 0, "Twiss: elements retrieved");
    }
  }

  //--- concurrent use of the registry
  {
    std::vector<std::thread> threads;
    std::vector<int> ok(8, 0);
    for (int i = 0; i < 8; ++i)
      threads.emplace_back([i, &ok] {
        try {
          ElementsFactory::get().registerModule(
              "thread" + std::to_string(i),
              [](const std::string& n, double s, double l, double) -> std::unique_ptr<element::Element> {
                return ElementsFactory::get().build("drift", n, s, l, 0.);
              });
          for (int j = 0; j < 200; ++j) {
            ElementsFactory::get().build("drift", "D", 0., 1., 0.);
            ElementsFactory::get().modules();
          }
          ok[i] = 1;
        } catch (...) {
        }
      });
    for (auto& t : threads)
      t.join();
    H_TEST(std::all_of(ok.begin(), ok.end(), [](int v) { return v == 1; }), "concurrent registration and building");
  }

  H_TEST_SUMMARY();
}
