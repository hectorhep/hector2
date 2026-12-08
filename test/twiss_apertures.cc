/*
 *  Hector: a beamline propagation tool
 *  Copyright (C) 2026  Laurent Forthomme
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

#include <cstdio>
#include <filesystem>
#include <fstream>
#include <sstream>

#include "Hector/Beamline.h"
#include "Hector/Exception.h"
#include "Hector/IO/TwissHandler.h"
#include "Hector/Utils/Test.h"
#include "fixtures.h"

using namespace hector;

namespace {
  /// Parse the synthetic table, where the aperture of the first quadrupole after the IP is replaced
  aperture::AperturePtr parsed(const std::string& definition) {
    std::ifstream in(fixtures::synthetic);
    std::ostringstream os;
    os << in.rdbuf();
    auto text = os.str();
    const std::string original = "\"RECTANGLE\" 0.04 0.04 0 0";
    const auto pos = text.find(original);
    if (pos == std::string::npos)
      throw H_ERROR << "Unexpected fixture content.";
    text.replace(pos, original.size(), definition);
    const auto path = (std::filesystem::temp_directory_path() / "hector_twiss_aperture.tfs").string();
    std::ofstream(path) << text;
    aperture::AperturePtr aper;
    try {
      const io::Twiss parser(path, "IP5");
      if (const auto* found = parser.beamline()->get("MQ.A.R5")->aperture())
        aper = found->clone();  // (the beamline does not outlive this scope)
    } catch (...) {
      std::remove(path.c_str());
      throw;
    }
    std::remove(path.c_str());
    return aper;
  }
}  // namespace

/// \test Aperture shapes retrieved from the Twiss tables (MAD-X aperture types)
int main() {
  H_TEST_EXIT_GUARD;
  Exception::setLoggingThreshold(ExceptionType::fatal);
  H_TEST_SET_PRECISION(1.e-6);

  {  // circular aperture
    const auto a = parsed("\"CIRCLE\" 0.03 0 0 0");
    H_TEST(a && a->type() == aperture::aCircularAperture, "circle");
  }
  {  // rectangular-elliptic aperture
    const auto a = parsed("\"RECTELLIPSE\" 0.05 0.04 0.03 0.06");
    H_TEST(a && a->type() == aperture::aRectEllipticAperture, "rectellipse");
    H_TEST_EQUIV(a->limits().x(), 0.03, "rectellipse: limit x");
    H_TEST_EQUIV(a->limits().y(), 0.04, "rectellipse: limit y");
  }
  {  // an undefined (null) dimension does not close the aperture
    const auto a = parsed("\"RECTELLIPSE\" 0 0.04 0.03 0.06");
    H_TEST(a != nullptr, "rectellipse with a null half-width");
    H_TEST(a->contains(TwoVector(0.02, 0.)), "rectellipse with a null half-width: accepts the beam");
    H_TEST_EQUIV(a->limits().x(), 0.03, "rectellipse with a null half-width: limit x");
  }
  {  // LHC screen
    const auto a = parsed("\"LHCSCREEN\" 0.05 0.03 0.04 0");
    H_TEST(a && a->type() == aperture::aRectCircularAperture, "lhcscreen");
    H_TEST_EQUIV(a->limits().x(), 0.04, "lhcscreen: limit x");
    H_TEST_EQUIV(a->limits().y(), 0.03, "lhcscreen: limit y");
  }
  {  // race-track aperture
    const auto a = parsed("\"RACETRACK\" 0.03 0.01 0.01 0");
    H_TEST(a && a->type() == aperture::aRaceTrackAperture, "racetrack");
    H_TEST_EQUIV(a->limits().x(), 0.04, "racetrack: limit x");
    H_TEST_EQUIV(a->limits().y(), 0.02, "racetrack: limit y");
  }
  H_TEST(parsed("\"NONE\" 0 0 0 0") == nullptr, "no aperture");
  H_TEST(parsed("\"MARGUERITE\" 0.05 0.03 0.04 0") == nullptr, "unsupported aperture type: no aperture");

  H_TEST_SUMMARY();
}
