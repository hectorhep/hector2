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
#include <memory>
#include <random>
#include <vector>

namespace hector::beam {
  /// Random number generator used for the beam generation
  typedef std::mt19937_64 Generator;

  /// A one-dimensional probability distribution, to draw the coordinates and the energy of the beam particles
  /// \note Sampling does not alter the distribution: all randomness comes from the generator handed to it, therefore
  ///       a distribution may be shared between threads provided each of them uses its own generator.
  class Distribution {
  public:
    virtual ~Distribution() = default;
    /// Draw a value
    virtual double sample(Generator&) const = 0;
    /// Polymorphic copy
    virtual std::unique_ptr<Distribution> clone() const = 0;
  };

  /// A constant value
  class Fixed : public Distribution {
  public:
    explicit Fixed(double value) : value_(value) {}
    double sample(Generator&) const override { return value_; }
    std::unique_ptr<Distribution> clone() const override { return std::make_unique<Fixed>(*this); }

  private:
    double value_;
  };

  /// A flat distribution between two limits
  class Uniform : public Distribution {
  public:
    /// \param[in] min Lower limit
    /// \param[in] max Upper limit (not smaller than the lower one)
    Uniform(double min, double max);
    double sample(Generator&) const override;
    std::unique_ptr<Distribution> clone() const override { return std::make_unique<Uniform>(*this); }

  private:
    double min_, max_;
  };

  /// A normal distribution
  class Gaussian : public Distribution {
  public:
    /// \param[in] mean Mean value
    /// \param[in] sigma Standard deviation (null: the distribution is a constant)
    Gaussian(double mean, double sigma);
    double sample(Generator&) const override;
    std::unique_ptr<Distribution> clone() const override { return std::make_unique<Gaussian>(*this); }

  private:
    double mean_, sigma_;
  };

  /// A power law \f$ x^{-\alpha} \f$ between two (strictly positive) limits, e.g. a diffractive \f$ \xi \f$ spectrum
  class PowerLaw : public Distribution {
  public:
    /// \param[in] alpha Spectral index
    /// \param[in] min Lower limit (strictly positive)
    /// \param[in] max Upper limit (larger than the lower one)
    PowerLaw(double alpha, double min, double max);
    double sample(Generator&) const override;
    std::unique_ptr<Distribution> clone() const override { return std::make_unique<PowerLaw>(*this); }

  private:
    double alpha_, min_, max_;
  };

  /// A distribution tabulated in bins (flat within each of them), e.g. read from a histogram
  class Histogram : public Distribution {
  public:
    /// \param[in] edges Bin edges, in increasing order (one more than the number of weights)
    /// \param[in] weights Content of each bin (positive, with a strictly positive sum)
    Histogram(const std::vector<double>& edges, const std::vector<double>& weights);
    double sample(Generator&) const override;
    std::unique_ptr<Distribution> clone() const override { return std::make_unique<Histogram>(*this); }

  private:
    std::vector<double> edges_;
    std::vector<double> cumulative_;  ///< normalised cumulative content at the upper edge of each bin
  };
}  // namespace hector::beam

#endif
