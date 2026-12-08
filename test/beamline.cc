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
#include <cstdio>

#include "Hector/Apertures/ApertureFactory.h"
#include "Hector/Beamline.h"
#include "Hector/Elements/ElementsFactory.h"
#include "Hector/Exception.h"
#include "Hector/IO/BeamlineFactory.h"
#include "Hector/IO/HBLFileHandler.h"
#include "Hector/ParticleStoppedException.h"
#include "Hector/Propagator.h"
#include "Hector/Utils/String.h"
#include "Hector/Utils/Test.h"

using namespace hector;

namespace {
  element::ElementPtr make(const std::string& type, const std::string& name, double s, double length, double k = 0.) {
    return ElementsFactory::get().build(type, name, s, length, k);
  }

  /// IP marker, drift (gap), quadrupole with a 2 cm half-width rectangular aperture, gap, and a monitor
  std::unique_ptr<Beamline> buildBeamline() {
    auto ip = make("marker", "IP", 0., 0.);
    auto bl = std::make_unique<Beamline>(30., ip);
    bl->add(ip);
    auto quad = make("hquadrupole", "Q1", 10., 2., -0.01);
    quad->setAperture(AperturesFactory::get().build("rectangular", {0.02, 0.02}, TwoVector()));
    bl->add(quad);
    bl->add(make("monitor", "BPM", 20., 0.));
    return bl;
  }

  Particle shoot(double x, double tx, double energy = 6500.) {
    StateVector vec;
    vec.setPosition(TwoVector(x, 0.));
    vec.setAngles(TwoVector(tx, 0.));
    vec.setM(0.938272046);
    vec.setEnergy(energy);
    return Particle(vec, 0.);
  }
}  // namespace

/// \test Beamline construction, serialisation and propagation
int main() {
  H_TEST_EXIT_GUARD;
  H_TEST_SET_PRECISION(1.e-6);

  //--- sequencing: gaps in the lattice are filled with drifts
  const auto raw = buildBeamline();
  H_TEST_EQUAL(raw->numElements(), 3, "raw beamline: number of elements");
  const auto sequenced_beamline = Beamline::sequencedBeamline(*raw);
  H_TEST(sequenced_beamline->numElements() > raw->numElements(), "sequenced beamline: drifts added");
  {
    double pos = 0.;
    bool contiguous = true;
    for (const auto& elem : sequenced_beamline->elements()) {
      contiguous &= std::fabs(elem->s() - pos) < 1.e-9;
      pos = elem->s() + elem->length();
    }
    H_TEST(contiguous, "sequenced beamline: elements are contiguous");
    H_TEST_EQUIV(pos, raw->length(), "sequenced beamline: covers up to the last element");
  }
  H_TEST(sequenced_beamline->context().reference.energy == raw->context().reference.energy,
         "sequenced beamline: keeps the context");

  //--- copies
  {
    const Beamline copy(*raw);
    H_TEST_EQUAL(copy.numElements(), raw->numElements(), "copy: number of elements");
    H_TEST(copy.elements()[1]->aperture() != nullptr, "copy: apertures kept");
    H_TEST_EQUAL(copy.elements()[1]->name(), std::string("Q1"), "copy: element names");
    const Beamline empty(*raw, false);
    H_TEST_EQUAL(empty.numElements(), 0, "copy: without elements");
    H_TEST_EQUIV(empty.reference().energy, raw->reference().energy, "copy: context kept without elements");
  }

  //--- HBL serialisation keeps the lattice context
  {
    auto bl = buildBeamline();
    bl->setReference(Reference{7000., 0.938272046, 1});
    TransportModel model;
    model.kickers = true;
    model.dipoles = false;
    bl->setModel(model);
    const std::string path = "test_beamline.hbl";
    io::HBL::write(bl.get(), path);
    const auto read = BeamlinesFactory::get().build("hbl", path, "", LatticeContext());
    std::remove(path.c_str());
    H_TEST_EQUIV(read->reference().energy, 7000., "HBL: reference energy");
    H_TEST(read->model().kickers && !read->model().dipoles, "HBL: transport model");
    H_TEST_EQUAL(read->numElements(), bl->numElements(), "HBL: elements");
    H_TEST(read->elements()[1]->aperture() != nullptr, "HBL: aperture");
    H_TEST_EQUIV(read->elements()[1]->magneticStrength(), -0.01, "HBL: magnetic strength");
  }

  //--- propagation
  {
    const Propagator prop(sequenced_beamline.get());
    // inside the aperture: through a 2 m, -0.01 T/m quadrupole after a 10 m drift
    auto part = shoot(1.e-4, 1.e-5);
    prop.propagate(part, 20.);
    const double x_end = part.stateVectorAt(12.).position().x();
    const double k = 0.01, omega = 2. * std::sqrt(k);
    const double x1 = 1.e-4 + 10. * 1.e-5, tx1 = 1.e-5;
    const double x2 = x1 * std::cos(omega) + tx1 * std::sin(omega) / std::sqrt(k);
    H_TEST_EQUIV(x_end, x2, "propagation: x at the exit of the quadrupole");
    // no field: free drift
    Beamline drift(30., make("marker", "IP", 0., 0.));
    drift.add(make("marker", "IP", 0., 0.));
    drift.add(make("monitor", "BPM", 25., 0.));
    const auto drift_sequenced_beamline = Beamline::sequencedBeamline(drift);
    auto free_part = shoot(1.e-3, 1.e-4);
    Propagator(drift_sequenced_beamline.get()).propagate(free_part, 25.);
    H_TEST_EQUIV(free_part.stateVectorAt(25.).position().x(), 1.e-3 + 25. * 1.e-4, "propagation: free drift");
    // outside the aperture: stopped (the exception is thrown from the propagation)
    auto lost = shoot(0.05, 0.);
    bool stopped = false;
    try {
      Exception::setLoggingThreshold(ExceptionType::fatal);
      prop.propagate(lost, 20.);
    } catch (const ParticleStoppedException&) {
      stopped = true;
    }
    Exception::setLoggingThreshold(ExceptionType::warning);
    H_TEST(stopped, "propagation: particle outside the aperture is stopped");
    // without aperture acceptance, it goes through
    Propagator::Options opts;
    opts.aperture_acceptance = false;
    auto through = shoot(0.05, 0.);
    Propagator(sequenced_beamline.get(), opts).propagate(through, 20.);
    H_TEST(through.stateVectorAt(20.).position().x() != 0., "propagation: aperture acceptance can be disabled");
  }

  //--- string helpers
  H_TEST_EQUAL(trim("  abc  "), std::string("abc"), "trim: spaces");
  H_TEST_EQUAL(trim("\"abc\""), std::string("abc"), "trim: quotes");
  H_TEST_EQUAL(trim("  \"abc\" "), std::string("abc"), "trim: spaces and quotes");
  H_TEST_EQUAL(trim("\"\""), std::string(""), "trim: empty quoted string");
  H_TEST_EQUAL(trim("   "), std::string(""), "trim: blank string");
  H_TEST_EQUAL(trim(""), std::string(""), "trim: empty string");
  H_TEST_EQUAL(lowercase("AbC.1"), std::string("abc.1"), "lowercase");

  H_TEST_SUMMARY();
}
