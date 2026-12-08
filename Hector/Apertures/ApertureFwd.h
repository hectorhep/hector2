/*
 *  Hector: a beamline propagation tool
 *  Copyright (C) 2023-2025  Laurent Forthomme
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

#ifndef Hector_Apertures_ApertureFwd_h
#define Hector_Apertures_ApertureFwd_h

#include <memory>
#include <vector>

/// Collection of beamline elements apertures
namespace hector::aperture {
  class Aperture;                                           ///< Forward-definition of aperture object
  using AperturePtr = std::shared_ptr<aperture::Aperture>;  ///< A smart pointer to a beamline element aperture
  using Apertures = std::vector<AperturePtr>;               ///< List of apertures
}  // namespace hector::aperture

#endif
