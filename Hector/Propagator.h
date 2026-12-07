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

#ifndef Hector_Propagator_h
#define Hector_Propagator_h

#include <memory>

#include "Hector/Elements/ElementFwd.h"
#include "Hector/Particle.h"

namespace hector {
  class Beamline;
}  // namespace hector

namespace hector {
  /// Main object to propagate particles through a beamline
  class Propagator {
  public:
    /// Options of the propagation itself (the lattice-related ones are found in the beamline)
    struct Options {
      bool aperture_acceptance{true};  ///< Stop the particles that hit the aperture of an element?
    };

    /// Construct the object for a given beamline
    /// \param[in] bl Beamline to propagate the particles through (not owned). Its reference particle and transport
    ///            model are the ones used for the propagation.
    /// \param[in] opts Options of the propagation
    Propagator(const Beamline* bl, const Options& opts) : beamline_(bl), options_(opts) {}
    /// Construct the object for a given beamline, with the default options
    explicit Propagator(const Beamline* bl) : Propagator(bl, Options()) {}
    ~Propagator() {}

    const Beamline* beamline() const { return beamline_; }
    const Options& options() const { return options_; }  ///< Options of the propagation

    /// Propagate a particle up to a given position ; maps all state vectors to the intermediate s-coordinates
    void propagate(Particle&, double) const;
    bool stopped(Particle&, double s_max = -1.) const;  ///< Has particle stopped inside beamline element?

    /// Propagate a list of particle up to a given position ; maps all state vectors to the intermediate s-coordinates
    void propagate(Particles&, double s_max) const;

  private:
    /// Extract a particle position at the exit of an element once it enters it
    Particle::Position propagateThrough(const Particle::Position& ini_pos,
                                        const element::ElementPtr& ele,
                                        double eloss,
                                        int qp) const;

    const Beamline* beamline_;  // NOT owning
    const Options options_;
  };
}  // namespace hector

#endif
