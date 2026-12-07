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

#include <iomanip>
#include <iostream>
#include <mutex>

#include "Hector/Exception.h"
#include "Hector/Utils/String.h"

namespace hector {
  namespace {
    std::atomic<ExceptionType> logging_threshold{ExceptionType::info};

    /// Plain-text name of an exception type
    const char* typeName(ExceptionType type) {
      switch (type) {
        case ExceptionType::debug:
          return "debug";
        case ExceptionType::info:
          return "info";
        case ExceptionType::warning:
          return "warning";
        case ExceptionType::fatal:
          return "fatal";
        case ExceptionType::undefined:
        default:
          return "undefined";
      }
    }
    /// Serialise the output of concurrent threads
    std::mutex& outputMutex() {
      static std::mutex mutex;
      return mutex;
    }
  }  // namespace
}  // namespace hector

using namespace hector;

Exception::Exception(const std::string& from, ExceptionType type, int id)
    : from_(from), type_(type), error_num_(id), log_on_destruction_(true) {}

Exception::Exception(const Exception& rhs)
    // std::ios_base::ate: further messages are appended to the copied one instead of overwriting it
    : message_(rhs.message_.str(), std::ios_base::out | std::ios_base::ate),
      from_(rhs.from_),
      type_(rhs.type_),
      error_num_(rhs.error_num_),
      log_on_destruction_(false) {
  rhs.log_on_destruction_ = false;  // the message now lives in the copy (e.g. the thrown object)
}

Exception::~Exception() noexcept {
  // never exit() nor throw from a destructor: a library must not terminate its host process
  if (!log_on_destruction_)
    return;
  try {
    dump(std::cerr);
  } catch (...) {
  }
}

const char* Exception::what() const noexcept {
  try {
    what_ = message_.str();
    return what_.c_str();
  } catch (...) {
    return "hector::Exception";
  }
}

const std::string Exception::typeString() const {
  switch (type_) {
    case ExceptionType::debug:
      return colourise("Debug:", Colour::yellow, Modifier::reverse);
    case ExceptionType::warning:
      return colourise("Warning:", Colour::blue, Modifier::bold);
    case ExceptionType::info:
      return colourise("Info:", Colour::green, Modifier::bold);
    case ExceptionType::fatal:
      return colourise("Error", Colour::red, Modifier::bold);
    case ExceptionType::undefined:
    default:
      return colourise("Undefined exception", Colour::reset, Modifier::reverse);
  }
}

ExceptionType Exception::loggingThreshold() { return logging_threshold.load(); }

void Exception::setLoggingThreshold(ExceptionType type) { logging_threshold.store(type); }

void Exception::dump(std::ostream& os) const {
  if (type_ < loggingThreshold())
    return;
  std::ostringstream out;
  out << typeString();
  switch (type_) {
    case ExceptionType::info:
      out << "\t" << message_.str() << "\n";
      break;
    case ExceptionType::debug:
    case ExceptionType::warning:
      out << " " << colourise(from_, Colour::reset, Modifier::underline) << "\n\t" << message_.str() << "\n";
      break;
    case ExceptionType::undefined:
    case ExceptionType::fatal: {
      const std::string sep(80, '-');
      out << sep << "\n"
          << " occurred at " << now() << "\n";
      if (!from_.empty())
        out << "  raised by: " << colourise(from_, Colour::reset, Modifier::underline) << "\n";
      if (errorNumber() != 0)
        out << "  error #" << error_num_ << "\n";
      out << "\n" << message_.str() << "\n" << sep << "\n";
    } break;
  }
  std::lock_guard<std::mutex> lock(outputMutex());
  os << out.str() << std::flush;
}

const std::string Exception::oneLine() const {
  return std::string("[") + typeName(type_) + "] ::: " + from_ + " ::: " + message_.str();
}
