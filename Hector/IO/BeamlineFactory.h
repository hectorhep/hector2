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

#ifndef Hector_IO_BeamlineFactory_h
#define Hector_IO_BeamlineFactory_h

#include "Hector/Beamline.h"
#include "Hector/Reference.h"
#include "Hector/Utils/ModulesFactory.h"

namespace hector {
  /// Factory of beamline construction algorithms (readers of an external lattice description), built from the
  /// path to the file, the name of the interaction point, and the lattice context to use
  /// \code
  /// BeamlinesFactory::get().build("twiss", "twiss_lhcb1.tfs", "IP5", LatticeContext());
  /// \endcode
  /// Registered modules:
  /// - "hbl": Hector binary lattice (the interaction point and context are the ones stored in the file)
  /// - "twiss": MAD-X/Xsuite Twiss table, the whole lattice being read (for a restriction in s, use io::Twiss)
  typedef ModulesFactory<Beamline, const std::string&, const std::string&, const LatticeContext&> BeamlinesFactory;
  extern template class ModulesFactory<Beamline, const std::string&, const std::string&, const LatticeContext&>;  // instantiated once, in the library
}  // namespace hector

/// Register a beamline construction algorithm
#define REGISTER_BEAMLINE_BUILDER(name, builder, description) \
  H_REGISTER_MODULE(hector::BeamlinesFactory, name, builder, description)

#endif
