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

#ifndef HectorPythia8_Pythia8Generator_h
#define HectorPythia8_Pythia8Generator_h

#include <Hector/Particle.h>
#include <Hector/Reference.h>
#include <Hector/Utils/ParticleGenerator.h>
#include <Pythia8/Pythia.h>

#include <memory>
#include <string>
#include <vector>

namespace hector {
  /**
   * \brief Interface to the `Pythia8` generator
   * \author Laurent Forthomme
   * \date 2 May 2017
   */
  class Pythia8Generator : public ParticleGenerator {
  public:
    /// Create and configure a `Pythia8` instance
    /// \param[in] ref Reference particle (its energy sets the centre-of-mass energy)
    /// \param[in] commands List of Pythia8 configuration commands
    explicit Pythia8Generator(const Reference& ref, const std::vector<std::string>& commands);
    /// Create and configure a `Pythia8` instance
    /// \param[in] xml_input Input configuration file
    explicit Pythia8Generator(const std::string& xml_input);
    ~Pythia8Generator();

    double crossSection() const { return pythia_->info.sigmaGen() * 1.e9; /* in pb */ }
    double crossSectionError() const { return pythia_->info.sigmaErr() * 1.e9; }
    /// Generate an event, as retrieved from the factory interface (all particles, not only the stable ones)
    Particles generate() override { return generate(false); }
    /// Generate an event (list of output particles)
    /// \param[in] stable Only retrieve stable particles?
    Particles generate(bool stable);
    void generate(Particle& part);
    Particle diffractiveProton();

  private:
    std::unique_ptr<Pythia8::Pythia> pythia_;
  };
}  // namespace hector

#endif
