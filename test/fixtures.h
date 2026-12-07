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

#ifndef Hector_Test_Fixtures_h
#define Hector_Test_Fixtures_h

#include <string>

#include "Hector/Exception.h"
#include "Hector/Particle.h"
#include "Hector/ParticleStoppedException.h"
#include "Hector/Propagator.h"

#ifndef HECTOR_TEST_DATA_DIR
#error "HECTOR_TEST_DATA_DIR must point to the directory of the Twiss fixtures"
#endif

/// Helpers shared by the tests running on the Twiss fixtures (test/data)
namespace fixtures {
  /// MAD-X-like table with a lattice that can be computed by hand (see make_synthetic_twiss.py)
  const std::string synthetic = std::string(HECTOR_TEST_DATA_DIR) + "/twiss_synthetic.tfs";
  /// Xsuite-like table: IP5 section of the LHC beam 1 optics
  const std::string lhc = std::string(HECTOR_TEST_DATA_DIR) + "/twiss_lhcb1_ip5.tfs";

  /// Proton with a given transverse position, horizontal angle (rad) and energy (GeV)
  inline hector::Particle shoot(double x, double y, double tx, double energy) {
    hector::StateVector vec;  // same order as in the beam guns
    vec.setPosition(hector::TwoVector(x, y));
    vec.setAngles(hector::TwoVector(tx, 0.));
    vec.setM(0.938272046);
    vec.setEnergy(energy);
    return hector::Particle(vec, 0.);
  }

  /// Name of the element stopping a particle, or an empty string if it went through
  inline std::string stoppedBy(const hector::Propagator& prop, hector::Particle& part, double s_max) {
    const auto threshold = hector::Exception::loggingThreshold();
    hector::Exception::setLoggingThreshold(hector::ExceptionType::fatal);  // the stopping is expected
    std::string out;
    try {
      prop.propagate(part, s_max);
    } catch (const hector::ParticleStoppedException& e) {
      out = e.stoppingElement()->name();
    }
    hector::Exception::setLoggingThreshold(threshold);
    return out;
  }
}  // namespace fixtures

#endif
