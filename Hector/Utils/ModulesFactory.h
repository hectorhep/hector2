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

#ifndef Hector_Utils_ModulesFactory_h
#define Hector_Utils_ModulesFactory_h

#include <functional>
#include <map>
#include <memory>
#include <mutex>
#include <string>
#include <vector>

#include "Hector/Exception.h"

namespace hector {
  /// A registry of named modules deriving from a common base class
  ///
  /// Modules register themselves at load time (static initialisation of their translation unit) with
  /// one of the REGISTER_* macros, and are built by name with a fixed list of constructor arguments:
  /// \code
  /// auto quad = ElementsFactory::get().build("hquadrupole", "MQXA.1R5", 23.5, 6.37, -0.0123);
  /// \endcode
  /// \note The registry is a function-local static: it is safe to register from any static initialiser,
  ///       whatever the link order. All operations are protected by a mutex.
  /// \tparam T Base class of the modules
  /// \tparam Args Arguments of the modules builders
  template <typename T, typename... Args>
  // default visibility: the registry must be unique across shared objects (e.g. Python modules, built with hidden visibility)
  class __attribute__((visibility("default"))) ModulesFactory {
  public:
    typedef std::unique_ptr<T> Ptr;               ///< Pointer to a built module
    typedef std::function<Ptr(Args...)> Builder;  ///< Module builder

    /// Retrieve the unique registry for this base class and builder signature
    /// \note Defined out of line (see src/Utils/ModulesFactory.cc), in the library only: an inline definition could be
    ///       inlined in a shared object compiled with hidden visibility (e.g. the Python module), which would then use
    ///       its own, empty, copy of the registry. A new factory needs an explicit instantiation in that file.
    static ModulesFactory& get();

    /// Register a new module
    /// \param[in] name Unique (case-sensitive) name of the module
    /// \param[in] builder Function building the module from its arguments
    /// \param[in] description Short human-readable description
    /// \return Always true (so that it can initialise a static variable)
    /// \throw Exception if the name is empty or already registered
    bool registerModule(const std::string& name, Builder builder, const std::string& description = "") {
      if (name.empty() || !builder)
        throw H_ERROR << "Attempt to register an invalid module (empty name or builder).";
      std::lock_guard<std::mutex> lock(mutex_);
      if (!modules_.emplace(name, Entry{std::move(builder), description}).second)
        throw H_ERROR << "A module with name \"" << name << "\" is already registered.";
      return true;
    }
    /// Is a module registered with this name?
    bool has(const std::string& name) const {
      std::lock_guard<std::mutex> lock(mutex_);
      return modules_.count(name) > 0;
    }
    /// Names of all registered modules, in alphabetical order
    std::vector<std::string> modules() const {
      std::lock_guard<std::mutex> lock(mutex_);
      std::vector<std::string> out;
      for (const auto& kv : modules_)
        out.emplace_back(kv.first);
      return out;
    }
    /// Description of a registered module
    std::string describe(const std::string& name) const { return entry(name).description; }

    /// Build a module by name
    /// \throw Exception if the module is unknown (the message lists the available ones), or if its builder fails
    Ptr build(const std::string& name, Args... args) const { return entry(name).builder(std::forward<Args>(args)...); }

    ModulesFactory(const ModulesFactory&) = delete;
    ModulesFactory& operator=(const ModulesFactory&) = delete;

  private:
    ModulesFactory() = default;
    struct Entry {
      Builder builder;
      std::string description;
    };
    Entry entry(const std::string& name) const {
      std::lock_guard<std::mutex> lock(mutex_);  // copy, such that the builder runs unlocked
      const auto it = modules_.find(name);
      if (it == modules_.end()) {
        std::string available;
        for (const auto& kv : modules_)
          available += " " + kv.first;
        throw H_ERROR << "Unknown module \"" << name << "\". Registered modules:" << available << ".";
      }
      return it->second;
    }
    mutable std::mutex mutex_;
    std::map<std::string, Entry> modules_;
  };

  /// Load a shared library (e.g. an add-on) at runtime, such that the modules it registers become available
  /// \param[in] name Library name or path (e.g. "libHectorPythia8.so")
  /// \throw Exception if the library could not be loaded
  /// \note Loading the same library twice is harmless
  void loadLibrary(const std::string& name);
}  // namespace hector

#define H_MODULE_CAT_(a, b) a##b
#define H_MODULE_CAT(a, b) H_MODULE_CAT_(a, b)

/// Register a module in a factory (given by its typedef, e.g. ElementsFactory) with a custom builder
#define H_REGISTER_MODULE(factory, name, builder, description)                                                      \
  namespace {                                                                                                       \
    [[maybe_unused]] const bool H_MODULE_CAT(h_registered_,                                                         \
                                             __LINE__) = factory::get().registerModule(name, builder, description); \
  }

#endif
