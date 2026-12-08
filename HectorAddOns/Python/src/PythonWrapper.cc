/*
 *  Hector: beamline propagation (Python bindings, built with pybind11)
 */

#include <Hector/Apertures/ApertureFactory.h>
#include <Hector/Beamline.h>
#include <Hector/Elements/ElementsFactory.h>
#include <Hector/Exception.h>
#include <Hector/IO/BeamlineFactory.h>
#include <Hector/IO/HBLFileHandler.h>
#include <Hector/IO/TwissHandler.h>
#include <Hector/Particle.h>
#include <Hector/ParticleStoppedException.h>
#include <Hector/Propagator.h>
#include <Hector/Reference.h>
#include <Hector/Utils/BeamProducer.h>
#include <Hector/Utils/ParticleGenerator.h>
#include <Hector/Utils/StateVector.h>
#include <pybind11/numpy.h>
#include <pybind11/pybind11.h>
#include <pybind11/stl.h>
#include <pybind11/stl_bind.h>

#include <map>
#include <memory>
#include <sstream>

namespace py = pybind11;
using namespace pybind11::literals;

PYBIND11_MAKE_OPAQUE(hector::Particles)

//----- transfer matrices are exchanged with Python as (single-precision) numpy arrays

namespace pybind11::detail {
  template <>
  struct type_caster<hector::Matrix> {
  public:
    PYBIND11_TYPE_CASTER(hector::Matrix, const_name("numpy.ndarray"));
    bool load(handle src, bool convert) {
      if (!convert && !isinstance<array>(src))
        return false;
      auto arr = array_t<float, array::forcecast>::ensure(src);
      if (!arr || arr.ndim() != 2)
        return false;
      value.resize(arr.shape(0), arr.shape(1));
      for (py::ssize_t i = 0; i < arr.shape(0); ++i)
        for (py::ssize_t j = 0; j < arr.shape(1); ++j)
          value(i, j) = *arr.data(i, j);
      return true;
    }
    static handle cast(const hector::Matrix& mat, return_value_policy, handle) {
      array_t<float> out({mat.rows(), mat.cols()});
      auto acc = out.mutable_unchecked<2>();
      for (Eigen::Index i = 0; i < mat.rows(); ++i)
        for (Eigen::Index j = 0; j < mat.cols(); ++j)
          acc(i, j) = mat(i, j);
      return out.release();
    }
  };
}  // namespace pybind11::detail

namespace {
  template <typename T>
  std::string to_string(const T& obj) {
    std::ostringstream os;
    os << obj;
    return os.str();
  }

  /// Map of the names and descriptions of all modules registered in a factory
  template <typename F>
  std::map<std::string, std::string> describe_modules(const F& factory) {
    std::map<std::string, std::string> out;
    for (const auto& name : factory.modules())
      out[name] = factory.describe(name);
    return out;
  }

  //--- Python-side overriding of the beamline elements
  class PyElement : public hector::element::Element {
  public:
    using hector::element::Element::Element;
    hector::element::ElementPtr clone() const override {
      PYBIND11_OVERRIDE_PURE(hector::element::ElementPtr, hector::element::Element, clone);
    }
    hector::Matrix matrix(const hector::LatticeContext& ctx, double eloss, double mp, int qp) const override {
      PYBIND11_OVERRIDE_PURE(hector::Matrix, hector::element::Element, matrix, ctx, eloss, mp, qp);
    }
  };

  /// Arithmetic operators of the (Eigen-derived) vector classes, whose operators return expression templates
  template <typename T, typename C>
  void add_vector_operators(C& cls) {
    cls.def(
           "__add__", [](const T& a, const T& b) { return T(a + b); }, py::is_operator())
        .def(
            "__sub__", [](const T& a, const T& b) { return T(a - b); }, py::is_operator())
        .def(
            "__neg__", [](const T& a) { return T(-a); }, py::is_operator())
        .def(
            "__iadd__",
            [](T& a, const T& b) -> T& {
              a += b;
              return a;
            },
            py::is_operator())
        .def(
            "__isub__",
            [](T& a, const T& b) -> T& {
              a -= b;
              return a;
            },
            py::is_operator());
  }

  /// Scalar multiplication (not defined for Lorentz vectors, where operator* is the dot product)
  template <typename T, typename C>
  void add_scaling(C& cls) {
    cls.def(
           "__mul__", [](const T& a, double f) { return T(a * static_cast<float>(f)); }, py::is_operator())
        .def("__rmul__", [](const T& a, double f) { return T(a * static_cast<float>(f)); }, py::is_operator());
  }

  /// Convert a Python 2-sequence into a 2-vector
  hector::TwoVector two_vector_from(const py::sequence& seq) {
    if (seq.size() != 2)
      throw py::value_error("A 2-vector needs exactly two components.");
    return hector::TwoVector(seq[0].cast<double>(), seq[1].cast<double>());
  }
}  // namespace

//----- AND HERE COMES THE MODULE

PYBIND11_MODULE(pyhector, m) {
  m.doc() = "Hector: a beamline propagation tool";

  //----- GENERAL HELPERS

  auto two_vector =
      py::class_<hector::TwoVector>(m, "TwoVector", "A generic 2-vector for planar coordinates")
          .def(py::init<double, double>(), "x"_a = 0., "y"_a = 0.)
          .def(py::init([](const py::sequence& seq) { return two_vector_from(seq); }))
          .def("__repr__",
               [](const hector::TwoVector& v) {
                 return "TwoVector(" + to_string(v.x()) + ", " + to_string(v.y()) + ")";
               })
          .def_property(
              "x", [](const hector::TwoVector& v) { return v.x(); }, &hector::TwoVector::setX, "Horizontal coordinate")
          .def_property(
              "y", [](const hector::TwoVector& v) { return v.y(); }, &hector::TwoVector::setY, "Vertical coordinate")
          .def_property_readonly("norm", [](const hector::TwoVector& v) { return v.norm(); }, "2-vector norm");
  add_vector_operators<hector::TwoVector>(two_vector);
  add_scaling<hector::TwoVector>(two_vector);
  py::implicitly_convertible<py::sequence, hector::TwoVector>();

  auto three_vector =
      py::class_<hector::ThreeVector>(m, "ThreeVector", "A generic 3-vector for spatial coordinates")
          .def(py::init<double, double, double>(), "x"_a = 0., "y"_a = 0., "z"_a = 0.)
          .def("__repr__",
               [](const hector::ThreeVector& v) {
                 return "ThreeVector(" + to_string(v.x()) + ", " + to_string(v.y()) + ", " + to_string(v.z()) + ")";
               })
          .def_property(
              "x",
              [](const hector::ThreeVector& v) { return v.x(); },
              &hector::ThreeVector::setX,
              "Horizontal coordinate")
          .def_property(
              "y", [](const hector::ThreeVector& v) { return v.y(); }, &hector::ThreeVector::setY, "Vertical coordinate")
          .def_property(
              "z",
              [](const hector::ThreeVector& v) { return v.z(); },
              &hector::ThreeVector::setZ,
              "Longitudinal coordinate")
          .def_property_readonly("norm", [](const hector::ThreeVector& v) { return v.norm(); }, "3-vector norm");
  add_vector_operators<hector::ThreeVector>(three_vector);
  add_scaling<hector::ThreeVector>(three_vector);

  auto lorentz_vector =
      py::class_<hector::LorentzVector>(m, "LorentzVector", "A generic 4-vector")
          .def(py::init<double, double, double, double>(), "x"_a = 0., "y"_a = 0., "z"_a = 0., "t"_a = 0.)
          .def("__repr__",
               [](const hector::LorentzVector& v) {
                 return "LorentzVector(" + to_string(v.x()) + ", " + to_string(v.y()) + ", " + to_string(v.z()) + ", " +
                        to_string(v.w()) + ")";
               })
          .def_property(
              "x",
              [](const hector::LorentzVector& v) { return v.x(); },
              &hector::LorentzVector::setX,
              "Horizontal coordinate")
          .def_property(
              "y",
              [](const hector::LorentzVector& v) { return v.y(); },
              &hector::LorentzVector::setY,
              "Vertical coordinate")
          .def_property(
              "z",
              [](const hector::LorentzVector& v) { return v.z(); },
              &hector::LorentzVector::setZ,
              "Longitudinal coordinate")
          .def_property(
              "t", [](const hector::LorentzVector& v) { return v.w(); }, &hector::LorentzVector::setT, "Time coordinate")
          .def_property(
              "px",
              [](const hector::LorentzVector& v) { return v.x(); },
              &hector::LorentzVector::setX,
              "Horizontal momentum")
          .def_property(
              "py",
              [](const hector::LorentzVector& v) { return v.y(); },
              &hector::LorentzVector::setY,
              "Vertical momentum")
          .def_property(
              "pz",
              [](const hector::LorentzVector& v) { return v.z(); },
              &hector::LorentzVector::setZ,
              "Longitudinal momentum")
          .def_property(
              "e", [](const hector::LorentzVector& v) { return v.w(); }, &hector::LorentzVector::setT, "Energy")
          .def_property_readonly("m", &hector::LorentzVector::m, "Invariant mass");
  add_vector_operators<hector::LorentzVector>(lorentz_vector);

  //----- EXCEPTIONS

  py::enum_<hector::ExceptionType>(m, "ExceptionType")
      .value("undefined", hector::ExceptionType::undefined)
      .value("debug", hector::ExceptionType::debug)
      .value("info", hector::ExceptionType::info)
      .value("warning", hector::ExceptionType::warning)
      .value("fatal", hector::ExceptionType::fatal);
  m.def("loggingThreshold", &hector::Exception::loggingThreshold, "Minimal severity of the logged exceptions");
  m.def("setLoggingThreshold",
        &hector::Exception::setLoggingThreshold,
        "type"_a,
        "Set the minimal severity of the logged exceptions");

  // the exceptions are (leaked, as they must outlive the interpreter finalisation) Python exception classes
  static py::exception<hector::Exception>& exception_type = *new py::exception<hector::Exception>(m, "Exception");
  static py::exception<hector::ParticleStoppedException>& stopped_type =
      *new py::exception<hector::ParticleStoppedException>(m, "ParticleStoppedException", exception_type.ptr());
  py::register_exception_translator([](std::exception_ptr ptr) {
    if (!ptr)
      return;
    try {
      std::rethrow_exception(ptr);
    } catch (const hector::ParticleStoppedException& e) {
      py::object exc = py::reinterpret_borrow<py::object>(stopped_type.ptr())(e.what());
      exc.attr("type") = py::cast(e.type());
      exc.attr("errorNumber") = e.errorNumber();
      exc.attr("origin") = e.from();
      exc.attr("stoppingElement") = py::cast(e.stoppingElement());
      PyErr_SetObject(stopped_type.ptr(), exc.ptr());
    } catch (const hector::Exception& e) {
      py::object exc = py::reinterpret_borrow<py::object>(exception_type.ptr())(e.what());
      exc.attr("type") = py::cast(e.type());
      exc.attr("errorNumber") = e.errorNumber();
      exc.attr("origin") = e.from();
      PyErr_SetObject(exception_type.ptr(), exc.ptr());
    }
  });

  //----- REFERENCE PARTICLE AND TRANSPORT MODEL

  py::class_<hector::Reference>(m, "Reference", "Reference (design) particle of a lattice")
      .def(py::init<>())
      .def(py::init([](double energy, double mass, int charge) { return hector::Reference{energy, mass, charge}; }),
           "energy"_a,
           "mass"_a = 0.938272046,
           "charge"_a = 1)
      .def_readwrite("energy", &hector::Reference::energy, "Energy (in GeV)")
      .def_readwrite("mass", &hector::Reference::mass, "Mass (in GeV/c2)")
      .def_readwrite("charge", &hector::Reference::charge, "Electric charge (in e)")
      .def_property_readonly("momentum", &hector::Reference::momentum, "Momentum (in GeV/c)")
      .def("energyFromXi", &hector::Reference::energyFromXi, "xi"_a)
      .def("xiFromEnergy", &hector::Reference::xiFromEnergy, "energy"_a)
      .def("validate", &hector::Reference::validate, "Check the consistency of the reference (raises if not)");
  py::class_<hector::TransportModel>(m, "TransportModel", "Choices made for the transport through the lattice")
      .def(py::init<>())
      .def_readwrite("relativeEnergy", &hector::TransportModel::relative_energy)
      .def_readwrite("energyDeviation", &hector::TransportModel::energy_deviation)
      .def_readwrite("dipoles", &hector::TransportModel::dipoles)
      .def_readwrite("kickers", &hector::TransportModel::kickers)
      .def_readwrite("sextupoles", &hector::TransportModel::sextupoles);
  py::class_<hector::LatticeContext>(m, "LatticeContext", "Reference particle and transport model")
      .def(py::init<>())
      .def_readwrite("reference", &hector::LatticeContext::reference)
      .def_readwrite("model", &hector::LatticeContext::model);

  //----- BEAM PROPERTIES

  py::class_<hector::StateVector>(m, "StateVector", "State vector of a particle: position, angles, energy and kick")
      .def(py::init<>())
      .def(py::init<const hector::LorentzVector&, const hector::TwoVector&>(),
           "momentum"_a,
           "position"_a = hector::TwoVector())
      .def(py::init<const hector::TwoVector&, const hector::TwoVector&, double, double>(),
           "position"_a,
           "angles"_a,
           "energy"_a,
           "kick"_a = 1.)
      .def("__repr__", [](const hector::StateVector& sv) { return to_string(sv); })
      .def_property("energy", &hector::StateVector::energy, &hector::StateVector::setEnergy, "Particle energy (in GeV)")
      .def_property("mass", &hector::StateVector::m, &hector::StateVector::setM, "Particle mass (in GeV/c2)")
      .def("xi", &hector::StateVector::xi, "e0"_a, "Particle momentum loss, for a given reference energy (in GeV)")
      .def("setXi",
           &hector::StateVector::setXi,
           "xi"_a,
           "e0"_a,
           "Set the momentum loss, for a given reference energy (in GeV)")
      .def_property(
          "momentum", &hector::StateVector::momentum, &hector::StateVector::setMomentum, "Particle 4-momentum")
      .def_property("kick", &hector::StateVector::kick, &hector::StateVector::setKick, "Kick")
      .def_property("position",
                    &hector::StateVector::position,
                    py::overload_cast<const hector::TwoVector&>(&hector::StateVector::setPosition),
                    "Particle transverse position (in metres)")
      .def_property("angles",
                    &hector::StateVector::angles,
                    py::overload_cast<const hector::TwoVector&>(&hector::StateVector::setAngles),
                    "Particle scattering angles (in radians)")
      .def_property("x", &hector::StateVector::x, &hector::StateVector::setX, "Horizontal coordinate (in metres)")
      .def_property("y", &hector::StateVector::y, &hector::StateVector::setY, "Vertical coordinate (in metres)")
      .def_property(
          "Tx", &hector::StateVector::Tx, &hector::StateVector::setTx, "Horizontal scattering angle (in radians)")
      .def_property(
          "Ty", &hector::StateVector::Ty, &hector::StateVector::setTy, "Vertical scattering angle (in radians)");

  py::class_<hector::Particle>(m, "Particle", "A particle, and its successive state vectors along the beamline")
      .def(py::init<const hector::StateVector&, double>(), "state_vector"_a, "s"_a = 0.)
      .def(py::init<const hector::LorentzVector&, int, int>(), "momentum"_a, "charge"_a, "pdg_id"_a = 2212)
      .def_static("fromMassCharge", &hector::Particle::fromMassCharge, "mass"_a, "charge"_a)
      .def("__repr__",
           [](const hector::Particle& part) {
             std::ostringstream os;
             part.dump(os);
             return os.str();
           })
      .def_property("pdgId", &hector::Particle::pdgId, &hector::Particle::setPDGid)
      .def_property("charge", &hector::Particle::charge, &hector::Particle::setCharge)
      .def_property_readonly("mass", &hector::Particle::mass)
      .def_property("physical", &hector::Particle::physical, &hector::Particle::setPhysical)
      .def("clear", &hector::Particle::clear, "Remove all state vectors but the first one")
      .def("addPosition",
           py::overload_cast<double, const hector::StateVector&, bool>(&hector::Particle::addPosition),
           "s"_a,
           "state_vector"_a,
           "stopped"_a = false)
      .def_property_readonly("firstS", &hector::Particle::firstS)
      .def_property_readonly("lastS", &hector::Particle::lastS)
      .def_property_readonly("firstStateVector", [](const hector::Particle& p) { return p.firstStateVector(); })
      .def_property_readonly("lastStateVector", [](const hector::Particle& p) { return p.lastStateVector(); })
      .def_property_readonly(
          "positions",
          [](hector::Particle& p) { return p.positions(); },
          "State vectors along the beamline (copy), as a dictionary {s: StateVector}")
      .def(
          "momentumAt",
          [](const hector::Particle& p, double s) { return hector::LorentzVector(p.momentumAt(s)); },
          "s"_a)
      .def("stateVectorAt", &hector::Particle::stateVectorAt, "s"_a);
  py::bind_vector<hector::Particles>(m, "Particles", "A list of particles (modified in place by the propagation)");

  //----- RANDOM DISTRIBUTIONS AND BEAM PRODUCERS

  // distributions are plain values (a variant on the C++ side): each of them can draw random values by itself
  const auto sample_values = [](const hector::beam::Distribution& dist, size_t num, std::uint64_t seed) {
    hector::beam::Generator gen(seed);
    std::vector<double> out;
    out.reserve(num);
    for (size_t i = 0; i < num; ++i)
      out.emplace_back(hector::beam::sample(dist, gen, i));
    return out;
  };
  const auto checked = [](auto dist) {  // distributions with invalid parameters cannot be built
    hector::beam::validate(hector::beam::Distribution(dist));
    return dist;
  };
  const auto bind_sampling = [&](auto& cls) {
    using T = typename std::decay_t<decltype(cls)>::type;
    cls.def(
        "sample",
        [sample_values](const T& dist, size_t num, std::uint64_t seed) {
          return sample_values(hector::beam::Distribution(dist), num, seed);
        },
        "num"_a = 1,
        "seed"_a = 1,
        "Draw random values (for a grid: its values, in order)");
  };
  using namespace hector::beam;
  // limits are stored as a sorted pair: the lower one is the first
  const auto ordered = [](double min, double max) {  // (a set would silently sort inverted limits)
    if (max < min)
      throw H_ERROR << "Inverted limits: [" << min << ", " << max << "].";
  };
  const auto lower = [](const auto& d) { return *d.range.begin(); };
  const auto upper = [](const auto& d) { return *d.range.rbegin(); };
  py::class_<Fixed> fixed(m, "Fixed", "A constant value");
  fixed.def(py::init([checked](double value) { return checked(Fixed{value}); }), "value"_a)
      .def_readwrite("value", &Fixed::value);
  bind_sampling(fixed);
  py::class_<Uniform> uniform(m, "Uniform", "A flat distribution");
  uniform.def(py::init([checked, ordered](double min, double max) {
             ordered(min, max);
             return checked(Uniform{{min, max}});
           }), "min"_a, "max"_a)
      .def_property_readonly("min", [lower](const Uniform& d) { return lower(d); })
      .def_property_readonly("max", [upper](const Uniform& d) { return upper(d); });
  bind_sampling(uniform);
  py::class_<Gaussian> gaussian(m, "Gaussian", "A gaussian distribution");
  gaussian.def(py::init([checked](double mean, double sigma) { return checked(Gaussian{mean, sigma}); }), "mean"_a, "sigma"_a)
      .def_readwrite("mean", &Gaussian::mean)
      .def_readwrite("sigma", &Gaussian::sigma);
  bind_sampling(gaussian);
  py::class_<PowerLaw> power_law(m, "PowerLaw", "A power law x^-alpha between two limits");
  power_law
      .def(py::init([checked, ordered](double alpha, double min, double max) {
             ordered(min, max);
             return checked(PowerLaw{alpha, {min, max}});
           }),
           "alpha"_a,
           "min"_a,
           "max"_a)
      .def_readwrite("alpha", &PowerLaw::alpha)
      .def_property_readonly("min", [lower](const PowerLaw& d) { return lower(d); })
      .def_property_readonly("max", [upper](const PowerLaw& d) { return upper(d); });
  bind_sampling(power_law);
  py::class_<Histogram> histogram(m, "Histogram", "A binned distribution");
  histogram.def(py::init<const std::vector<double>&, const std::vector<double>&>(), "edges"_a, "weights"_a);
  bind_sampling(histogram);
  py::class_<Grid> grid(m, "Grid", "A regular grid of values, to scan a parameter");
  grid.def(py::init([checked, ordered](double min, double max, unsigned int num_points) {
             ordered(min, max);
             return checked(Grid{{min, max}, num_points});
           }),
           "min"_a,
           "max"_a,
           "num_points"_a)
      .def_property_readonly("min", [lower](const Grid& d) { return lower(d); })
      .def_property_readonly("max", [upper](const Grid& d) { return upper(d); })
      .def_readwrite("num_points", &Grid::num_points);
  bind_sampling(grid);

  py::class_<GunParameters>(
      m, "GunParameters", "Configuration of a beam gun: the distribution of the particles properties")
      .def(py::init([](std::uint64_t seed,
                       const Distribution& s,
                       const Distribution& x,
                       const Distribution& y,
                       const Distribution& tx,
                       const Distribution& ty,
                       const Distribution& xi,
                       const std::optional<Distribution>& energy,
                       const std::optional<double>& mass,
                       const std::optional<int>& charge,
                       int pdg_id) {
             GunParameters params{seed, s, x, y, tx, ty, xi, energy, mass, charge, pdg_id};
             params.validate();
             return params;
           }),
           "seed"_a = 1,
           py::arg_v("s", Distribution(Fixed{0.}), "Fixed(0.)"),
           py::arg_v("x", Distribution(Fixed{0.}), "Fixed(0.)"),
           py::arg_v("y", Distribution(Fixed{0.}), "Fixed(0.)"),
           py::arg_v("tx", Distribution(Fixed{0.}), "Fixed(0.)"),
           py::arg_v("ty", Distribution(Fixed{0.}), "Fixed(0.)"),
           py::arg_v("xi", Distribution(Fixed{0.}), "Fixed(0.)"),
           "energy"_a = std::nullopt,
           "mass"_a = std::nullopt,
           "charge"_a = std::nullopt,
           "pdgId"_a = 2212)
      .def_readwrite("seed", &GunParameters::seed)
      .def_readwrite("s", &GunParameters::s)
      .def_readwrite("x", &GunParameters::x)
      .def_readwrite("y", &GunParameters::y)
      .def_readwrite("tx", &GunParameters::tx)
      .def_readwrite("ty", &GunParameters::ty)
      .def_readwrite("xi", &GunParameters::xi)
      .def_readwrite("energy", &GunParameters::energy)
      .def_readwrite("mass", &GunParameters::mass)
      .def_readwrite("charge", &GunParameters::charge)
      .def_readwrite("pdgId", &GunParameters::pdg_id);

  py::class_<hector::ParticleGenerator>(m, "ParticleGenerator", "A generic source of particles")
      .def("generate",
           &hector::ParticleGenerator::generate,
           "Generate one event (a list of particles)",
           py::arg("stable") = false);
  py::class_<GunGenerator, hector::ParticleGenerator>(m, "GunGenerator", "A beam gun, one particle per event")
      .def(py::init<const hector::Reference&, const GunParameters&>(), "reference"_a, "parameters"_a = GunParameters())
      .def("shoot", &GunGenerator::shoot, "Shoot a single particle")
      .def("seed", &GunGenerator::seed, "seed"_a, "Reset the random number generator and the event counter")
      .def_property_readonly("reference", &GunGenerator::reference)
      .def_property("parameters", &GunGenerator::parameters, &GunGenerator::setParameters, "Configuration of the gun");

  //----- APERTURES

  py::enum_<hector::aperture::Type>(m, "ApertureType")
      .value("invalid", hector::aperture::Type::anInvalidAperture)
      .value("rectangular", hector::aperture::Type::aRectangularAperture)
      .value("elliptic", hector::aperture::Type::anEllipticAperture)
      .value("circular", hector::aperture::Type::aCircularAperture)
      .value("rectElliptic", hector::aperture::Type::aRectEllipticAperture)
      .value("rectCircular", hector::aperture::Type::aRectCircularAperture)
      .value("raceTrack", hector::aperture::Type::aRaceTrackAperture)
      .value("octagonal", hector::aperture::Type::anOctagonalAperture)
      .value("polygon", hector::aperture::Type::aPolygonAperture);

  py::class_<hector::aperture::Aperture, hector::aperture::AperturePtr>(
      m, "Aperture", "A beamline element aperture (built with buildAperture)")
      .def("__repr__", [](const hector::aperture::Aperture& ap) { return to_string(ap); })
      .def("clone", &hector::aperture::Aperture::clone, "Deep copy of this aperture")
      .def("contains",
           &hector::aperture::Aperture::contains,
           "position"_a,
           "Is a transverse position inside the aperture?")
      .def_property_readonly(
          "limits", &hector::aperture::Aperture::limits, "Transverse extension of the aperture (in metres)")
      .def_property_readonly("type", &hector::aperture::Aperture::type)
      .def_property_readonly("parameters", &hector::aperture::Aperture::parameters, "Shape parameters (in metres)")
      .def_property("position",
                    &hector::aperture::Aperture::position,
                    &hector::aperture::Aperture::setPosition,
                    "Barycentre position (coordinates in metres)")
      .def_property("x",
                    &hector::aperture::Aperture::x,
                    &hector::aperture::Aperture::setX,
                    "Horizontal barycentre coordinate (in metres)")
      .def_property("y",
                    &hector::aperture::Aperture::y,
                    &hector::aperture::Aperture::setY,
                    "Vertical barycentre coordinate (in metres)")
      .def("offset",
           &hector::aperture::Aperture::offset,
           "offset"_a,
           "Offset the barycentre by a given vertical-horizontal coordinate");

  //----- BEAMLINE ELEMENTS

  py::enum_<hector::element::Type>(m, "ElementType")
      .value("invalid", hector::element::Type::anInvalidElement)
      .value("marker", hector::element::Type::aMarker)
      .value("drift", hector::element::Type::aDrift)
      .value("monitor", hector::element::Type::aMonitor)
      .value("rectangularDipole", hector::element::Type::aRectangularDipole)
      .value("sectorDipole", hector::element::Type::aSectorDipole)
      .value("genericQuadrupole", hector::element::Type::aGenericQuadrupole)
      .value("verticalQuadrupole", hector::element::Type::aVerticalQuadrupole)
      .value("horizontalQuadrupole", hector::element::Type::anHorizontalQuadrupole)
      .value("sextupole", hector::element::Type::aSextupole)
      .value("multipole", hector::element::Type::aMultipole)
      .value("verticalKicker", hector::element::Type::aVerticalKicker)
      .value("horizontalKicker", hector::element::Type::anHorizontalKicker)
      .value("rectangularCollimator", hector::element::Type::aRectangularCollimator)
      .value("ellipticalCollimator", hector::element::Type::anEllipticalCollimator)
      .value("circularCollimator", hector::element::Type::aCircularCollimator)
      .value("collimator", hector::element::Type::aCollimator)
      .value("placeholder", hector::element::Type::aPlaceholder)
      .value("instrument", hector::element::Type::anInstrument)
      .value("solenoid", hector::element::Type::aSolenoid);

  py::class_<hector::element::Element, PyElement, hector::element::ElementPtr>(
      m, "Element", "A beamline element (built with buildElement, or derived in Python)")
      .def(py::init<const hector::element::Type&, const std::string&, double, double>(),
           "type"_a,
           "name"_a = "invalid element",
           "s"_a = 0.,
           "length"_a = 0.)
      .def("__repr__", [](const hector::element::Element& elem) { return to_string(elem); })
      .def("matrix",
           &hector::element::Element::matrix,
           "context"_a,
           "eloss"_a,
           "mp"_a = -1.,  // negative: the beam particles mass
           "qp"_a = 0,    // null: the beam particles charge
           "Transfer matrix (numpy array) for a particle with a given energy loss (in GeV), mass and charge")
      .def("clone", &hector::element::Element::clone, "Deep copy of this element")
      .def("fieldStrength",
           &hector::element::Element::fieldStrength,
           "context"_a,
           "eloss"_a,
           "mp"_a = -1.,
           "qp"_a = 0,
           "Magnetic strength, as seen by a particle with a given energy loss (in GeV), mass and charge")
      .def_property("name", &hector::element::Element::name, &hector::element::Element::setName)
      .def_property("type", &hector::element::Element::type, &hector::element::Element::setType)
      .def_property_readonly("typeName", &hector::element::Element::typeName)
      .def_property("s", &hector::element::Element::s, &hector::element::Element::setS)
      .def_property("length", &hector::element::Element::length, &hector::element::Element::setLength)
      .def_property("position", &hector::element::Element::position, &hector::element::Element::setPosition)
      .def_property("angles", &hector::element::Element::angles, &hector::element::Element::setAngles)
      .def_property("magneticStrength",
                    &hector::element::Element::magneticStrength,
                    &hector::element::Element::setMagneticStrength)
      .def_property("beta", &hector::element::Element::beta, &hector::element::Element::setBeta)
      .def_property("dispersion", &hector::element::Element::dispersion, &hector::element::Element::setDispersion)
      .def_property("relativePosition",
                    &hector::element::Element::relativePosition,
                    &hector::element::Element::setRelativePosition)
      .def_property(
          "aperture",
          [](const hector::element::Element& elem) -> hector::aperture::Aperture* { return elem.aperture(); },
          [](hector::element::Element& elem, const hector::aperture::AperturePtr& aper) { elem.setAperture(aper); },
          py::return_value_policy::reference_internal,
          "Aperture of the element (None if unlimited)")
      .def("offsetS",
           &hector::element::Element::offsetS,
           "offset"_a,
           "Offset the element longitudinal coordinate by a given distance")
      .def("offset",
           &hector::element::Element::offset,
           "offset"_a,
           "Offset the element (and its aperture) transversally")
      .def("tilt", &hector::element::Element::tilt, "angles"_a);

  //----- FACTORIES

  m.def(
      "elements",
      [] { return describe_modules(hector::ElementsFactory::get()); },
      "Registered beamline elements, with their description");
  m.def(
      "buildElement",
      [](const std::string& type, const std::string& name, double s, double length, double strength) {
        return hector::element::ElementPtr(hector::ElementsFactory::get().build(type, name, s, length, strength));
      },
      "type"_a,
      "name"_a,
      "s"_a = 0.,
      "length"_a = 0.,
      "strength"_a = 0.,
      "Build a beamline element from its registered type (see elements()): name, s (m), length (m), magnetic strength");
  m.def(
      "apertures",
      [] { return describe_modules(hector::AperturesFactory::get()); },
      "Registered aperture shapes, with their description");
  m.def(
      "buildAperture",
      [](const std::string& type, const std::vector<double>& shape, const hector::TwoVector& position) {
        return hector::aperture::AperturePtr(hector::AperturesFactory::get().build(type, shape, position));
      },
      "type"_a,
      "shape"_a,
      "position"_a = hector::TwoVector(),
      "Build an aperture from its registered shape (see apertures()), its shape parameters (m) and its position (m)");
  m.def(
      "generators",
      [] { return describe_modules(hector::GeneratorsFactory::get()); },
      "Registered particle generators, with their description");
  m.def(
      "buildGenerator",
      [](const std::string& type, const hector::Reference& ref, const std::vector<std::string>& settings) {
        return hector::GeneratorsFactory::get().build(type, ref, settings);
      },
      "type"_a,
      "reference"_a,
      "settings"_a = std::vector<std::string>{},
      "Build a particle generator from its registered type (see generators()), the reference particle, and "
      "generator-specific settings (e.g. Pythia8 commands)");
  m.def(
      "beamlineBuilders",
      [] { return describe_modules(hector::BeamlinesFactory::get()); },
      "Registered beamline construction algorithms, with their description");
  m.def(
      "buildBeamline",
      [](const std::string& type,
         const std::string& filename,
         const std::string& ip,
         const hector::LatticeContext& ctx) { return hector::BeamlinesFactory::get().build(type, filename, ip, ctx); },
      "type"_a,
      "filename"_a,
      "ip"_a = "",
      "context"_a = hector::LatticeContext(),
      "Build a beamline from a file with a registered algorithm (see beamlineBuilders())");
  m.def(
      "loadLibrary", &hector::loadLibrary, "name"_a, "Load a shared library (e.g. an add-on), registering its modules");

  //----- BEAMLINE

  py::class_<hector::Beamline>(m, "Beamline", "A collection of elements composing a beamline")
      .def(py::init<double, const hector::element::ElementPtr&>(), "length"_a, "ip"_a = nullptr)
      .def(py::init<const hector::Beamline&, bool>(), "beamline"_a, "copy_elements"_a = true)
      .def("__repr__",
           [](const hector::Beamline& bl) {
             std::ostringstream os;
             bl.dump(os, true);
             return os.str();
           })
      .def(
          "dump",
          [](const hector::Beamline& bl, bool show_drifts) {
            std::ostringstream os;
            bl.dump(os, show_drifts);
            return os.str();
          },
          "show_drifts"_a = true)
      .def_property(
          "length", &hector::Beamline::length, &hector::Beamline::setLength, "Total beamline length (in metres)")
      .def_property("interactionPoint",
                    &hector::Beamline::interactionPoint,
                    &hector::Beamline::setInteractionPoint,
                    "Bunch crossing element (place where collisions occur)")
      .def_property("context",
                    &hector::Beamline::context,
                    &hector::Beamline::setContext,
                    "Reference particle and transport model")
      .def_property("reference", &hector::Beamline::reference, &hector::Beamline::setReference)
      .def_property("model", &hector::Beamline::model, &hector::Beamline::setModel)
      .def_property("correctOverlaps", &hector::Beamline::correctOverlaps, &hector::Beamline::setCorrectOverlaps)
      .def_property_readonly(
          "elements", [](const hector::Beamline& bl) { return bl.elements(); }, "Collection of beamline elements")
      .def_property_readonly("numElements", &hector::Beamline::numElements)
      .def("__len__", &hector::Beamline::numElements)
      .def("matrix",
           &hector::Beamline::matrix,
           "eloss"_a,
           "mp"_a = -1.,
           "qp"_a = 0,
           "Propagation matrix (numpy array) for the full beamline")
      .def_static(
          "sequencedBeamline",
          [](const hector::Beamline& bl) { return hector::Beamline::sequencedBeamline(bl); },
          "beamline"_a,
          "Get the sequenced (spaces as drifts, propagation-safe) version of the beamline")
      .def("clear", &hector::Beamline::clear, "Clear the beamline from all its elements")
      .def("add", &hector::Beamline::add, "element"_a, "Add a single element into the beamline collection")
      .def(
          "get",
          [](const hector::Beamline& bl, const std::string& name) { return bl.get(name); },
          "name"_a,
          "Get a beamline element by its name")
      .def(
          "get",
          [](const hector::Beamline& bl, double s) { return bl.get(s); },
          "s"_a,
          "Get a beamline element by its s-position")
      .def("find", &hector::Beamline::find, "regex"_a, "Find all elements whose name matches a regular expression")
      .def("offsetElementsAfter", &hector::Beamline::offsetElementsAfter, "s"_a, "offset"_a)
      .def("tiltElementsAfter", &hector::Beamline::tiltElementsAfter, "s"_a, "angles"_a);

  //----- PROPAGATOR

  py::class_<hector::Propagator>(m, "Propagator", "Beamline propagation helper class")
      .def(py::init([](const hector::Beamline* bl, bool aperture_acceptance) {
             hector::Propagator::Options opts;
             opts.aperture_acceptance = aperture_acceptance;
             return std::make_unique<hector::Propagator>(bl, opts);
           }),
           "beamline"_a,
           "aperture_acceptance"_a = true,
           py::keep_alive<1, 2>())
      .def("propagate",
           py::overload_cast<hector::Particle&, double>(&hector::Propagator::propagate, py::const_),
           "particle"_a,
           "s_max"_a,
           "Propagate a single particle into the beamline (raises ParticleStoppedException if it is stopped)")
      .def("propagate",
           py::overload_cast<hector::Particles&, double>(&hector::Propagator::propagate, py::const_),
           "particles"_a,
           "s_max"_a,
           "Propagate a collection of particles into the beamline")
      .def("stopped",
           &hector::Propagator::stopped,
           "particle"_a,
           "s_max"_a = -1.,
           "Has the particle stopped inside the beamline?");

  //----- I/O HANDLERS

  py::class_<hector::io::Twiss>(m, "Twissparser", "A Twiss files parser")
      .def(py::init<std::string, std::string, float, float, const hector::LatticeContext&, bool>(),
           "filename"_a,
           "ip"_a,
           "max_s"_a = -1.f,
           "min_s"_a = 0.f,
           "context"_a = hector::LatticeContext(),
           "correct_overlaps"_a = true)
      .def_property_readonly(
          "context",
          [](const hector::io::Twiss& t) { return t.context(); },
          "Lattice context, with the reference particle of the Twiss file header")
      .def_property_readonly("beamline",
                             &hector::io::Twiss::beamline,
                             py::return_value_policy::reference_internal,
                             "Beamline object parsed from the Twiss file")
      .def_property_readonly("rawBeamline",
                             &hector::io::Twiss::rawBeamline,
                             py::return_value_policy::reference_internal,
                             "Raw (non-sequenced) beamline object parsed from the Twiss file")
      .def_property_readonly(
          "header",
          [](const hector::io::Twiss& t) {
            py::dict out;
            for (const auto& kv : t.headerStrings())
              out[py::str(kv.first)] = kv.second;
            for (const auto& kv : t.headerFloats())
              out[py::str(kv.first)] = kv.second;
            if (out.contains("timestamp")) {  // numeric (MAD-X date/time) or ISO string (Xsuite)
              auto dt = py::module_::import("datetime").attr("datetime");
              const auto ts = out["timestamp"];
              try {
                out["production_date"] = py::isinstance<py::str>(ts) ? dt.attr("fromisoformat")(ts.attr("strip")("\" "))
                                                                     : dt.attr("fromtimestamp")(ts);
              } catch (const py::error_already_set&) {  // unparsable: left out
              }
            }
            return out;
          },
          "Header of the Twiss file, as a dictionary")
      .def("printInfo", &hector::io::Twiss::printInfo);

  py::class_<hector::io::HBL>(m, "HBLparser", "A HBL files parser")
      .def(py::init<const std::string&>(), "filename"_a)
      .def_property_readonly("beamline",
                             &hector::io::HBL::beamline,
                             py::return_value_policy::reference_internal,
                             "Beamline object parsed from the HBL file")
      .def_static("write", &hector::io::HBL::write, "beamline"_a, "filename"_a, "Write a beamline into a HBL file");
}
