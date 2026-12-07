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

#ifndef Hector_Elements_ElementsFactory_h
#define Hector_Elements_ElementsFactory_h

#include "Hector/Elements/Element.h"
#include "Hector/Utils/ModulesFactory.h"

namespace hector {
  /// Factory of beamline elements, built from their name, longitudinal position (m), length (m) and magnetic
  /// strength (T/m for quadrupoles, 1/m for dipoles, rad for kickers; ignored by the other elements)
  /// \code
  /// ElementsFactory::get().build("hquadrupole", "MQXA.1R5", 23.5, 6.37, -0.0123);
  /// \endcode
  /// Registered modules: "drift", "monitor", "instrument", "marker", "collimator", "hquadrupole", "vquadrupole",
  /// "rdipole", "sdipole", "hkicker", "vkicker"
  typedef ModulesFactory<element::Element, const std::string&, double, double, double> ElementsFactory;
  extern template class ModulesFactory<element::Element, const std::string&, double, double, double>;  // instantiated once, in the library
}  // namespace hector

/// Register an element which does not depend on any magnetic strength: `Class(name, s, length)`
#define REGISTER_ELEMENT(name, cls, description)                                                          \
  H_REGISTER_MODULE(                                                                                      \
      hector::ElementsFactory,                                                                            \
      name,                                                                                               \
      [](const std::string& n, double s, double l, double) -> std::unique_ptr<hector::element::Element> { \
        return std::make_unique<cls>(n, s, l);                                                            \
      },                                                                                                  \
      description)
/// Register an element with a magnetic strength: `Class(name, s, length, strength)`
#define REGISTER_MAGNETIC_ELEMENT(name, cls, description)                                                   \
  H_REGISTER_MODULE(                                                                                        \
      hector::ElementsFactory,                                                                              \
      name,                                                                                                 \
      [](const std::string& n, double s, double l, double k) -> std::unique_ptr<hector::element::Element> { \
        return std::make_unique<cls>(n, s, l, k);                                                           \
      },                                                                                                    \
      description)

#endif
