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

#ifndef Hector_Parameters_h
#define Hector_Parameters_h

#include <memory>

#include "Hector/ExceptionType.h"

/// Mother of all namespaces/objects in Hector
/// \author Laurent Forthomme <laurent.forthomme@cernSPAMNOT.ch>
/// \date Nov 2016
namespace hector {
  /// List of user-parameterisable constants for the run
  /// \note All parameters are to be left untouched once the run is started
  class Parameters {
  public:
    /// Retrieve this (unique) singleton
    static Parameters& get();
    /// Build a new set of parameters
    Parameters() = default;

    /// Energy of the primary particles in the beam (in GeV)
    float beamEnergy() const { return beam_energy_; }
    /// Set the primary particles energy (in GeV)
    void setBeamEnergy(float be) { beam_energy_ = be; }

    /// Mass of the primary particles in the beam (in GeV/c2)
    float beamParticlesMass() const { return beam_particles_mass_; }
    /// Set the primary particles mass (in GeV/c2)
    void setBeamParticlesMass(float m) { beam_particles_mass_ = m; }

    /// Electric charge of the primary particles in the beam (in e)
    int beamParticlesCharge() const { return beam_particles_charge_; }
    /// Set the primary particles electric charge (in e)
    void setBeamParticlesCharge(int q) { beam_particles_charge_ = q; }

    /// Exceptions verbosity
    ExceptionType loggingThreshold() const { return logging_threshold_; }
    /// Set the exceptions verbosity
    void setLoggingThreshold(const ExceptionType& type) { logging_threshold_ = type; }

    /// Do we use the relative energy loss in the path computation through elements?
    bool useRelativeEnergy() const { return use_relative_energy_; }
    /// Use the relative energy loss?
    void setUseRelativeEnergy(bool rel) { use_relative_energy_ = rel; }

    /// Are the elements overlaps to be corrected inside a beamline
    bool correctBeamlineOverlaps() const { return correct_beamline_overlaps_; }
    /// Are the elements overlaps to be corrected inside a beamline
    void setCorrectBeamlineOverlaps(bool ov) { correct_beamline_overlaps_ = ov; }

    /// Account for the acceptance of each single element?
    bool computeApertureAcceptance() const { return compute_aperture_acceptance_; }
    /// Account for the acceptance of each single element?
    void setComputeApertureAcceptance(bool aper) { compute_aperture_acceptance_ = aper; }

    /// Toggle for dispersive terms of the transfer matrices to act on:
    ///  - the energy deviation (E-E0) (coordinates relative to the reference orbit, as in standard linear optics)
    ///  - on E itself (coordinates relative to a fixed straight axis)
    bool energyDeviation() const { return energy_deviation_; }
    /// Do the dispersive terms of the transfer matrices act on the energy deviation E-E0?
    void setEnergyDeviation(bool dev) { energy_deviation_ = dev; }

    bool enableKickers() const { return enable_kickers_; }
    void setEnableKickers(bool kck) { enable_kickers_ = kck; }

    bool enableDipoles() const { return enable_dipoles_; }
    void setEnableDipoles(bool dip) { enable_dipoles_ = dip; }

  private:
    float beam_energy_{6500.f};                ///< Beam energy, in GeV
    float beam_particles_mass_{0.938272046f};  ///< Beam particle mass, in GeV/c^2
    int beam_particles_charge_{+1};            ///< Beam particle charge, in e
    ExceptionType logging_threshold_{ExceptionType::info};
    bool use_relative_energy_{true};
    bool correct_beamline_overlaps_{true};
    bool compute_aperture_acceptance_{true};
    bool enable_kickers_{false};
    bool enable_dipoles_{true};
    bool energy_deviation_{false};
  };
}  // namespace hector

#endif
