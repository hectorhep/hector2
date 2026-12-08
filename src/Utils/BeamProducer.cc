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

#include <ostream>

#include "Hector/Beamline.h"
#include "Hector/Exception.h"
#include "Hector/Utils/BeamProducer.h"

using namespace hector;
using namespace hector::beam;

void GunParameters::validate() const {
  for (const auto* dist : {&s, &x, &y, &tx, &ty, &xi})
    beam::validate(*dist);
  if (energy)
    beam::validate(*energy);
  if (mass && !(*mass > 0.))
    throw H_ERROR << "Invalid mass for the particles of a gun: " << *mass << " GeV/c2.";
  if (charge && *charge == 0)
    throw H_ERROR << "A gun cannot shoot neutral particles.";
}

std::ostream& hector::beam::operator<<(std::ostream& os, const GunParameters& params) {
  os << "gun (seed: " << params.seed << ") x: " << describe(params.x) << ", y: " << describe(params.y)
     << ", tx: " << describe(params.tx) << ", ty: " << describe(params.ty) << ", s: " << describe(params.s);
  if (params.energy)
    return os << ", energy: " << describe(*params.energy) << " GeV";
  return os << ", xi: " << describe(params.xi);
}

GunGenerator::GunGenerator(const Reference& ref, const GunParameters& params)
    : ref_(ref), params_(params), gen_(params.seed) {
  ref_.validate();
  params_.validate();
}

GunGenerator::GunGenerator(const Beamline& bl, const GunParameters& params) : GunGenerator(bl.reference(), params) {}

void GunGenerator::seed(std::uint64_t seed) {
  gen_.seed(seed);
  event_ = 0;
}

void GunGenerator::setParameters(const GunParameters& params) {
  params.validate();
  params_ = params;
}

Particle GunGenerator::shoot() {
  const std::uint64_t event = event_++;
  const double s = sample(params_.s, gen_, event), x = sample(params_.x, gen_, event),
               y = sample(params_.y, gen_, event), tx = sample(params_.tx, gen_, event),
               ty = sample(params_.ty, gen_, event);
  const double mass = params_.mass.value_or(ref_.mass);
  const double energy = params_.energy ? sample(*params_.energy, gen_, event)
                                       : ref_.energyFromXi(sample(params_.xi, gen_, event));
  if (!(energy >= mass))
    throw H_ERROR << "Drew an energy (" << energy << " GeV) below the particles mass (" << mass << " GeV/c2).";

  StateVector vec;
  vec.setPosition(TwoVector(x, y));
  vec.setAngles(TwoVector(tx, ty));
  vec.setM(mass);
  vec.setEnergy(energy);

  Particle part(vec, s);
  part.setCharge(params_.charge.value_or(ref_.charge));
  part.setPDGid(params_.pdg_id);
  return part;
}

REGISTER_GENERATOR(
    "gun",
    [](const Reference& ref, const std::vector<std::string>&) -> std::unique_ptr<hector::ParticleGenerator> {
      return std::make_unique<GunGenerator>(ref);
    },
    "Beam gun: one particle per event, drawn from configurable distributions (see beam::GunGenerator)");
