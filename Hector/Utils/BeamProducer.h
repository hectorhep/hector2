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

#ifndef Hector_Utils_BeamProducer
#define Hector_Utils_BeamProducer

#include <cstdint>
#include <iosfwd>
#include <optional>

#include "Hector/Particle.h"
#include "Hector/Reference.h"
#include "Hector/Utils/Distribution.h"
#include "Hector/Utils/ParticleGenerator.h"

namespace hector {
  class Beamline;
}  // namespace hector

namespace hector::beam {
  /// Configuration of a beam gun: the distribution of each coordinate of the particles
  ///
  /// By default, the particles are those of the reference particle of the lattice (see Reference), shot at its
  /// energy from the origin, along the axis.
  struct GunParameters {
    std::uint64_t seed{1};               ///< Seed of the random number generator
    Distribution s{Fixed{0.}};           ///< Initial longitudinal position (m)
    Distribution x{Fixed{0.}};           ///< Initial horizontal position (m)
    Distribution y{Fixed{0.}};           ///< Initial vertical position (m)
    Distribution tx{Fixed{0.}};          ///< Initial horizontal angle (rad)
    Distribution ty{Fixed{0.}};          ///< Initial vertical angle (rad)
    Distribution xi{Fixed{0.}};          ///< Relative energy loss with respect to the reference particle
    std::optional<Distribution> energy;  ///< Absolute energy (GeV): if set, it takes precedence over xi
    std::optional<double> mass;          ///< Particles mass (GeV/c2), the reference one by default
    std::optional<int> charge;           ///< Particles charge (e), the reference one by default
    int pdg_id{2212};                    ///< Particles PDG id

    void validate() const;  ///< Check all distributions (throws if one is invalid)
  };
  std::ostream& operator<<(std::ostream&, const GunParameters&);  ///< Human-readable printout of gun configuration

  /// A beam of particles, shot with a given energy or spectrum: each event is made of one particle
  ///
  /// The reference particle of a lattice (see Beamline::reference) gives the meaning of the \f$ \xi \f$ spectrum.
  /// \code
  /// beam::GunGenerator gun(*twiss.beamline(), {.seed = 42,
  ///                                            .x = beam::Gaussian{0., 10.e-6},
  ///                                            .tx = beam::Gaussian{191.5e-6, 20.e-6},
  ///                                            .xi = beam::PowerLaw{1.2, {0.02, 0.2}}});  // 0.02 < xi < 0.2, as xi^-1.2
  /// const auto particle = gun.shoot();
  /// \endcode
  /// A parameter can be scanned using a beam::Grid, e.g. `.xi = beam::Grid{{0., 0.1}, 50}` for 50 values from 0 to 0.1.
  /// \note Not thread-safe: each thread shoots with its own gun (and seed).
  class GunGenerator final : public ParticleGenerator {
  public:
    /// Build a gun
    /// \param[in] ref Reference particle, the one of the lattice the particles are propagated through
    /// \param[in] params Configuration of the gun
    explicit GunGenerator(const Reference& ref, const GunParameters& params = GunParameters());
    /// Build a gun for the reference particle of a beamline
    explicit GunGenerator(const Beamline& bl, const GunParameters& params = GunParameters());

    Particle shoot();                                                         ///< Generate one particle
    Particles generate(bool = false) override { return Particles{shoot()}; }  ///< One event: a single particle
    Particle diffractiveProton() override { return shoot(); }                 ///< Generate a single proton

    void seed(std::uint64_t seed);                       ///< Reset the random number generator and the event counter
    const Reference& reference() const { return ref_; }  ///< Reference particle
    const GunParameters& parameters() const { return params_; }  ///< Configuration of the gun
    void setParameters(const GunParameters& params);  ///< Change the configuration of the gun (RNG+#event untouched)

  private:
    Reference ref_;
    GunParameters params_;
    Generator gen_;
    std::uint64_t event_{0};  ///< Number of particles shot, for the grids
  };
}  // namespace hector::beam

#endif
