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

#include "Hector/Beamline.h"
#include "Hector/Exception.h"
#include "Hector/Utils/BeamProducer.h"
#include "Hector/Utils/Kinematics.h"

using namespace hector;
using namespace hector::beam;

Xiscanner::Xiscanner(
    const Reference& ref, unsigned short num_part, float xi_min, float xi_max, float x, float y, float s_ini)
    : LinearScanner(num_part, x, x, y, y, ref.energyFromXi(xi_min), ref.energyFromXi(xi_max), s_ini), mass_(ref.mass) {}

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

Gun::Gun(const Reference& ref, std::uint64_t seed)
    : ref_(ref),
      gen_(seed),
      s_(std::make_unique<Fixed>(0.)),
      x_(std::make_unique<Fixed>(0.)),
      y_(std::make_unique<Fixed>(0.)),
      tx_(std::make_unique<Fixed>(0.)),
      ty_(std::make_unique<Fixed>(0.)),
      spectrum_(std::make_unique<Fixed>(0.)),
      mass_(ref.mass),
      charge_(ref.charge) {
  ref_.validate();
}

Gun::Gun(const Beamline& bl, std::uint64_t seed) : Gun(bl.reference(), seed) {}

Gun& Gun::setS(const Distribution& dist) {
  s_ = dist.clone();
  return *this;
}

Gun& Gun::setX(const Distribution& dist) {
  x_ = dist.clone();
  return *this;
}

Gun& Gun::setY(const Distribution& dist) {
  y_ = dist.clone();
  return *this;
}

Gun& Gun::setTx(const Distribution& dist) {
  tx_ = dist.clone();
  return *this;
}

Gun& Gun::setTy(const Distribution& dist) {
  ty_ = dist.clone();
  return *this;
}

Gun& Gun::setXiSpectrum(const Distribution& dist) {
  spectrum_ = dist.clone();
  spectrum_is_xi_ = true;
  return *this;
}

Gun& Gun::setEnergySpectrum(const Distribution& dist) {
  spectrum_ = dist.clone();
  spectrum_is_xi_ = false;
  return *this;
}

Particle Gun::shoot() {
  const double s = s_->sample(gen_), x = x_->sample(gen_), y = y_->sample(gen_), tx = tx_->sample(gen_),
               ty = ty_->sample(gen_);
  const double draw = spectrum_->sample(gen_), energy = spectrum_is_xi_ ? ref_.energyFromXi(draw) : draw;
  if (!(energy >= mass_))
    throw H_ERROR << "Drew an energy (" << energy << " GeV) below the particles mass (" << mass_ << " GeV/c2).";

  StateVector vec;
  vec.setPosition(TwoVector(x, y));
  vec.setAngles(TwoVector(tx, ty));
  vec.setM(mass_);
  vec.setEnergy(energy);

  Particle part(vec, s);
  part.setCharge(charge_);
  part.setPDGid(pdg_id_);
  return part;
}

REGISTER_GENERATOR(
    "gun",
    [](const Reference& ref, const std::vector<std::string>&) -> std::unique_ptr<hector::ParticleGenerator> {
      return std::make_unique<GunGenerator>(ref);
    },
    "Beam gun: one particle per event, drawn from configurable distributions (see beam::GunGenerator)");
