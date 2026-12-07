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

#include <cmath>
#include <vector>

#include "Hector/Reference.h"
#include "Hector/Utils/BeamProducer.h"
#include "Hector/Utils/Distribution.h"
#include "Hector/Utils/Test.h"

using namespace hector;

namespace {
  /// Sample mean and standard deviation of n draws
  std::pair<double, double> moments(const beam::Distribution& dist, int n = 20000, std::uint64_t seed = 1) {
    beam::Generator gen(seed);
    double sum = 0., sum2 = 0.;
    for (int i = 0; i < n; ++i) {
      const double x = dist.sample(gen);
      sum += x;
      sum2 += x * x;
    }
    const double mean = sum / n;
    return {mean, std::sqrt(sum2 / n - mean * mean)};
  }
}  // namespace

/// \test Reference particle, random distributions and beam guns
int main() {
  H_TEST_EXIT_GUARD;

  //--- reference particle
  {
    const Reference ref;
    H_TEST_EQUIV(ref.momentum(), std::sqrt(ref.energy * ref.energy - ref.mass * ref.mass), "reference: momentum");
    H_TEST_EQUIV(ref.xiFromEnergy(ref.energyFromXi(0.05)), 0.05, "reference: xi round trip");
    H_TEST_EQUIV(ref.energyFromXi(0.), ref.energy, "reference: xi = 0 at the beam energy");
    const auto validate = [](double energy, double mass, int charge) { Reference{energy, mass, charge}.validate(); };
    H_TEST_EXCEPT([&] { validate(0.5, 0.938, 1); }, "reference: energy below the mass");
    H_TEST_EXCEPT([&] { validate(-1., 0.938, 1); }, "reference: negative energy");
    H_TEST_EXCEPT([&] { validate(6500., 0.938, 0); }, "reference: neutral beam");
  }

  //--- distributions
  H_TEST_SET_PRECISION(5.e-3);
  {
    beam::Generator gen(1);
    H_TEST_EQUIV(beam::Fixed(3.5).sample(gen), 3.5, "fixed");
    const auto [mean, sigma] = moments(beam::Gaussian(2., 0.5));
    H_TEST_EQUIV(mean, 2., "gaussian: mean");
    H_TEST_EQUIV(sigma, 0.5, "gaussian: sigma");
    const auto [umean, usigma] = moments(beam::Uniform(1., 3.));
    H_TEST_EQUIV(umean, 2., "uniform: mean");
    H_TEST_EQUIV(usigma, 2. / std::sqrt(12.), "uniform: sigma");
    // power law: always within bounds, and falling
    bool bounded = true;
    int low = 0;
    const beam::PowerLaw pl(2., 1., 10.);  // x^-2
    for (int i = 0; i < 5000; ++i) {
      const double x = pl.sample(gen);
      bounded &= (x >= 1. && x <= 10.);
      low += (x < 3.);
    }
    H_TEST(bounded, "power law: bounds");
    H_TEST(low > 2500, "power law: falling spectrum");
    // histogram: all the weight in the second bin
    const beam::Histogram hist({0., 1., 2., 3.}, {0., 1., 0.});
    bool in_bin = true;
    for (int i = 0; i < 1000; ++i) {
      const double x = hist.sample(gen);
      in_bin &= (x >= 1. && x <= 2.);
    }
    H_TEST(in_bin, "histogram: samples the populated bin");
    // invalid parameters
    H_TEST_EXCEPT([] { beam::Uniform(2., 1.); }, "uniform: inverted limits");
    H_TEST_EXCEPT([] { beam::Gaussian(0., -1.); }, "gaussian: negative sigma");
    H_TEST_EXCEPT([] { beam::PowerLaw(-2., 0., 10.); }, "power law: null lower limit");
    H_TEST_EXCEPT([] { beam::Histogram({0., 1.}, {1., 2.}); }, "histogram: edges/weights mismatch");
    // clones are independent copies with the same behaviour
    const auto clone = beam::Gaussian(2., 0.5).clone();
    H_TEST_EQUIV(moments(*clone).first, 2., "clone: same behaviour");
  }

  //--- beam gun
  H_TEST_SET_PRECISION(1.e-9);
  {
    const Reference ref{7000., 0.938272046, 1};
    beam::Gun gun1(ref, 42), gun2(ref, 42), gun3(ref, 43);
    for (auto* gun : {&gun1, &gun2, &gun3}) {
      gun->setXiSpectrum(beam::Uniform(0.02, 0.1));
      gun->setX(beam::Gaussian(0., 1.e-3));
    }
    bool same = true, different = false, in_range = true;
    for (int i = 0; i < 100; ++i) {
      const auto p1 = gun1.shoot(), p2 = gun2.shoot(), p3 = gun3.shoot();
      same &= p1.firstStateVector().energy() == p2.firstStateVector().energy() &&
              p1.firstStateVector().position().x() == p2.firstStateVector().position().x();
      different |= p1.firstStateVector().energy() != p3.firstStateVector().energy();
      const double xi = 1. - p1.firstStateVector().energy() / ref.energy;
      in_range &= (xi >= 0.02 - 1.e-9 && xi <= 0.1 + 1.e-9);
    }
    H_TEST(same, "gun: same seed gives the same particles");
    H_TEST(different, "gun: different seeds give different particles");
    H_TEST(in_range, "gun: xi spectrum bounds");

    // default gun: on-axis particles at the reference energy
    beam::Gun def(ref);
    const auto p = def.shoot();
    H_TEST_EQUIV(p.firstStateVector().energy(), 7000., "gun: default energy");
    H_TEST_EQUIV(p.firstStateVector().position().norm(), 0., "gun: default position");
    H_TEST_EQUIV(p.mass(), ref.mass, "gun: particle mass");
    H_TEST_EQUAL(p.charge(), 1, "gun: particle charge");

    // energy spectrum below the particle mass is rejected
    def.setEnergySpectrum(beam::Fixed(0.1));
    H_TEST_EXCEPT([&] { def.shoot(); }, "gun: energy below the mass");
    // invalid reference
    H_TEST_EXCEPT([&] { beam::Gun gun(Reference{0.1, 0.938, 1}); }, "gun: invalid reference");

    // gaussian smearing helper
    beam::GaussianParticleGun smeared(ref, 7);
    smeared.smearX(0., 0.);
    smeared.smearTx(1.e-4, 0.);
    const auto q = smeared.shoot();
    H_TEST_EQUIV(q.firstStateVector().angles().x(), 1.e-4, "gaussian gun: angle");
  }

  //--- scanners
  {
    beam::Xscanner scan(5, 6500., -0.01, 0.01);
    double first = 0., last = 0.;
    for (int i = 0; i < 5; ++i) {
      const double x = scan.shoot().firstStateVector().position().x();
      if (i == 0)
        first = x;
      last = x;
    }
    H_TEST_EQUIV(first, -0.01, "x scanner: first point");
    H_TEST_EQUIV(last, 0.01, "x scanner: last point");
    H_TEST_EXCEPT([&] { scan.shoot(); }, "x scanner: too many particles");
  }

  H_TEST_SUMMARY();
}
