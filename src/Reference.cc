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
#include "Hector/Reference.h"

using namespace hector;

double Reference::momentum() const { return std::sqrt((energy - mass) * (energy + mass)); }

void Reference::validate() const {
  if (!std::isfinite(energy) || energy <= 0.)
    throw H_ERROR << "Invalid reference energy: " << energy << " GeV. It must be finite and strictly positive.";
  if (!std::isfinite(mass) || mass < 0.)
    throw H_ERROR << "Invalid reference mass: " << mass << " GeV/c2. It must be finite and positive.";
  if (energy < mass)
    throw H_ERROR << "Inconsistent reference: the energy (" << energy << " GeV) is below the mass (" << mass
                  << " GeV/c2).";
  if (charge == 0)
    throw H_ERROR << "Invalid reference charge: the design particle must be charged.";
}
