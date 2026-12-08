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

#ifndef Hector_Utils_ParticleGenerator_h
#define Hector_Utils_ParticleGenerator_h

#include <string>
#include <vector>

#include "Hector/Particle.h"
#include "Hector/Reference.h"
#include "Hector/Utils/ModulesFactory.h"

namespace hector {
  /// Generic source of particles to be propagated through a beamline
  class ParticleGenerator {
  public:
    virtual ~ParticleGenerator() = default;
    virtual Particles generate(bool = false) = 0;  ///< Generate one event: a collection of particles
    virtual double crossSection() const { return 0.; }
    virtual double crossSectionError() const { return 0.; }
    virtual Particle diffractiveProton() { return {}; }
  };

  /// Factory of particle generators, built from the reference particle of the beam and a list of
  /// generator-specific settings (e.g. Pythia8 commands; ignored by the gun)
  /// Registered modules: "gun" (see beam::GunGenerator), and "pythia8" if the Pythia8 add-on is loaded
  typedef ModulesFactory<ParticleGenerator, const Reference&, const std::vector<std::string>&> GeneratorsFactory;
  extern template class ModulesFactory<ParticleGenerator,
                                       const Reference&,
                                       const std::vector<std::string>&>;  // instantiated once, in the library
}  // namespace hector

/// Register a particle generator
#define REGISTER_GENERATOR(name, builder, description) \
  H_REGISTER_MODULE(hector::GeneratorsFactory, name, builder, description)

#endif
