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

#include "Hector/Exception.h"
#include "Hector/Utils/BeamProducer.h"
#include "Hector/Utils/Kinematics.h"

using namespace hector;
using namespace hector::beam;

Xiscanner::Xiscanner(
    const Parameters& params, unsigned short num_part, float xi_min, float xi_max, float x, float y, float s_ini)
    : LinearScanner(
          num_part, x, x, y, y, xi_to_e(xi_min, params.beamEnergy()), xi_to_e(xi_max, params.beamEnergy()), s_ini),
      mass_(params.beamParticlesMass()) {}

unsigned short LinearScanner::LinearScanner::next() {
  if (num_gen_ >= num_part_)
    throw H_ERROR << "Too much particles already generated!";
  return num_gen_++;
}

Particle Xscanner::shoot() {
  const TwoVector pos_ini(p1_.first + LinearScanner::next() * (p1_.second - p1_.first) / (num_part_ - 1), p2_.first);
  const LorentzVector mom_ini(0., 0., 0., e_.first);
  return Particle(StateVector(mom_ini, pos_ini), s_.first);
}

Particle Yscanner::shoot() {
  const TwoVector pos_ini(p2_.first, p1_.first + LinearScanner::next() * (p1_.second - p1_.first) / (num_part_ - 1));
  const LorentzVector mom_ini(0., 0., 0., e_.first);
  return Particle(StateVector(mom_ini, pos_ini), s_.first);
}

Particle TXscanner::shoot() {
  const TwoVector angles(p1_.first + LinearScanner::next() * (p1_.second - p1_.first) / (num_part_ - 1), p2_.first);
  return Particle(StateVector(TwoVector(), angles, e_.first), s_.first);
}

Particle TYscanner::shoot() {
  const TwoVector angles(p2_.first, p1_.first + LinearScanner::next() * (p1_.second - p1_.first) / (num_part_ - 1));
  return Particle(StateVector(TwoVector(), angles, e_.first), s_.first);
}

Particle Xiscanner::shoot() {
  const double energy = e_.first + LinearScanner::next() * (e_.second - e_.first) / (num_part_ - 1);
  const double mom = sqrt(energy * energy - pow(mass_, 2));
  return Particle(StateVector(LorentzVector(0., 0., mom, energy), TwoVector(p1_.first, p2_.first)), s_.first);
}

params_t GaussianParticleGun::parameters(float lim1, float lim2) {
  return params_t(0.5 * (lim1 + lim2), 0.5 * (lim2 - lim1));
}

void GaussianParticleGun::smearXi(float xi_mean, float xi_sigma) {
  setEparams(xi_to_e(xi_mean, beam_energy_), xi_to_e(xi_sigma, beam_energy_));
}
