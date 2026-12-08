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

#include <algorithm>
#include <cmath>
#include <set>
#include <sstream>

#include "Hector/Exception.h"
#include "Hector/Utils/Distribution.h"

using namespace hector;

namespace hector::beam {
  namespace {
    /// Flat random number in [0, 1)
    double unit(Generator& gen) { return std::uniform_real_distribution<double>(0., 1.)(gen); }

    /// Helper to visit a variant with a set of lambdas
    template <typename... Ts>
    struct Overloaded : Ts... {
      using Ts::operator()...;
    };
    template <typename... Ts>
    Overloaded(Ts...) -> Overloaded<Ts...>;

    /// Limits are stored sorted in a set: they must be one (identical limits) or two values
    void checkLimits(const std::set<double>& range, const char* what) {
      if (range.empty() || range.size() > 2)
        throw H_ERROR << "Invalid limits for " << what << ": " << range.size() << " values given (expected two).";
    }
  }  // namespace

  Histogram::Histogram(const std::vector<double>& edges, const std::vector<double>& weights) : edges_(edges) {
    if (weights.empty() || edges.size() != weights.size() + 1)
      throw H_ERROR << "A histogram needs one more edge (" << edges.size() << ") than weights (" << weights.size()
                    << ").";
    if (!std::is_sorted(edges.begin(), edges.end(), [](double a, double b) { return a <= b; }) ||
        std::adjacent_find(edges.begin(), edges.end()) != edges.end())
      throw H_ERROR << "The edges of a histogram must be strictly increasing.";
    double sum = 0.;
    for (const auto& w : weights) {
      if (!std::isfinite(w) || w < 0.)
        throw H_ERROR << "The weights of a histogram must be finite and positive.";
      sum += w;
      cumulative_.emplace_back(sum);
    }
    if (!(sum > 0.))
      throw H_ERROR << "A histogram needs a strictly positive total content.";
    for (auto& c : cumulative_)
      c /= sum;
  }

  double Histogram::sample(Generator& gen) const {
    const double u = unit(gen);
    // first bin whose cumulative content exceeds the random number (empty bins can never be selected)
    const auto it = std::upper_bound(cumulative_.begin(), cumulative_.end(), u);
    const size_t bin = std::min<size_t>(std::distance(cumulative_.begin(), it), cumulative_.size() - 1);
    const double low = (bin > 0) ? cumulative_[bin - 1] : 0.,
                 frac = (cumulative_[bin] - low > 0.) ? (u - low) / (cumulative_[bin] - low) : 0.;
    return edges_[bin] + frac * (edges_[bin + 1] - edges_[bin]);
  }

  double sample(const Distribution& dist, Generator& gen, std::uint64_t event) {
    return std::visit(
        Overloaded{
            [](const Fixed& d) { return d.value; },
            [&gen](const Uniform& d) { return *d.range.begin() + (*d.range.rbegin() - *d.range.begin()) * unit(gen); },
            [&gen](const Gaussian& d) {
              return d.sigma == 0. ? d.mean : std::normal_distribution<double>(d.mean, d.sigma)(gen);
            },
            [&gen](const PowerLaw& d) {
              // inverse of the cumulative distribution
              const double u = unit(gen);
              if (std::abs(d.alpha - 1.) < 1.e-12)
                return *d.range.begin() * std::pow(*d.range.rbegin() / *d.range.begin(), u);
              const double p = 1. - d.alpha, lo = std::pow(*d.range.begin(), p), hi = std::pow(*d.range.rbegin(), p);
              return std::pow(lo + u * (hi - lo), 1. / p);
            },
            [&gen](const Histogram& d) { return d.sample(gen); },
            [event](const Grid& d) {
              if (d.num_points == 1)
                return *d.range.begin();
              return *d.range.begin() + (*d.range.rbegin() - *d.range.begin()) *
                                            static_cast<double>(event % d.num_points) / (d.num_points - 1);
            },
            [&gen](const Custom& d) { return d.function(gen); }},
        dist);
  }

  void validate(const Distribution& dist) {
    std::visit(Overloaded{[](const Fixed& d) {
                            if (!std::isfinite(d.value))
                              throw H_ERROR << "Invalid value for a constant distribution: " << d.value << ".";
                          },
                          [](const Uniform& d) {
                            checkLimits(d.range, "a uniform distribution");
                            if (!std::isfinite(*d.range.begin()) || !std::isfinite(*d.range.rbegin()) ||
                                *d.range.rbegin() < *d.range.begin())
                              throw H_ERROR << "Invalid limits for a uniform distribution: [" << *d.range.begin()
                                            << ", " << *d.range.rbegin() << "].";
                          },
                          [](const Gaussian& d) {
                            if (!std::isfinite(d.mean) || !std::isfinite(d.sigma) || d.sigma < 0.)
                              throw H_ERROR << "Invalid parameters for a gaussian distribution: mean = " << d.mean
                                            << ", sigma = " << d.sigma << ".";
                          },
                          [](const PowerLaw& d) {
                            checkLimits(d.range, "a power law");
                            if (!std::isfinite(d.alpha) || !(*d.range.begin() > 0.) ||
                                !(*d.range.rbegin() > *d.range.begin()) || !std::isfinite(*d.range.rbegin()))
                              throw H_ERROR << "Invalid parameters for a power law: alpha = " << d.alpha << ", limits ["
                                            << *d.range.begin() << ", " << *d.range.rbegin()
                                            << "] (they must be strictly positive and increasing).";
                          },
                          [](const Histogram&) {},  // (checked when built)
                          [](const Grid& d) {
                            checkLimits(d.range, "a grid");
                            if (d.num_points < 1 || !std::isfinite(*d.range.begin()) ||
                                !std::isfinite(*d.range.rbegin()) || *d.range.rbegin() < *d.range.begin())
                              throw H_ERROR << "Invalid parameters for a grid: limits [" << *d.range.begin() << ", "
                                            << *d.range.rbegin() << "], " << d.num_points << " points.";
                          },
                          [](const Custom& d) {
                            if (!d.function)
                              throw H_ERROR << "A custom distribution needs a function to draw its values.";
                          }},
               dist);
  }

  std::string describe(const Distribution& dist) {
    std::ostringstream os;
    std::visit(
        Overloaded{
            [&os](const Fixed& d) { os << "fixed(" << d.value << ")"; },
            [&os](const Uniform& d) { os << "uniform(" << *d.range.begin() << ", " << *d.range.rbegin() << ")"; },
            [&os](const Gaussian& d) { os << "gaussian(" << d.mean << ", " << d.sigma << ")"; },
            [&os](const PowerLaw& d) {
              os << "power law(" << d.alpha << ", " << *d.range.begin() << ", " << *d.range.rbegin() << ")";
            },
            [&os](const Histogram&) { os << "histogram"; },
            [&os](const Grid& d) {
              os << "grid(" << *d.range.begin() << ", " << *d.range.rbegin() << ", " << d.num_points << ")";
            },
            [&os](const Custom&) { os << "custom"; }},
        dist);
    return os.str();
  }
}  // namespace hector::beam
