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

#ifndef HectorPythia8_LHEHandler_h
#define HectorPythia8_LHEHandler_h

#include <Hector/Particle.h>
#include <Hector/Reference.h>

#include <memory>
#include <string>
#include <vector>

namespace Pythia8 {
  class Pythia;
}

namespace hector::pythia8 {
  /// Parsing tool for LHEF files to use as beams of primary particles (events are read through Pythia8)
  class LHE {
  public:
    /// Parse a LHEF file to build a particles vector for each event
    /// \param[in] filename Path to the .lhe file to parse
    /// \param[in] ref Reference particle (beam energy, mass and charge)
    /// \param[in] commands Optional list of Pythia8 commands (e.g. to disable the parton shower/hadronisation)
    explicit LHE(const std::string& filename, const Reference& ref, const std::vector<std::string>& commands = {});

    void printInfo() const;  ///< Display general information retrieved from the LHEF file

    /// Retrieve the next event in the LHEF bank
    /// \param[out] parts Vector of particles contained in the event
    /// \param[in] stable Only retrieve the final-state particles?
    /// \return True, if an event was retrieved, false if the end of the file was reached
    bool nextEvent(Particles& parts, bool stable = true);

    float crossSection() const;       ///< Process cross section (in pb)
    float crossSectionError() const;  ///< Error on the process cross section (in pb)

    int beam1PDGId() const;     ///< PDG id of the positive z beam
    int beam2PDGid() const;     ///< PDG id of the negative z beam
    float beam1Energy() const;  ///< Energy of the positive z beam (in GeV)
    float beam2Energy() const;  ///< Energy of the negative z beam (in GeV)

  private:
    Reference ref_;
    const std::unique_ptr<Pythia8::Pythia> pythia_;
  };
}  // namespace hector::pythia8

#endif
