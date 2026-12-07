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

#include "Hector/Exception.h"
#include "Hector/Utils/Distribution.h"

using namespace hector;
using namespace hector::beam;

namespace {
  /// Flat random number in [0, 1)
  double unit(Generator& gen) { return std::uniform_real_distribution<double>(0., 1.)(gen); }
}  // namespace

Uniform::Uniform(double min, double max) : min_(min), max_(max) {
  if (!std::isfinite(min) || !std::isfinite(max) || max < min)
    throw H_ERROR << "Invalid limits for a uniform distribution: [" << min << ", " << max << "].";
}

double Uniform::sample(Generator& gen) const { return min_ + (max_ - min_) * unit(gen); }

Gaussian::Gaussian(double mean, double sigma) : mean_(mean), sigma_(sigma) {
  if (!std::isfinite(mean) || !std::isfinite(sigma) || sigma < 0.)
    throw H_ERROR << "Invalid parameters for a gaussian distribution: mean = " << mean << ", sigma = " << sigma << ".";
}

double Gaussian::sample(Generator& gen) const {
  if (sigma_ == 0.)
    return mean_;
  return std::normal_distribution<double>(mean_, sigma_)(gen);
}

PowerLaw::PowerLaw(double alpha, double min, double max) : alpha_(alpha), min_(min), max_(max) {
  if (!std::isfinite(alpha) || !(min > 0.) || !(max > min) || !std::isfinite(max))
    throw H_ERROR << "Invalid parameters for a power law: alpha = " << alpha << ", limits [" << min << ", " << max
                  << "] (they must be strictly positive and increasing).";
}

double PowerLaw::sample(Generator& gen) const {
  // inverse of the cumulative distribution
  const double u = unit(gen);
  if (std::abs(alpha_ - 1.) < 1.e-12)
    return min_ * std::pow(max_ / min_, u);
  const double p = 1. - alpha_, lo = std::pow(min_, p), hi = std::pow(max_, p);
  return std::pow(lo + u * (hi - lo), 1. / p);
}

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
