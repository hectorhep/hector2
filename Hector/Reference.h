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

#ifndef Hector_Reference_h
#define Hector_Reference_h

namespace hector {
  /// Design (reference) particle of a lattice: the one the optics were computed for
  /// \note Elements magnetic strengths are normalised to its momentum, and propagated particles energy losses
  ///  are counted wrt its energy.
  struct Reference {
    double energy{6500.};      ///< Energy, in GeV
    double mass{0.938272046};  ///< Mass, in GeV/c^2
    int charge{+1};            ///< Electric charge, in e

    double momentum() const;  ///< Momentum, in GeV/c
    /// Energy of a particle having lost a fraction xi of the reference energy, in GeV
    double energyFromXi(double xi) const { return energy * (1. - xi); }
    /// Relative energy loss of a particle of a given energy
    double xiFromEnergy(double e) const { return 1. - e / energy; }
    void validate() const;  ///< Check the consistency of the reference (throws if not)
  };

  /// Choices made for the transport through the lattice
  struct TransportModel {
    bool relative_energy{true};  ///< Do the dispersive terms of the transfer matrices act on energy loss wrt reference?
    /// Are the coordinates relative to the reference orbit (true), or to a fixed straight axis (false)?
    /// \note Only meaningful together with relative_energy
    bool energy_deviation{false};
    bool dipoles{true};   ///< Are the dipoles bending?
    bool kickers{false};  ///< Are the kickers acting?
    /// Are the sextupoles of the lattice simulated (as thin-lens kicks)?
    /// \note Only used when parsing a lattice; the effect is relevant for coordinates relative to the reference orbit
    ///       (energy_deviation), as sextupoles act on the particle offset wrt the orbit.
    bool sextupoles{false};
  };

  /// All that elements need to know about the lattice they belong to
  struct LatticeContext {
    Reference reference;
    TransportModel model;
  };
}  // namespace hector

#endif
