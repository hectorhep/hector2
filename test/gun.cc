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
      const double x = beam::sample(dist, gen);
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
    H_TEST_EQUIV(beam::sample(beam::Fixed{3.5}, gen), 3.5, "fixed");
    const auto [mean, sigma] = moments(beam::Gaussian{2., 0.5});
    H_TEST_EQUIV(mean, 2., "gaussian: mean");
    H_TEST_EQUIV(sigma, 0.5, "gaussian: sigma");
    const auto [umean, usigma] = moments(beam::Uniform{{1., 3.}});
    H_TEST_EQUIV(umean, 2., "uniform: mean");
    H_TEST_EQUIV(usigma, 2. / std::sqrt(12.), "uniform: sigma");
    // power law: always within bounds, and falling
    bool bounded = true;
    int low = 0;
    const beam::Distribution pl = beam::PowerLaw{2., {1., 10.}};  // x^-2
    for (int i = 0; i < 5000; ++i) {
      const double x = beam::sample(pl, gen);
      bounded &= (x >= 1. && x <= 10.);
      low += (x < 3.);
    }
    H_TEST(bounded, "power law: bounds");
    H_TEST(low > 2500, "power law: falling spectrum");
    // histogram: all the weight in the second bin
    const beam::Distribution hist = beam::Histogram({0., 1., 2., 3.}, {0., 1., 0.});
    bool in_bin = true;
    for (int i = 0; i < 1000; ++i) {
      const double x = beam::sample(hist, gen);
      in_bin &= (x >= 1. && x <= 2.);
    }
    H_TEST(in_bin, "histogram: samples the populated bin");
    // custom distribution
    const beam::Distribution custom = beam::Custom{[](beam::Generator&) { return 42.; }};
    H_TEST_EQUIV(beam::sample(custom, gen), 42., "custom: user function");
    // grid: deterministic, from the event number, and cycled through
    const beam::Distribution grid = beam::Grid{{-1., 1.}, 5};
    H_TEST_EQUIV(beam::sample(grid, gen, 0), -1., "grid: first point");
    H_TEST_EQUIV(beam::sample(grid, gen, 2), 0., "grid: middle point");
    H_TEST_EQUIV(beam::sample(grid, gen, 4), 1., "grid: last point");
    H_TEST_EQUIV(beam::sample(grid, gen, 5), -1., "grid: cycled through");
    H_TEST_EQUIV(beam::sample(beam::Grid{{3., 4.}, 1}, gen, 7), 3., "grid: single point");
    // invalid parameters
    H_TEST_EXCEPT([] { beam::validate(beam::Gaussian{0., -1.}); }, "gaussian: negative sigma");
    H_TEST_EXCEPT([] { beam::validate(beam::PowerLaw{-2., {0., 10.}}); }, "power law: null lower limit");
    H_TEST_EXCEPT([] { beam::Histogram({0., 1.}, {1., 2.}); }, "histogram: edges/weights mismatch");
    H_TEST_EXCEPT([] { beam::validate(beam::Grid{{0., 1.}, 0}); }, "grid: no point");
    H_TEST_EXCEPT([] { beam::validate(beam::Custom{}); }, "custom: no function");
    // distributions are values: copies behave identically
    const beam::Distribution original = beam::Gaussian{2., 0.5}, copy = original;
    H_TEST_EQUIV(moments(copy).first, moments(original).first, "copy: same behaviour");
    H_TEST_EQUAL(beam::describe(copy), std::string("gaussian(2, 0.5)"), "description");
  }

  //--- beam gun
  H_TEST_SET_PRECISION(1.e-9);
  {
    const Reference ref{7000., 0.938272046, 1};
    const beam::GunParameters params{.seed = 42, .x = beam::Gaussian{0., 1.e-3}, .xi = beam::Uniform{{0.02, 0.1}}};
    beam::GunGenerator gun1(ref, params), gun2(ref, params), gun3(ref, {.seed = 43, .x = params.x, .xi = params.xi});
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

    // reseeding restarts the sequence
    gun1.seed(42);
    gun2.seed(42);
    H_TEST_EQUIV(gun1.shoot().firstStateVector().energy(), gun2.shoot().firstStateVector().energy(), "gun: reseeding");

    // default gun: on-axis particles at the reference energy
    beam::GunGenerator def(ref);
    const auto p = def.shoot();
    H_TEST_EQUIV(p.firstStateVector().energy(), 7000., "gun: default energy");
    H_TEST_EQUIV(p.firstStateVector().position().norm(), 0., "gun: default position");
    H_TEST_EQUIV(p.mass(), ref.mass, "gun: particle mass");
    H_TEST_EQUAL(p.charge(), 1, "gun: particle charge");

    // an absolute energy takes precedence over the energy loss
    beam::GunGenerator abs_energy(ref, {.xi = beam::Fixed{0.5}, .energy = beam::Fixed{6000.}});
    H_TEST_EQUIV(abs_energy.shoot().firstStateVector().energy(), 6000., "gun: absolute energy");

    // gaussian smearing, with the properties of the particles
    beam::GunGenerator smeared(ref,
                               {.seed = 7,
                                .x = beam::Gaussian{0., 0.},
                                .tx = beam::Gaussian{1.e-4, 0.},
                                .mass = 0.105658,
                                .charge = -1,
                                .pdg_id = 13});
    const auto q = smeared.shoot();
    H_TEST_EQUIV(q.firstStateVector().angles().x(), 1.e-4, "gaussian gun: angle");
    H_TEST_EQUIV(q.mass(), 0.105658, "gun: custom mass");
    H_TEST_EQUAL(q.charge(), -1, "gun: custom charge");
    H_TEST_EQUAL(q.pdgId(), 13, "gun: custom PDG id");

    // scanning a parameter: a grid is followed by successive events
    beam::GunGenerator scan(ref, {.xi = beam::Grid{{0., 0.1}, 5}});
    for (int i = 0; i < 5; ++i)
      H_TEST_EQUIV(1. - scan.shoot().firstStateVector().energy() / ref.energy, 0.025 * i, "gun: xi scan point");

    // changing the configuration
    def.setParameters({.x = beam::Fixed{1.e-3}});
    H_TEST_EQUIV(def.shoot().firstStateVector().position().x(), 1.e-3, "gun: new parameters");

    // invalid configurations are rejected
    H_TEST_EXCEPT([&] { beam::GunGenerator(ref, {.tx = beam::Gaussian{0., -1.}}); }, "gun: invalid distribution");
    H_TEST_EXCEPT([&] { beam::GunGenerator(ref, {.charge = 0}); }, "gun: neutral particles");
    H_TEST_EXCEPT([&] { beam::GunGenerator(ref, {.mass = -1.}); }, "gun: negative mass");
    // energy spectrum below the particle mass is rejected
    def.setParameters({.energy = beam::Fixed{0.1}});
    H_TEST_EXCEPT([&] { def.shoot(); }, "gun: energy below the mass");
    // invalid reference
    H_TEST_EXCEPT([&] { beam::GunGenerator gun(Reference{0.1, 0.938, 1}); }, "gun: invalid reference");

    // as a generic particle generator
    beam::GunGenerator generic(ref);
    ParticleGenerator& gen = generic;
    H_TEST_EQUAL(gen.generate().size(), (size_t)1, "generator: one particle per event");
    H_TEST_EQUIV(gen.diffractiveProton().firstStateVector().energy(), 7000., "generator: diffractive proton");
  }

  H_TEST_SUMMARY();
}
