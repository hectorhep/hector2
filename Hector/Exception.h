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

#ifndef Hector_Exception_h
#define Hector_Exception_h

#include <atomic>
#include <exception>
#include <iosfwd>
#include <sstream>
#include <string>
#include <type_traits>
#include <utility>

#include "Hector/ExceptionType.h"

#define H_DEBUG hector::Exception(__PRETTY_FUNCTION__, hector::ExceptionType::debug)
#define H_INFO hector::Exception(__PRETTY_FUNCTION__, hector::ExceptionType::info)
#define H_WARNING hector::Exception(__PRETTY_FUNCTION__, hector::ExceptionType::warning)
#define H_ERROR hector::Exception(__PRETTY_FUNCTION__, hector::ExceptionType::fatal)

namespace hector {
  /// A simple exception handler
  class Exception : public std::exception {
  public:
    /// Construct an exception from a std::string description
    /// \param[in] from Method/function that raised the exception
    /// \param[in] desc Error message
    /// \param[in] type Type of exception encountered
    /// \param[in] id Error code associated to the exception
    explicit Exception(const std::string& from, ExceptionType type = ExceptionType::undefined, int id = 0);
    Exception(const Exception& rhs);  ///< Copy constructor

    /// Destruct the exception (logs the message if it was used as a logger and never thrown/copied)
    ~Exception() noexcept override;

    /// Append any streamable object to the message
    template <typename T>
    inline void append(const T& var) {
      message_ << var;
    }
    /// Apply a stream modifier (std::hex, ...) to the message
    inline void append(std::ios_base& (*f)(std::ios_base&)) { f(message_); }

    /// Lambda function handler
    template <typename T>
    inline Exception& log(T&& lam) {
      lam(*this);
      return *this;
    }

    /// Message carried by this exception (valid as long as the exception is alive and unmodified)
    const char* what() const noexcept override;

    inline const std::string from() const { return from_; }  ///< Method/function that raised the exception
    inline int errorNumber() const { return error_num_; }    ///< Error code associated to the exception
    inline ExceptionType type() const { return type_; }  ///< Type of exception encountered (info, warning, fatal error)
    const std::string typeString() const;                ///< Prettified (colourised) string of the exception type

    /// Minimal type of the exceptions that are logged (thread-safe: logging is the one setting that is process-wide)
    static ExceptionType loggingThreshold();
    static void setLoggingThreshold(ExceptionType type);  ///< Set the minimal type of the exceptions that are logged

    void dump(std::ostream& os) const;  ///< Print all information about this exception
    const std::string oneLine() const;  ///< Get a one-line description of the error

  protected:
    std::ostringstream message_;

  private:
    std::string from_;                              ///< Which function/method raised this exception
    ExceptionType type_{ExceptionType::undefined};  ///< Type of exception (defines behaviour)
    int error_num_{0};                              ///< Integer-type error number
    mutable bool log_on_destruction_{true};  ///< Is this object responsible for logging its message when destroyed?
    mutable std::string what_;               ///< Storage for what()
  };

  //----- Stream operators. They preserve the (derived) type of the exception, so that
  //      `throw MyException(...) << "..."` is not sliced to hector::Exception.

  /// Generic message feeder operator
  template <typename E,
            typename T,
            typename = std::enable_if_t<std::is_base_of<Exception, std::remove_reference_t<E> >::value> >
  inline E&& operator<<(E&& exc, const T& var) {
    exc.append(var);
    return std::forward<E>(exc);
  }
  /// Pipe modifier operator
  template <typename E, typename = std::enable_if_t<std::is_base_of<Exception, std::remove_reference_t<E> >::value> >
  inline E&& operator<<(E&& exc, std::ios_base& (*f)(std::ios_base&)) {
    exc.append(f);
    return std::forward<E>(exc);
  }
}  // namespace hector

#endif
