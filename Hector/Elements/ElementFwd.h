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

#ifndef Hector_Elements_ElementFwd_h
#define Hector_Elements_ElementFwd_h

#include <memory>
#include <vector>

namespace hector::element {
  class Element;                                         ///< Forward-declaration of the base element object
  using ElementPtr = std::shared_ptr<element::Element>;  ///< A smart pointer to a beamline element
  using Elements = std::vector<ElementPtr>;              ///< List of elements
}  // namespace hector::element

#endif
