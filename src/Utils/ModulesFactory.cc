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

#include <dlfcn.h>

#include "Hector/Exception.h"
#include "Hector/Utils/ModulesFactory.h"

namespace hector {
  void loadLibrary(const std::string& name) {
    if (!dlopen(name.c_str(), RTLD_LAZY | RTLD_GLOBAL)) {
      const char* err = dlerror();
      throw H_ERROR << "Failed to load library \"" << name << "\": " << (err ? err : "unknown error") << ".";
    }
  }
}  // namespace hector

//--- the registries are instantiated here only, so that they are unique across all shared objects
//    (e.g. a Python module compiled with hidden symbol visibility would otherwise get its own, empty, copy)
#include "Hector/Apertures/ApertureFactory.h"
#include "Hector/Elements/ElementsFactory.h"
#include "Hector/IO/BeamlineFactory.h"
#include "Hector/Utils/ParticleGenerator.h"

namespace hector {
  template <typename T, typename... Args>
  ModulesFactory<T, Args...>& ModulesFactory<T, Args...>::get() {
    static ModulesFactory instance;
    return instance;
  }

  template class ModulesFactory<aperture::Aperture, const std::vector<double>&, const TwoVector&>;
  template class ModulesFactory<element::Element, const std::string&, double, double, double>;
  template class ModulesFactory<Beamline, const std::string&, const std::string&, const LatticeContext&>;
  template class ModulesFactory<ParticleGenerator, const Reference&, const std::vector<std::string>&>;
}  // namespace hector
