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

#ifndef Hector_Apertures_ApertureFactory_h
#define Hector_Apertures_ApertureFactory_h

#include <vector>

#include "Hector/Apertures/Aperture.h"
#include "Hector/Utils/ModulesFactory.h"

namespace hector {
  /// Factory of aperture shapes, built from their shape parameters (in m) and the position of their centre
  /// \code
  /// AperturesFactory::get().build("elliptic", {0.05, 0.03}, TwoVector(0.001, 0.));
  /// \endcode
  /// Registered modules and their parameters: "circular" (radius), "elliptic" (a, b half-axes), "rectangular"
  /// (a, b half-sizes), "rect-elliptic" (rectangle a, b, ellipse c, d), "rect-circular" (rectangle a, b, circle c),
  /// "racetrack" (rounded rectangle: corner centres a, b, corner radius r), "polygon" (x0, y0, x1, y1, ...)
  typedef ModulesFactory<aperture::Aperture, const std::vector<double>&, const TwoVector&> AperturesFactory;
  extern template class ModulesFactory<aperture::Aperture, const std::vector<double>&, const TwoVector&>;  // instantiated once, in the library

  namespace aperture {
    /// Check the number of shape parameters of an aperture (throws if it does not match)
    void checkParameters(const std::string& name, const std::vector<double>& params, size_t expected);
    /// Check that all shape parameters (half-sizes, radii...) are strictly positive and finite (throws otherwise)
    void checkPositive(const std::string& name, const std::vector<double>& params);
  }  // namespace aperture
}  // namespace hector

/// Register an aperture, with a builder taking the shape parameters and the position
#define REGISTER_APERTURE(name, num_params, builder, description)                                                     \
  H_REGISTER_MODULE(                                                                                                  \
      hector::AperturesFactory,                                                                                       \
      name,                                                                                                           \
      [](const std::vector<double>& p, const hector::TwoVector& pos) -> std::unique_ptr<hector::aperture::Aperture> { \
        hector::aperture::checkParameters(name, p, num_params);                                                       \
        hector::aperture::checkPositive(name, p);                                                                     \
        return builder(p, pos);                                                                                       \
      },                                                                                                              \
      description)

#endif
