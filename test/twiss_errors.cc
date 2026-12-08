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

#include <cstdio>
#include <filesystem>

#include "Hector/Beamline.h"
#include "Hector/Exception.h"
#include "Hector/IO/TwissHandler.h"
#include "Hector/Utils/String.h"
#include "Hector/Utils/Test.h"
#include "fixtures.h"

using namespace hector;

namespace {
  /// Number of elements (but the interaction point) of a beamline, and the position of the closest/furthest one
  size_t numElementsAfterIP(const Beamline& bl) { return bl.numElements() - 1; }
}  // namespace

/// \test Parsing of damaged Twiss tables, and of the s-window of the beamline to retrieve
int main() {
  H_TEST_EXIT_GUARD;
  Exception::setLoggingThreshold(ExceptionType::fatal);

  const std::string synthetic = readFile(fixtures::synthetic);
  H_TEST(!synthetic.empty(), "fixture read");

  //--- the unmodified table is parsed (reference for the damaged ones)
  {
    const test::TempFile ok(synthetic, "hector_twiss_ok.tfs");
    H_TEST(io::Twiss(ok.path, "IP5").beamline() != nullptr, "unmodified copy");
  }

  //--- damaged tables
  {  // one column missing on one row
    const test::TempFile truncated(
        replaced(synthetic, " \"MQ.B.R5\" \"QUADRUPOLE\" 130 2", " \"MQ.B.R5\" \"QUADRUPOLE\" 130"),
        "hector_twiss_truncated.tfs");
    H_TEST_EXCEPT([&] { io::Twiss(truncated.path, "IP5"); }, "row with a missing column");
  }
  {  // unknown column type
    const test::TempFile unknown_type(replaced(synthetic, "%le", "%zz"), "hector_twiss_type.tfs");
    H_TEST_EXCEPT([&] { io::Twiss(unknown_type.path, "IP5"); }, "unknown column type");
  }
  {  // no element at all
    const test::TempFile header_only(synthetic.substr(0, synthetic.find(" \"MQ.A.L5\"")), "hector_twiss_header.tfs");
    H_TEST_EXCEPT([&] { io::Twiss(header_only.path, "IP5"); }, "table without any element");
  }
  {  // empty Twiss file
    const test::TempFile empty("", "hector_twiss_empty.tfs");
    H_TEST_EXCEPT([&] { io::Twiss(empty.path, "IP5"); }, "empty file");
  }

  //--- s-window: elements are selected relatively to the interaction point
  const io::Twiss full(fixtures::synthetic, "IP5");
  const io::Twiss shorter(fixtures::synthetic, "IP5", 60.);
  H_TEST(numElementsAfterIP(*shorter.rawBeamline()) < numElementsAfterIP(*full.rawBeamline()), "max s: fewer elements");
  H_TEST(shorter.rawBeamline()->get("MQ.A.R5")->s() == 10., "max s: first elements kept");
  const io::Twiss shifted(fixtures::synthetic, "IP5", 150., 25.);
  for (const auto& elem : shifted.rawBeamline()->elements())
    if (elem->name() != "IP5")
      H_TEST(elem->s() >= 25., "min s: no element before " + elem->name());
  H_TEST(numElementsAfterIP(*shifted.rawBeamline()) < numElementsAfterIP(*full.rawBeamline()), "min s: fewer elements");

  //--- interaction point name is case-insensitive, the table is not modified by the parsing
  H_TEST(io::Twiss(fixtures::synthetic, "ip5").beamline() != nullptr, "interaction point name case");
  H_TEST_EQUAL(readFile(fixtures::synthetic), synthetic, "fixture left untouched");

  H_TEST_SUMMARY();
}
