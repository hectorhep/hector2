/*
 *  Hector: beamline propagation
 *  Copyright (C) 2020-2026 Laurent Forthomme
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

#include <cmath>
#include <cstdio>
#include <filesystem>
#include <string>

#include "Hector/Beamline.h"
#include "Hector/Exception.h"
#include "Hector/IO/BeamlineFactory.h"
#include "Hector/IO/HBLFileHandler.h"
#include "Hector/IO/TwissHandler.h"
#include "Hector/Particle.h"
#include "Hector/ParticleStoppedException.h"
#include "Hector/Propagator.h"
#include "Hector/Utils/Test.h"

#ifndef HECTOR_TEST_DATA_DIR
#error "HECTOR_TEST_DATA_DIR must point to the directory of the Twiss fixtures"
#endif

using namespace hector;

namespace {
  const std::string synthetic_file = std::string(HECTOR_TEST_DATA_DIR) + "/twiss_synthetic.tfs";
  const std::string lhc_file = std::string(HECTOR_TEST_DATA_DIR) + "/twiss_lhcb1_ip5.tfs";

  Particle shoot(double x, double y, double tx, double ty, double energy) {
    StateVector vec;  // same order as in the beam guns
    vec.setPosition(TwoVector(x, y));
    vec.setAngles(TwoVector(tx, ty));
    vec.setM(0.938272046);
    vec.setEnergy(energy);
    return Particle(vec, 0.);
  }

  /// Name of the element stopping a particle, or an empty string if it went through
  std::string stoppedBy(const Propagator& prop, Particle& part, double s_max) {
    const auto threshold = Exception::loggingThreshold();
    Exception::setLoggingThreshold(ExceptionType::fatal);  // the stopping is expected
    std::string out;
    try {
      prop.propagate(part, s_max);
    } catch (const ParticleStoppedException& e) {
      out = e.stoppingElement()->name();
    }
    Exception::setLoggingThreshold(threshold);
    return out;
  }

  /// Non-drift elements of a beamline
  std::vector<element::ElementPtr> physical(const Beamline& bl) {
    std::vector<element::ElementPtr> out;
    for (const auto& elem : bl.elements())
      if (elem->type() != element::aDrift)
        out.emplace_back(elem);
    return out;
  }
}  // namespace

/// \test Parsing of Twiss files (MAD-X and Xsuite flavours), HBL round trip, and propagation through the parsed lattices
int main() {
  H_TEST_EXIT_GUARD;
  Exception::setLoggingThreshold(ExceptionType::fatal);  // keep the logs of the checked failures quiet

  //--- MAD-X-like Twiss file with a hand-computable lattice (see test/data/make_synthetic_twiss.py)
  io::Twiss synth(synthetic_file, "IP5");
  const auto& ctx = synth.context();
  H_TEST_SET_PRECISION(1.e-6);
  H_TEST_EQUIV(ctx.reference.energy, 6500., "synthetic: reference energy from the header");
  H_TEST_EQUIV(ctx.reference.mass, 0.938272046, "synthetic: reference mass from the header");
  H_TEST_EQUAL(ctx.reference.charge, 1, "synthetic: reference charge from the header");

  const auto elems = physical(*synth.rawBeamline());
  H_TEST_EQUAL(elems.size(), 8, "synthetic: number of elements after the IP");
  if (elems.size() == 8) {  // elements before the IP are dropped, positions are relative to the IP
    const std::vector<std::string> names = {"IP5", "MQ.A.R5", "MQ.B.R5", "MB.A.R5", "MCBH.R5", "BPM.R5", "MQ.C.R5", "MQ.D.R5"};
    const std::vector<element::Type> types = {element::aMarker,
                                              element::anHorizontalQuadrupole,
                                              element::aVerticalQuadrupole,
                                              element::aSectorDipole,
                                              element::anHorizontalKicker,
                                              element::aMonitor,
                                              element::anHorizontalQuadrupole,
                                              element::aVerticalQuadrupole};
    const std::vector<double> pos = {0., 10., 30., 50., 60., 80., 90., 110.};
    for (size_t i = 0; i < elems.size(); ++i) {
      H_TEST_EQUAL(elems.at(i)->name(), names.at(i), "synthetic: name of element " + std::to_string(i));
      H_TEST(elems.at(i)->type() == types.at(i), "synthetic: type of " + names.at(i));
      H_TEST_EQUIV(elems.at(i)->s(), pos.at(i), "synthetic: position of " + names.at(i));
    }
  }
  const auto last = synth.beamline()->get("MQ.D.R5");
  H_TEST(last != nullptr, "synthetic: last element retrieved by name");
  if (last) {
    H_TEST_EQUIV(last->s(), 110., "synthetic: last element position");
    H_TEST(last->aperture() != nullptr, "synthetic: last element aperture");
  }
  const auto quad = synth.beamline()->get("MQ.A.R5");
  H_TEST_EQUIV(quad->magneticStrength(), -0.01, "synthetic: quadrupole strength (-k1l/l)");
  H_TEST(quad->aperture() != nullptr && quad->aperture()->type() == aperture::aRectangularAperture,
         "synthetic: rectangular aperture of the first quadrupole");
  H_TEST_EQUIV(quad->aperture()->limits().x(), 0.04, "synthetic: aperture half-width");
  H_TEST(synth.beamline()->get("MB.A.R5")->aperture()->contains(TwoVector(0.029, 0.)), "synthetic: dipole aperture (in)");
  H_TEST(!synth.beamline()->get("MB.A.R5")->aperture()->contains(TwoVector(0.031, 0.)), "synthetic: dipole aperture (out)");
  H_TEST(synth.beamline()->numElements() > synth.rawBeamline()->numElements(),
         "synthetic: the sequenced beamline contains the drifts");

  //--- failures
  H_TEST_EXCEPT([] { io::Twiss("/nonexistent/twiss.tfs", "IP5"); }, "parsing a missing file");
  H_TEST_EXCEPT([] { io::Twiss(synthetic_file, "IP9"); }, "parsing with an unknown interaction point");
  H_TEST_EXCEPT([] { io::HBL("/nonexistent/beamline.hbl"); }, "reading a missing HBL file");

  //--- propagation: on-axis checks of the first quadrupole, then regression values
  const Propagator prop(synth.beamline());
  auto part = shoot(1.e-4, 2.e-4, 5.e-6, -3.e-6, 6500.);
  H_TEST(stoppedBy(prop, part, 112.).empty(), "synthetic: nominal particle reaches the end of the beamline");
  // drift of 10 m, then a quadrupole of l=2 m, k=0.01 m^-2: focusing in x, defocusing in y
  const double k = 0.01, omega = 2. * std::sqrt(k);
  const double x0 = 1.e-4 + 10. * 5.e-6, tx0 = 5.e-6, y0 = 2.e-4 - 10. * 3.e-6, ty0 = -3.e-6;
  const auto q_exit = part.stateVectorAt(12.);
  H_TEST_SET_PRECISION(1.e-9);
  H_TEST_EQUIV(q_exit.x(), x0 * std::cos(omega) + tx0 * std::sin(omega) / std::sqrt(k), "synthetic: x at the quadrupole exit");
  H_TEST_EQUIV(q_exit.y(), y0 * std::cosh(omega) + ty0 * std::sinh(omega) / std::sqrt(k), "synthetic: y at the quadrupole exit");
  const auto q_end = part.stateVectorAt(112.);  // regression values (single-precision matrices: 1e-3 relative)
  H_TEST_SET_PRECISION(1.e-6);
  H_TEST_EQUIV(part.stateVectorAt(52.).x(), 3.3551e-4, "synthetic: regression x at s=52 m");
  H_TEST_EQUIV(q_end.x(), 1.3391e-3, "synthetic: regression x at s=112 m");
  H_TEST_EQUIV(q_end.y(), -8.02e-5, "synthetic: regression y at s=112 m");
  H_TEST_SET_PRECISION(1.e-8);
  H_TEST_EQUIV(q_end.Tx(), 2.5983e-5, "synthetic: regression Tx at s=112 m");

  auto wide = shoot(0.05, 0., 0., 0., 6500.);
  H_TEST_EQUAL(stoppedBy(prop, wide, 112.), "MQ.A.R5", "synthetic: particle outside the first aperture is stopped there");
  auto inside = shoot(0.035, 0., 0., 0., 6500.);
  H_TEST(stoppedBy(prop, inside, 112.).empty(), "synthetic: particle inside the apertures goes through");
  const Propagator no_aperture(synth.beamline(), Propagator::Options{false});
  auto ignored = shoot(0.05, 0., 0., 0., 6500.);
  H_TEST(stoppedBy(no_aperture, ignored, 112.).empty(), "synthetic: apertures ignored on request");
  auto lossy = shoot(1.e-4, 0., 0., 0., 6500. * 0.95);
  H_TEST(stoppedBy(prop, lossy, 112.).empty(), "synthetic: particle with 5% momentum loss");
  H_TEST_EQUIV(lossy.stateVectorAt(112.).energy(), 6175., "synthetic: energy conserved along the beamline");

  //--- HBL round trip
  const auto hbl_file = (std::filesystem::temp_directory_path() / "hector_test_pipeline.hbl").string();
  io::HBL::write(synth.beamline(), hbl_file);
  {
    io::HBL hbl(hbl_file);
    const auto read = hbl.beamline();
    H_TEST_EQUAL(read->numElements(), synth.beamline()->numElements(), "HBL: number of elements");
    H_TEST_EQUIV(read->reference().energy, 6500., "HBL: reference energy");
    for (const auto& elem : synth.beamline()->elements()) {
      const auto other = read->get(elem->name());
      H_TEST(other != nullptr, "HBL: element " + elem->name() + " present");
      if (!other)
        continue;
      H_TEST_SET_PRECISION(1.e-5);
      H_TEST_EQUIV(other->s(), elem->s(), "HBL: position of " + elem->name());
      H_TEST_EQUIV(other->length(), elem->length(), "HBL: length of " + elem->name());
      H_TEST_SET_PRECISION(1.e-7);
      H_TEST_EQUIV(other->magneticStrength(), elem->magneticStrength(), "HBL: strength of " + elem->name());
      H_TEST(other->type() == elem->type(), "HBL: type of " + elem->name());
      H_TEST_EQUAL(other->aperture() != nullptr, elem->aperture() != nullptr, "HBL: aperture presence for " + elem->name());
    }
    // the propagation through the read-back beamline matches the original one
    const Propagator prop_hbl(read);
    auto again = shoot(1.e-4, 2.e-4, 5.e-6, -3.e-6, 6500.);
    H_TEST(stoppedBy(prop_hbl, again, 112.).empty(), "HBL: propagation through the read-back beamline");
    H_TEST_SET_PRECISION(1.e-8);
    H_TEST_EQUIV(again.stateVectorAt(112.).x(), q_end.x(), "HBL: same final x");
    H_TEST_EQUIV(again.stateVectorAt(112.).Tx(), q_end.Tx(), "HBL: same final Tx");
  }
  // the same beamlines through the builders factory
  const auto built = BeamlinesFactory::get().build("hbl", hbl_file, "", LatticeContext());
  H_TEST_EQUAL(built->numElements(), synth.beamline()->numElements(), "factory: HBL builder");
  const auto built_twiss = BeamlinesFactory::get().build("twiss", synthetic_file, "IP5", LatticeContext());
  H_TEST_EQUAL(built_twiss->numElements(), synth.beamline()->numElements(), "factory: Twiss builder");
  std::remove(hbl_file.c_str());

  //--- Xsuite-flavoured Twiss file: IP5 section of the LHC beam 1 optics
  io::Twiss lhc(lhc_file, "IP5", 250.);
  H_TEST_SET_PRECISION(1.e-3);
  H_TEST_EQUIV(lhc.context().reference.energy, 6800., "LHC: reference energy from the header (eV converted to GeV)");
  H_TEST_EQUIV(lhc.context().reference.mass, 0.938272046, "LHC: reference mass from the header");
  H_TEST(!lhc.headerStrings().empty() && !lhc.headerFloats().empty(), "LHC: header parsed");
  const auto lhc_elems = physical(*lhc.rawBeamline());
  H_TEST_EQUAL(lhc_elems.size(), 17, "LHC: number of non-drift elements");
  H_TEST_EQUAL(lhc.beamline()->numElements(), 33, "LHC: number of elements of the sequenced beamline");
  if (!lhc_elems.empty()) {
    H_TEST_EQUAL(lhc_elems.front()->name(), "ip5", "LHC: the first element is the interaction point");
    H_TEST_EQUIV(lhc_elems.front()->s(), 0., "LHC: the interaction point defines s=0");
  }
  const auto triplet = lhc.beamline()->get("mqxa.1r5/b1");
  H_TEST(triplet != nullptr, "LHC: triplet quadrupole found");
  if (triplet) {
    H_TEST(triplet->type() == element::aVerticalQuadrupole, "LHC: triplet quadrupole type");
    H_TEST_EQUIV(triplet->s(), 22.965, "LHC: triplet quadrupole position");
    H_TEST_EQUIV(triplet->length(), 6.37, "LHC: triplet quadrupole length");
  }
  H_TEST(lhc.beamline()->length() >= 250. && lhc.beamline()->length() < 270., "LHC: beamline length");

  // regression: particle with the nominal crossing angle through the right-of-IP5 triplet (relative tolerance 1e-3)
  const Propagator lhc_prop(lhc.beamline());
  auto ref = shoot(0., 0., 191.5e-6, 0., 6800.);
  H_TEST(stoppedBy(lhc_prop, ref, 250.).empty(), "LHC: particle reaches s=250 m");
  const std::vector<std::pair<double, std::vector<double> > > expected = {
      {100., {-0.027247, -0.0011634}}, {200., {-0.093665, 6.4396e-4}}, {250., {-0.075921, -2.4663e-5}}};
  for (const auto& [s, val] : expected) {
    const auto sv = ref.stateVectorAt(s);
    H_TEST_SET_PRECISION(1.e-3 * std::abs(val.at(0)));
    H_TEST_EQUIV(sv.x(), val.at(0), "LHC: x at s=" + std::to_string((int)s) + " m");
    H_TEST_SET_PRECISION(1.e-3 * std::abs(val.at(1)));
    H_TEST_EQUIV(sv.Tx(), val.at(1), "LHC: Tx at s=" + std::to_string((int)s) + " m");
    H_TEST_SET_PRECISION(1.e-12);
    H_TEST_EQUIV(sv.y(), 0., "LHC: y stays null in the horizontal plane");
  }

  H_TEST_SUMMARY();
}
