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
#include <Hector/Utils/ModulesFactory.h>
#include <Hector/Utils/ParticleGenerator.h>
#include <Hector/Utils/Test.h>
#include <Pythia8/Pythia.h>

#include <cstdio>
#include <filesystem>
#include <fstream>

#include "HectorPythia8/LHEHandler.h"

using namespace hector;

namespace {
  /// Write a minimal LHEF (v1) file with u ubar -> mu- mu+ events at sqrt(s) = 13 TeV
  void writeLHE(const std::string& path, size_t num_events) {
    std::ofstream out(path);
    out << "<LesHouchesEvents version=\"1.0\">\n<init>\n"
        << "2212 2212 6500. 6500. 0 0 247000 247000 3 1\n"
        << "1.5 0.01 1.5 1\n</init>\n";
    for (size_t i = 0; i < num_events; ++i) {
      const double sign = (i % 2 == 0) ? +1. : -1.;
      out << "<event>\n4 1 1.5 650. 0.0078 0.118\n"
          << "2 -1 0 0 501 0 0. 0. 650. 650. 0. 0. 9.\n"
          << "-2 -1 0 0 0 501 0. 0. -650. 650. 0. 0. 9.\n"
          << "13 1 1 2 0 0 " << sign * 650. << " 0. 0. 650. 0. 0. 9.\n"
          << "-13 1 1 2 0 0 " << -sign * 650. << " 0. 0. 650. 0. 0. 9.\n"
          << "</event>\n";
    }
    out << "</LesHouchesEvents>\n";
  }

  size_t countMuons(const Particles& parts) {
    size_t num = 0;
    for (const auto& part : parts)
      num += (std::abs(part.pdgId()) == 13);
    return num;
  }
}  // namespace

/// \test Les Houches file reading, as a generator
int main() {
  H_TEST_EXIT_GUARD;
  Exception::setLoggingThreshold(ExceptionType::fatal);

  const std::string path = (std::filesystem::temp_directory_path() / "hector_test_events.lhe").string();
  const size_t num_events = 3;
  writeLHE(path, num_events);
  const Reference ref{6500., 0.938272046, 1};
  // the shower and hadronisation are disabled to retrieve the hard process
  const std::vector<std::string> commands{"PartonLevel:all = off", "HadronLevel:all = off", "Print:quiet = on"};

  //--- generic reader
  {
    pythia8::LHE reader(path, ref, commands);
    H_TEST_EQUAL(reader.beam1PDGId(), 2212, "first beam particle");
    H_TEST_EQUAL(reader.beam2PDGid(), 2212, "second beam particle");
    H_TEST_SET_PRECISION(1.e-3);
    H_TEST_EQUIV(reader.beam1Energy(), 6500., "first beam energy");
    Particles parts;
    size_t num = 0;
    while (reader.nextEvent(parts)) {
      ++num;
      H_TEST_EQUAL(countMuons(parts), 2, "two final-state muons in event " + std::to_string(num));
      if (num > 10)
        break;  // (the end of the file must be detected)
    }
    H_TEST_EQUAL(num, num_events, "all events read, then the end of the file reached");
    H_TEST(!reader.nextEvent(parts), "no event after the end of the file");
    H_TEST(parts.empty(), "no particle after the end of the file");
  }

  //--- as a generator
  H_TEST(GeneratorsFactory::get().has("lhe"), "lhe generator registered");
  H_TEST_EXCEPT([&] { GeneratorsFactory::get().build("lhe", ref, {}); }, "missing file path");
  H_TEST_EXCEPT([&] { GeneratorsFactory::get().build("lhe", ref, {"/does/not/exist.lhe"}); }, "missing file");
  {
    auto gen = GeneratorsFactory::get().build("lhe", ref, {path, commands[0], commands[1], commands[2]});
    for (size_t i = 0; i < num_events; ++i) {
      const auto stable = gen->generate(true);
      H_TEST_EQUAL(countMuons(stable), 2, "generated event " + std::to_string(i));
    }
    H_TEST(gen->crossSection() > 0., "cross section");
    H_TEST_EXCEPT([&] { gen->generate(true); }, "reading past the end of the file");
  }
  {
    auto gen = GeneratorsFactory::get().build("lhe", ref, {path, commands[0], commands[1], commands[2]});
    const auto full = gen->generate(false), stable = gen->generate(true);
    H_TEST(full.size() >= stable.size(), "full record contains the stable particles");
    H_TEST_EXCEPT([&] { gen->diffractiveProton(); }, "no proton in a dimuon event");
  }
  std::remove(path.c_str());

  H_TEST_SUMMARY();
}
