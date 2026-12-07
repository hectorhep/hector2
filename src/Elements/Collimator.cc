/*
 *  Hector: a beamline propagation tool
 *  Copyright (C) 2016-2023  Laurent Forthomme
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

#include "Hector/Elements/Collimator.h"
#include "Hector/Elements/ElementsFactory.h"

namespace hector {
  namespace element {
    Collimator::Collimator(const std::string& name, double spos, double length) : Drift(name, spos, length) {}
  }  // namespace element
}  // namespace hector

REGISTER_ELEMENT("collimator", hector::element::Collimator, "Collimator (drift with a finite aperture)");
