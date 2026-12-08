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

#include <cmath>
#include <cstdlib>
#include <filesystem>
#include <fstream>
#include <iostream>
#include <sstream>

#include "Hector/Utils/Test.h"

using namespace hector::test;

TempFile::TempFile(const std::string& content, const std::string& name)
    : path((std::filesystem::temp_directory_path() / name).string()) {
  std::ofstream(path) << content;
}

TempFile::~TempFile() { std::remove(path.c_str()); }

namespace hector::test {
  void record(bool passed, const std::string& name, const std::string& info) {
    ++num_total;
    if (passed) {
      ++num_passed;
      if (debug)
        std::cout << "\033[32;1mPassed\033[0m: " << name << std::endl;
    } else
      std::cerr << "\033[31;1mFAILED\033[0m: " << name << (info.empty() ? "" : " (" + info + ")") << std::endl;
  }

  int summary() {
    summary_reached = true;
    const unsigned int num_failed = num_total - num_passed;
    const bool ok = num_failed <= failure_tolerance * num_total;
    std::cout << (ok ? "\033[32;1m" : "\033[31;1m") << num_passed << " out of " << num_total << " tests passed."
              << "\033[0m" << std::endl;
    return ok ? 0 : (num_failed ? static_cast<int>(num_failed) : 1);
  }

  void exit_guard() {
    std::atexit([] {
      if (!summary_reached) {
        std::cerr << "Program terminated before the tests summary was reached! Failing." << std::endl;
        std::_Exit(1);
      }
    });
  }
}  // namespace hector::test
