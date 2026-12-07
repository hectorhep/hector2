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

#include "Hector/Exception.h"
#include "Hector/Parameters.h"

using namespace hector;

void Parameters::setBeamEnergy(float be) {
  if (!std::isfinite(be) || be <= 0.f)
    throw H_ERROR << "Invalid beam energy: " << be << " GeV. It must be finite and strictly positive.";
  beam_energy_ = be;
}

void Parameters::setBeamParticlesMass(float m) {
  if (!std::isfinite(m) || m < 0.f)
    throw H_ERROR << "Invalid beam particles mass: " << m << " GeV/c2. It must be finite and positive.";
  beam_particles_mass_ = m;
}

void Parameters::setBeamParticlesCharge(int q) { beam_particles_charge_ = q; }

void Parameters::validate() const {
  // the individual values are checked by their setter, the energy-mass relation requires the full set
  if (beam_energy_ < beam_particles_mass_)
    throw H_ERROR << "Inconsistent beam: the energy (" << beam_energy_ << " GeV) is below the particles mass ("
                  << beam_particles_mass_ << " GeV/c2).";
}
