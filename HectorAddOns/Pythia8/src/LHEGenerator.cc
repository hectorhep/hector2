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

#include <Hector/Exception.h>
#include <Hector/Utils/ParticleGenerator.h>
#include <Pythia8/Pythia.h>

#include <memory>
#include <string>
#include <vector>

#include "HectorPythia8/LHEHandler.h"

namespace hector::pythia8 {
  /// Event generator reading its events from a Les Houches (LHEF) file
  class LHEGenerator : public hector::ParticleGenerator {
  public:
    /// Open a LHEF file
    /// \param[in] ref Reference particle (beam energy, mass and charge)
    /// \param[in] settings Path to the LHEF file, optionally followed by Pythia8 commands
    explicit LHEGenerator(const Reference& ref, const std::vector<std::string>& settings)
        : reader_(filename(settings), ref, commands(settings)) {}

    double crossSection() const override { return reader_.crossSection(); }
    double crossSectionError() const override { return reader_.crossSectionError(); }
    /// Retrieve the next event of the file
    /// \param[in] stable Only retrieve the final-state particles?
    /// \throw Exception if the end of the file was reached
    Particles generate(bool stable) override {
      Particles out;
      if (!reader_.nextEvent(out, stable))
        throw H_ERROR << "No more events to read from the LHEF file (" << events_ << " events read).";
      ++events_;
      return out;
    }
    /// First final-state proton of the next event
    Particle diffractiveProton() override {
      for (const auto& part : generate(true))
        if (part.pdgId() == 2212)
          return part;
      throw H_ERROR << "Failed to find a final-state proton in the event!";
    }

  private:
    static const std::string& filename(const std::vector<std::string>& settings) {
      if (settings.empty())
        throw H_ERROR << "The path to the LHEF file must be provided as first setting.";
      return settings.front();
    }
    static std::vector<std::string> commands(const std::vector<std::string>& settings) {
      return settings.empty() ? std::vector<std::string>{}
                              : std::vector<std::string>(settings.begin() + 1, settings.end());
    }
    pythia8::LHE reader_;
    size_t events_{0};
  };
}  // namespace hector::pythia8

REGISTER_GENERATOR(
    "lhe",
    [](const hector::Reference& ref,
       const std::vector<std::string>& settings) -> std::unique_ptr<hector::ParticleGenerator> {
      return std::make_unique<hector::pythia8::LHEGenerator>(ref, settings);
    },
    "Les Houches event file reader (settings: path to the file, then optional Pythia8 commands)");
