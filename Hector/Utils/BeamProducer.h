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
#include <memory>
#include <random>
#include <vector>

#include "Hector/Particle.h"
#include "Hector/Reference.h"
#include "Hector/Utils/Distribution.h"
#include "Hector/Utils/ParticleGenerator.h"

/// Generator for beam of particles
namespace hector {
  class Beamline;
}

namespace hector::beam {
  /// Lower and upper limits
  typedef std::pair<float, float> params_t;
  /// Generic scanner for a given granularity of a parameter
  class LinearScanner {
  public:
    /// Class constructor
    LinearScanner(unsigned short num_part,
                  float p1_ini,
                  float p1_end,
                  float p2_ini,
                  float p2_end = 999.,
                  float e_ini = 0.,
                  float e_end = 0.,
                  float s_ini = 0.)
        : num_part_(num_part),
          p1_(p1_ini, (p1_end == 999.) ? p1_ini : p1_end),
          p2_(p2_ini, (p2_end == 999.) ? p2_ini : p2_end),
          e_(e_ini, e_end),
          s_(s_ini, s_ini) {}
    unsigned short next();  ///< Get the next event number to scan
    /// Number of particles to generate to perform a full scan
    unsigned short numScanParticles() const { return num_part_; }
    virtual Particle shoot() = 0;  ///< Generate a new particle

  protected:
    unsigned short num_part_;    ///< Number of particles to generate to perform a full scan
    unsigned short num_gen_{0};  ///< Number of particles already generated in the scan
    params_t p1_;                ///< Lower and upper limits for the first scan parameter
    params_t p2_;                ///< Lower and upper limits for the second scan parameter
    params_t e_;                 ///< Lower and upper limits on the beam energy
    params_t s_;                 ///< Lower and upper limits for the s coordinate to generate
  };

  /// Beam of particles to scan the optics following the x axis
  class Xscanner : public LinearScanner {
  public:
    /// Class constructor
    /// \param[in] num_part number of particles to generate for a full scan
    /// \param[in] e_ini initial energy for the particles
    /// \param[in] x_min minimal parameter value
    /// \param[in] x_max maximal parameter value
    /// \param[in] y fixed parameter value
    /// \param[in] s_ini initial s position
    Xscanner(unsigned short num_part, float e_ini, float x_min, float x_max, float y = 0., float s_ini = 0.)
        : LinearScanner(num_part, x_min, x_max, y, y, e_ini, e_ini, s_ini) {}
    Particle shoot() override;
  };

  /// Beam of particles to scan the optics following the y axis
  class Yscanner : public LinearScanner {
  public:
    /// Class constructor
    /// \param[in] num_part number of particles to generate for a full scan
    /// \param[in] e_ini initial energy for the particles
    /// \param[in] x fixed parameter value
    /// \param[in] y_min minimal parameter value
    /// \param[in] y_max maximal parameter value
    /// \param[in] s_ini initial s position
    Yscanner(unsigned short num_part, float e_ini, float y_min, float y_max, float x = 0., float s_ini = 0.)
        : LinearScanner(num_part, y_min, y_max, x, x, e_ini, e_ini, s_ini) {}
    Particle shoot() override;
  };

  /// Beam of particles to scan the optics with respect to the x angle
  class TXscanner : public LinearScanner {
  public:
    /// Class constructor
    /// \param[in] num_part number of particles to generate for a full scan
    /// \param[in] e_ini initial energy for the particles
    /// \param[in] tx_min minimal parameter value
    /// \param[in] tx_max maximal parameter value
    /// \param[in] ty fixed parameter value
    /// \param[in] s_ini initial s position
    TXscanner(unsigned short num_part, float e_ini, float tx_min, float tx_max, float ty = 0., float s_ini = 0.)
        : LinearScanner(num_part, tx_min, tx_max, ty, ty, e_ini, e_ini, s_ini) {}
    Particle shoot() override;
  };

  /// Beam of particles to scan the optics with respect to the y angle
  class TYscanner : public LinearScanner {
  public:
    /// Class constructor
    /// \param[in] num_part number of particles to generate for a full scan
    /// \param[in] e_ini initial energy for the particles
    /// \param[in] tx fixed parameter value
    /// \param[in] ty_min minimal parameter value
    /// \param[in] ty_max maximal parameter value
    /// \param[in] s_ini initial s position
    TYscanner(unsigned short num_part, float e_ini, float ty_min, float ty_max, float tx = 0., float s_ini = 0.)
        : LinearScanner(num_part, ty_min, ty_max, tx, tx, e_ini, e_ini, s_ini) {}
    Particle shoot() override;
  };
  /// Beam of particles to scan the optics with respect to the longitudinal momentum loss
  class Xiscanner : public LinearScanner {
  public:
    /// Class constructor
    /// \param[in] ref Reference particle (beam energy and particles mass)
    /// \param[in] num_part number of particles to generate for a full scan
    /// \param[in] xi_min minimal parameter value
    /// \param[in] xi_max maximal parameter value
    /// \param[in] x horizontal particle position
    /// \param[in] y vertical particle position
    /// \param[in] s_ini initial s position
    Xiscanner(const Reference& ref,
              unsigned short num_part,
              float xi_min,
              float xi_max,
              float x = 0.,
              float y = 0.,
              float s_ini = 0.);
    Particle shoot() override;

  private:
    float mass_;  ///< particles mass (GeV/c2)
  };

  /// A beam of particles, shot with a given energy or spectrum
  ///
  /// The reference particle of a lattice (see Beamline::reference) gives the meaning of the \f$ \xi \f$ spectrum.
  /// By default, the particles are those of the reference, shot at its energy from the origin, along the axis.
  /// \code
  /// beam::Gun gun(*twiss.beamline(), 42);                         // seeded: the sequence is reproducible
  /// gun.setXiSpectrum(beam::PowerLaw(1.2, 0.02, 0.2));            // 0.02 < xi < 0.2, as xi^-1.2
  /// gun.setX(beam::Gaussian(0., 10.e-6)).setTx(beam::Gaussian(191.5e-6, 20.e-6));
  /// \endcode
  /// \note Not thread-safe: each thread shoots with its own gun (and seed).
  class Gun {
  public:
    /// Build a gun of reference particles
    /// \param[in] ref Reference particle, the one of the lattice the particles are propagated through
    /// \param[in] seed Seed of the random number generator
    explicit Gun(const Reference& ref, std::uint64_t seed = 1);
    /// Build a gun of reference particles for a beamline
    explicit Gun(const Beamline& bl, std::uint64_t seed = 1);
    virtual ~Gun() = default;

    /// Generate one particle
    Particle shoot();
    /// Reset the random number generator
    void seed(std::uint64_t seed) { gen_.seed(seed); }

    /// Reference particle
    const Reference& reference() const { return ref_; }

    /// Set the distribution of the initial longitudinal position (m)
    Gun& setS(const Distribution& dist);
    /// Set the distribution of the initial horizontal position (m)
    Gun& setX(const Distribution& dist);
    /// Set the distribution of the initial vertical position (m)
    Gun& setY(const Distribution& dist);
    /// Set the distribution of the initial horizontal angle (rad)
    Gun& setTx(const Distribution& dist);
    /// Set the distribution of the initial vertical angle (rad)
    Gun& setTy(const Distribution& dist);
    /// Set the spectrum as the distribution of the relative energy loss \f$ \xi \f$ with respect to the reference
    Gun& setXiSpectrum(const Distribution& dist);
    /// Set the spectrum as the distribution of the absolute energy (GeV)
    Gun& setEnergySpectrum(const Distribution& dist);

    /// Particles mass (GeV/c2)
    double particleMass() const { return mass_; }
    /// Set the particles mass (GeV/c2)
    void setParticleMass(double mass) { mass_ = mass; }
    /// Particles charge (e)
    int particleCharge() const { return charge_; }
    /// Set the particles charge (e)
    void setParticleCharge(int charge) { charge_ = charge; }
    /// Particles PDG id
    int particlePDGid() const { return pdg_id_; }
    /// Set the particles PDG id
    void setParticlePDGid(int pdg_id) { pdg_id_ = pdg_id; }

  private:
    Reference ref_;
    Generator gen_;
    std::unique_ptr<Distribution> s_, x_, y_, tx_, ty_, spectrum_;
    bool spectrum_is_xi_{true};
    double mass_;
    int charge_, pdg_id_{2212};
  };

  /// A beam with gaussian-smeared coordinates and energy
  class GaussianParticleGun : public Gun {
  public:
    using Gun::Gun;
    void smearX(double x_mean, double x_sigma) { setX(Gaussian(x_mean, x_sigma)); }
    void smearY(double y_mean, double y_sigma) { setY(Gaussian(y_mean, y_sigma)); }
    void smearTx(double tx_mean, double tx_sigma) { setTx(Gaussian(tx_mean, tx_sigma)); }
    void smearTy(double ty_mean, double ty_sigma) { setTy(Gaussian(ty_mean, ty_sigma)); }
    /// Smear the energy (GeV)
    void smearEnergy(double e_mean, double e_sigma) { setEnergySpectrum(Gaussian(e_mean, e_sigma)); }
    /// Smear the relative energy loss with respect to the reference
    void smearXi(double xi_mean, double xi_sigma) { setXiSpectrum(Gaussian(xi_mean, xi_sigma)); }
  };

  /// Gun wrapped as a registered ("gun") particle generator: each event is made of one particle
  /// \note The gun is accessible, to be configured (distributions, seed...), through gun()
  class GunGenerator : public ParticleGenerator {
  public:
    /// \param[in] ref Reference particle
    /// \param[in] seed Seed of the random number generator
    explicit GunGenerator(const Reference& ref, std::uint64_t seed = 1) : gun_(ref, seed) {}
    Particles generate(bool) override { return Particles{gun_.shoot()}; }
    Gun& gun() { return gun_; }

  private:
    Gun gun_;
  };
}  // namespace hector::beam

#endif
