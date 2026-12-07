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

#ifndef Hector_Utils_Test_h
#define Hector_Utils_Test_h

#include <cmath>
#include <cstdlib>
#include <iostream>
#include <sstream>

#include "Hector/Exception.h"

/// Minimal unit-testing helpers: each check is counted, and H_TEST_SUMMARY() gives the process exit code
/// \code
/// int main() {
///   H_TEST_EXIT_GUARD;
///   H_TEST(1 + 1 == 2, "arithmetics");
///   H_TEST_EQUAL(std::string("a") + "b", "ab", "concatenation");
///   H_TEST_EQUIV(std::sqrt(2.) * std::sqrt(2.), 2., "square root");
///   H_TEST_EXCEPT([] { throw H_ERROR << "oops"; }, "raises an exception");
///   H_TEST_SUMMARY();
/// }
/// \endcode
namespace hector::test {
  inline bool debug = false;            ///< Also print the checks that passed?
  inline double precision = 1.e-6;      ///< Absolute tolerance of H_TEST_EQUIV
  inline double failure_tolerance = 0.; ///< Fraction of failing checks to tolerate
  inline unsigned int num_total = 0;    ///< Number of checks run so far
  inline unsigned int num_passed = 0;   ///< Number of checks that passed
  inline bool summary_reached = false;  ///< Was the summary reached before the end of the program?

  /// Register the outcome of a check
  inline void record(bool passed, const std::string& name, const std::string& info = "") {
    ++num_total;
    if (passed) {
      ++num_passed;
      if (debug)
        std::cout << "\033[32;1mPassed\033[0m: " << name << std::endl;
    } else
      std::cerr << "\033[31;1mFAILED\033[0m: " << name << (info.empty() ? "" : " (" + info + ")") << std::endl;
  }

  /// Print the summary of the tests, and return the exit code: 0 if the failures are within the tolerance
  inline int summary() {
    summary_reached = true;
    const unsigned int num_failed = num_total - num_passed;
    const bool ok = num_failed <= failure_tolerance * num_total;
    std::cout << (ok ? "\033[32;1m" : "\033[31;1m") << num_passed << " out of " << num_total << " tests passed."
              << "\033[0m" << std::endl;
    return ok ? 0 : (num_failed ? static_cast<int>(num_failed) : 1);
  }

  /// Run a function which is expected to throw an hector::Exception (logging being silenced)
  template <typename F>
  bool raises(F&& f) {
    const auto threshold = Exception::loggingThreshold();
    Exception::setLoggingThreshold(ExceptionType::fatal);
    bool out = false;
    try {
      f();
    } catch (const Exception&) {
      out = true;
    }
    Exception::setLoggingThreshold(threshold);
    return out;
  }

  /// Make sure the program does not exit (e.g. through a stray exit() or an uncaught exception) before the summary
  inline void exit_guard() {
    std::atexit([] {
      if (!summary_reached) {
        std::cerr << "Program terminated before the tests summary was reached! Failing." << std::endl;
        std::_Exit(1);
      }
    });
  }
}  // namespace hector::test

/// Check that a condition is true
#define H_TEST(cond, name) hector::test::record((cond), (name), "condition: " #cond)
/// Check that two values are equal
#define H_TEST_EQUAL(a, b, name)                                                                  \
  {                                                                                               \
    const auto h_a = (a);                                                                         \
    const auto h_b = (b);                                                                         \
    std::ostringstream h_os;                                                                      \
    h_os << h_a << " != " << h_b;                                                                 \
    hector::test::record(h_a == h_b, (name), h_os.str());                                         \
  }
/// Check that two numbers are equal, up to hector::test::precision
#define H_TEST_EQUIV(a, b, name)                                                                  \
  {                                                                                               \
    const double h_a = (a), h_b = (b);                                                            \
    std::ostringstream h_os;                                                                      \
    h_os << h_a << " != " << h_b << " (precision: " << hector::test::precision << ")";           \
    hector::test::record(std::fabs(h_a - h_b) <= hector::test::precision, (name), h_os.str());   \
  }
/// Check that a function (callable without arguments) throws an hector::Exception
#define H_TEST_EXCEPT(seq, name) hector::test::record(hector::test::raises(seq), (name), "no exception raised")
/// Set the tolerance of H_TEST_EQUIV
#define H_TEST_SET_PRECISION(prec) hector::test::precision = (prec)
/// Also print the checks which pass
#define H_TEST_DEBUG hector::test::debug = true
/// Set the tolerated fraction of failing checks
#define H_TEST_SET_FAILURE_TOLERANCE(rate) hector::test::failure_tolerance = (rate)
/// Fail the program if it exits without having reached the summary
#define H_TEST_EXIT_GUARD hector::test::exit_guard()
/// Print the summary and return the exit code from main
#define H_TEST_SUMMARY() return hector::test::summary()

#endif
