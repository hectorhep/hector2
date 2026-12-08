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

#ifndef Hector_Utils_Distribution_h
#define Hector_Utils_Distribution_h

#include <cstdint>
#include <functional>
#include <random>
#include <set>
#include <string>
#include <variant>
#include <vector>

namespace hector::beam {
  using Generator = std::mt19937_64;  ///< Random number generator used for the beam generation

  /// A constant value
  struct Fixed {
    double value{0.};
  };

  /// A flat distribution between two limits
  struct Uniform {
    std::set<double> range{0., 1.};  ///< Lower/upper limits
  };

  /// A normal distribution
  struct Gaussian {
    double mean{0.};   ///< Mean value
    double sigma{1.};  ///< Standard deviation (null: the distribution is a constant)
  };

  /// A power law \f$ x^{-\alpha} \f$ between two (strictly positive) limits, e.g. a diffractive \f$ \xi \f$ spectrum
  struct PowerLaw {
    double alpha{1.};                ///< Spectral index
    std::set<double> range{1., 2.};  ///< Lower/upper limits (strictly positive)
  };

  /// A regular grid of values, to scan a parameter: the value only depends on the number of the generated event
  /// \note The grid is cycled through if more events than points are generated
  struct Grid {
    std::set<double> range{0., 1.};  ///< Lower/upper limits
    unsigned int num_points{2};      ///< Number of points in the grid (at least one)
  };

  /// A user-defined distribution, as a function drawing a value from a random number generator
  struct Custom {
    std::function<double(Generator&)> function;
  };

  /// A distribution tabulated in bins (flat within each of them), e.g. read from a histogram
  class Histogram {
  public:
    /// \param[in] edges Bin edges, in increasing order (one more than the number of weights)
    /// \param[in] weights Content of each bin (positive, with a strictly positive sum)
    Histogram(const std::vector<double>& edges, const std::vector<double>& weights);
    double sample(Generator&) const;  ///< Draw a value

  private:
    std::vector<double> edges_;
    std::vector<double> cumulative_;  ///< normalised cumulative content at the upper edge of each bin
  };

  /// A one-dimensional probability distribution, to draw the coordinates and the energy of the beam particles
  /// \note A plain value: it can be copied, and shared between threads provided each of them uses its own generator.
  using Distribution = std::variant<Fixed, Uniform, Gaussian, PowerLaw, Histogram, Grid, Custom>;

  /// Draw a value from a distribution
  /// \param[in] dist Distribution to sample
  /// \param[inout] gen Source of randomness (all the randomness comes from it)
  /// \param[in] event Number of the event being generated (only used by the grids)
  double sample(const Distribution& dist, Generator& gen, std::uint64_t event = 0);
  void validate(const Distribution&);         ///< Check the parameters of a distribution (throws if they are invalid)
  std::string describe(const Distribution&);  ///< Human-readable description of a distribution
}  // namespace hector::beam

#endif
