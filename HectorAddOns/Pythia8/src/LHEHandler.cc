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
#include <Pythia8/Pythia.h>

#include "HectorPythia8/LHEHandler.h"

using namespace hector::io;

LHE::LHE(const std::string& filename, const Reference& ref, const std::vector<std::string>& commands)
    : ref_(ref), pythia_(new Pythia8::Pythia) {
  pythia_->settings.mode("Next:numberCount", 0);  // disabling unnecessary output
  pythia_->settings.mode("Beams:frameType", 4);   // LHEF input
  pythia_->settings.word("Beams:LHEF", filename);
  for (const auto& cmd : commands)
    if (!pythia_->readString(cmd))
      throw H_ERROR << "Failed to parse the command:\n\t  \"" << cmd << "\"";
  if (!pythia_->init())
    throw H_ERROR << "Failed to read the LHEF file \"" << filename << "\".";
}

LHE::~LHE() = default;

void LHE::printInfo() const {
  H_INFO << "LHEF file successfully parsed. General info:"
         << "\n\tBeams: " << beam1Energy() << " GeV (" << beam1PDGId() << ") on " << beam2Energy() << " GeV ("
         << beam2PDGid() << ")"
         << "\n\tProcess cross section: " << crossSection() << " +- " << crossSectionError() << " pb.";
}

bool LHE::nextEvent(Particles& parts, bool stable) {
  parts.clear();
  while (true) {
    if (!pythia_->next()) {
      if (pythia_->info.atEndOfFile())
        return false;
      continue;  // failed to process this event: try with the next one
    }
    // the event record is empty if the parton-level evolution is disabled: the hard process is retrieved instead
    const auto& evt = pythia_->event.size() > 1 ? pythia_->event : pythia_->process;
    for (int i = 0; i < evt.size(); ++i) {
      const auto& pyp = evt[i];
      if (!stable || pyp.status() > 0)
        parts.emplace_back(LorentzVector(pyp.px(), pyp.py(), pyp.pz(), pyp.e()), (int)pyp.charge(), pyp.id());
    }
    return true;
  }
}

float LHE::crossSection() const { return pythia_->info.sigmaGen() * 1.e9; }  // mb -> pb

float LHE::crossSectionError() const { return pythia_->info.sigmaErr() * 1.e9; }

int LHE::beam1PDGId() const { return pythia_->info.idA(); }

int LHE::beam2PDGid() const { return pythia_->info.idB(); }

float LHE::beam1Energy() const { return pythia_->info.eA(); }

float LHE::beam2Energy() const { return pythia_->info.eB(); }
