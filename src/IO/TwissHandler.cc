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

#include <algorithm>
#include <cctype>
#include <cmath>
#include <ctime>
#include <iostream>

#include "Hector/Apertures/ApertureFactory.h"
#include "Hector/Beamline.h"
#include "Hector/Elements/ElementFwd.h"
#include "Hector/Elements/ElementsFactory.h"
#include "Hector/Exception.h"
#include "Hector/IO/BeamlineFactory.h"
#include "Hector/IO/TwissHandler.h"
#include "Hector/Utils/String.h"

using namespace hector;
using namespace hector::io;

namespace {
  /// Dimension of an aperture shape that is not defined, in m (value used in the LHC aperture model)
  constexpr double unbounded_dimension = 9.999999;
  double unboundedIfNull(double value) { return value > 0. ? value : unbounded_dimension; }
}  // namespace

std::regex Twiss::rgx_typ_("^\\%[0-9]{0,}(s|le|d|b)$");
std::regex Twiss::rgx_hdr_("^\\@ (\\w+) +\\%([0-9]*s|le) +\\\"?([^\"\\n]+)");
std::regex Twiss::rgx_elm_hdr_("^\\s{0,}([\\*\\$])(.+)");
std::regex Twiss::rgx_drift_name_("DRIFT\\_[0-9]+");
std::regex Twiss::rgx_quadrup_name_("M[B,Q]\\w+\\d?\\.\\w?\\d[L,R]\\d(\\.B[1,2])?");
std::regex Twiss::rgx_sect_dipole_name_("MB\\.[A-Z][0-9]{1,2}[L,R][0-9]\\.B[1,2]");
std::regex Twiss::rgx_rect_dipole_name_("MB[A-Z0-9]{2,3}\\.*[B,R][0-9]");
std::regex Twiss::rgx_ip_name_("IP[0-9]");
std::regex Twiss::rgx_monitor_name_("BPM.+");
std::regex Twiss::rgx_rect_coll_name_("T[C,A].*\\.\\d[L,R]\\d\\.?(B[1-9])?");

Twiss::Twiss(std::string filename,
             std::string ip_name,
             float max_s,
             float min_s,
             const LatticeContext& context,
             bool correct_overlaps)
    : in_file_(filename), ip_name_(ip_name), min_s_(min_s) {
  if (!in_file_.is_open())
    throw H_ERROR << "Failed to open the Twiss file \"" << filename << "\"\n\tPlease check the path!";
  parseHeader();

  raw_beamline_ = std::unique_ptr<Beamline>(new Beamline(max_s - min_s));
  raw_beamline_->setCorrectOverlaps(correct_overlaps);
  if (max_s < 0. && header_float_.hasKey("length"))
    raw_beamline_->setLength(header_float_.get("length"));

  // the reference particle is the one of the optics: the header has precedence on the default one
  // (the header values are stored in single precision, hence the tolerance)
  auto ctx = context;
  const auto differs = [](double a, double b) { return std::abs(a - b) > 1.e-6 * std::max(std::abs(a), std::abs(b)); };
  if (header_float_.hasKey("energy") && differs(ctx.reference.energy, header_float_.get("energy"))) {
    ctx.reference.energy = header_float_.get("energy");
    H_WARNING << "Reference energy changed to " << ctx.reference.energy << " GeV to match Twiss optics parameters.";
  }
  if (header_float_.hasKey("mass") && differs(ctx.reference.mass, header_float_.get("mass"))) {
    ctx.reference.mass = header_float_.get("mass");
    H_WARNING << "Reference mass changed to " << ctx.reference.mass << " GeV to match Twiss optics parameters.";
  }
  if (header_float_.hasKey("charge") && ctx.reference.charge != static_cast<int>(header_float_.get("charge"))) {
    ctx.reference.charge = static_cast<int>(header_float_.get("charge"));
    H_WARNING << "Reference charge changed to " << ctx.reference.charge << " e to match Twiss optics parameters.";
  }
  ctx.reference.validate();
  sextupoles_ = ctx.model.sextupoles;
  raw_beamline_->setContext(ctx);

  parseElementsFields();

  // start by identifying the interaction point
  findInteractionPoint();

  // then parse all elements
  parseElements();

  beamline_ = Beamline::sequencedBeamline(*raw_beamline_);
}

Twiss::Twiss(const Twiss& rhs)
    : interaction_point_(rhs.interaction_point_), ip_name_(rhs.ip_name_), min_s_(rhs.min_s_) {}

Twiss::Twiss(Twiss& rhs)
    : beamline_(std::move(rhs.beamline_)),
      raw_beamline_(std::move(rhs.raw_beamline_)),
      interaction_point_(rhs.interaction_point_),
      ip_name_(rhs.ip_name_),
      min_s_(rhs.min_s_) {}

Beamline* Twiss::beamline() const {
  if (!beamline_) {
    H_WARNING << "Sequenced beamline not computed from the Twiss file."
              << " Retrieving the raw version."
              << " You may encounter some numerical issues.";
    return raw_beamline_.get();
  }
  return beamline_.get();
}

void Twiss::printInfo() const {
  H_INFO.log([&](auto& log) {
    log << "Twiss file successfully parsed. Metadata:";
    if (header_str_.hasKey("title"))
      log << "\n\tTitle: " << header_str_.get("title");
    if (header_str_.hasKey("origin"))
      log << "\n\tOrigin: " << trim(header_str_.get("origin"));
    if (header_float_.hasKey("timestamp")) {
      // C implementation for pre-gcc5 compilers
      time_t time = (long)header_float_.get("timestamp");
      std::tm tm;
      char* time_chr = new char[100];
      strftime(time_chr, 100, "%c", localtime_r(&time, &tm));
      log << "\n\tExport date: " << time_chr;
      delete[] time_chr;
    } else if (header_str_.hasKey("date") || header_str_.hasKey("time"))
      log << "\n\tExport date: " << trim(header_str_.get("date")) << " @ " << trim(header_str_.get("time"));
    if (header_float_.hasKey("energy"))
      log << "\n\tSimulated single beam energy: " << header_float_.get("energy") << " GeV";
    if (header_str_.hasKey("sequence"))
      log << "\n\tSequence: " << header_str_.get("sequence");
    if (header_str_.hasKey("particle"))
      log << "\n\tBeam particles: " << header_str_.get("particle");
    if (header_float_.hasKey("length"))
      log << "\n\tMaximal beamline length: " << header_float_.get("length") << " m";
    log << ".";
  });
}

std::map<std::string, std::string> Twiss::headerStrings() const { return header_str_.asMap(); }

std::map<std::string, float> Twiss::headerFloats() const { return header_float_.asMap(); }

void Twiss::parseHeader() {
  if (!in_file_.is_open())
    throw H_ERROR << "Twiss file is not opened nor ready for parsing!";
  std::string line;
  while (!in_file_.eof()) {
    std::getline(in_file_, line);

    try {
      std::smatch match;
      if (!std::regex_search(line, match, rgx_hdr_))
        break;

      const std::string key = lowercase(match.str(1));
      if (match.str(2) == "le")
        header_float_.add(key, std::stod(match.str(3)));
      else
        header_str_.add(key, match.str(3));

      // keep track of the last line read in the file
      in_file_lastline_ = in_file_.tellg();
    } catch (std::regex_error& e) {
      throw H_ERROR << "Error at line " << in_file_.tellg() << " while parsing the header!\n\t" << e.what();
    }
  }
  // Xsuite/xtrack tables use other header keys, and eV for the energy and mass
  const auto alias = [this](const std::string& from, const std::string& to, double scale) {
    if (header_float_.hasKey(from) && !header_float_.hasKey(to))
      header_float_.add(to, static_cast<float>(header_float_.get(from) * scale));
  };
  alias("mass0", "mass", 1.e-9);
  alias("energy0", "energy", 1.e-9);
  alias("q0", "charge", 1.);
  alias("line_length", "length", 1.);
  // parse the Twiss file production timestamp
  if (header_str_.hasKey("date")) {
    std::string date = trim(header_str_.get("date"));
    std::string time = trim((header_str_.hasKey("time")) ? header_str_.get("time") : "00.00.00");
    struct std::tm tm;  // fixes https://stackoverflow.com/questions/9037631
    //std::istringstream ss( date+" "+time ); ss >> std::get_time( &tm, "%d/%m/%y %H.%M.%S" ); // unfortunately only from gcc 5+...
    if (strptime((date + " " + time + " CET").c_str(), "%d/%m/%y %H.%M.%S %z", &tm) == nullptr) {
      if (mktime(&tm) < 0)
        tm.tm_year += 100;  // strong assumption that the Twiss file has been produced after 1970...
      header_float_.add("timestamp", float(mktime(&tm)));
    }
  }
}

void Twiss::parseElementsFields() {
  if (!in_file_.is_open())
    throw H_ERROR << "Twiss file is not opened nor ready for parsing!";
  std::string line;

  in_file_.seekg(in_file_lastline_);
  std::vector<std::string> list_names, list_types;

  while (!in_file_.eof()) {
    std::getline(in_file_, line);

    try {
      std::smatch match;
      if (!std::regex_search(line, match, rgx_elm_hdr_))
        break;

      std::string field;
      std::stringstream str(match.str(2));
      switch (match.str(1)[0]) {
        case '*':
          while (str >> field)
            list_names.emplace_back(lowercase(field));
          break;  // field names
        case '$':
          while (str >> field)
            list_types.emplace_back(field);
          break;  // field types
        default:
          break;
      }
      in_file_lastline_ = in_file_.tellg();
    } catch (std::regex_error& e) {
      throw H_ERROR << "Error at line " << in_file_.tellg() << " while parsing elements fields!\n\t" << e.what();
    }
  }

  // perform the matching name <-> data type
  bool has_lists_matching = (list_names.size() == list_types.size());
  for (size_t i = 0; i < list_names.size(); i++) {
    ValueType type = Unknown;
    try {
      std::smatch match;
      if (has_lists_matching && std::regex_search(list_types.at(i), match, rgx_typ_)) {
        if (match.str(1) == "s")
          type = String;
        else  // %le, %d, %b (all parsed as floating point numbers)
          type = Float;
      }
      // Xsuite/xtrack column names -> MAD-X ones
      std::string field_name = list_names.at(i);
      if (field_name == "element_type" &&
          std::find(list_names.begin(), list_names.end(), "keyword") == list_names.end())
        field_name = "keyword";
      else if (field_name == "length" && std::find(list_names.begin(), list_names.end(), "l") == list_names.end())
        field_name = "l";
      elements_fields_.add(field_name, type);
    } catch (std::regex_error& e) {
      throw H_ERROR << "Error while performing the matching name-data!\n\t" << e.what();
    }
  }
}

void Twiss::findInteractionPoint() {
  if (!in_file_.is_open())
    throw H_ERROR << "Twiss file is not opened nor ready for parsing!";
  std::string line;
  in_file_.seekg(in_file_lastline_);

  while (std::getline(in_file_, line)) {
    const ValuesCollection values = tokenise(line);
    if (values.empty())
      continue;
    // first check if the "correct" number of element properties is parsed
    if (values.size() != elements_fields_.size())
      throw H_ERROR << "Twiss file seems corrupted!\n\t"
                    << "Element " << trim(values.at(0)) << " at line " << in_file_.tellg() << " has " << values.size()
                    << " fields"
                    << " when " << elements_fields_.size() << " are expected.";
    try {
      auto elem = parseElement(values);
      if (!elem || lowercase(elem->name()) != lowercase(ip_name_))
        continue;
      interaction_point_ = elem;
      raw_beamline_->setInteractionPoint(elem);
      break;
    } catch (Exception& e) {
      e.dump(std::cerr);
      throw H_ERROR << "Failed to retrieve the interaction point with name=\"" << ip_name_ << "\".";
    }
  }
}

void Twiss::parseElements() {
  if (!in_file_.is_open())
    throw H_ERROR << "Twiss file is not opened nor ready for parsing!";
  // parse the optics elements and their characteristics
  std::string line;

  if (!interaction_point_)
    throw H_ERROR << "Interaction point \"" << ip_name_ << "\" has not been found in the beamline!";

  in_file_.seekg(in_file_lastline_);  // return to the first element line

  bool has_next_element = false;
  while (std::getline(in_file_, line)) {  // retrieve the next line from the Twiss file
    // extract the list of properties
    const ValuesCollection values = tokenise(line);
    if (values.empty())
      continue;
    auto elem = parseElement(values);
    if (!elem || elem->type() == element::aDrift)
      continue;
    elem->offsetS(-interaction_point_->s());
    if (elem->s() < min_s_)
      continue;
    if (elem->s() + elem->length() > raw_beamline_->maxLength()) {
      if (has_next_element) {
        H_INFO << "Finished to parse the beamline";
        break;
      }
      if (elem->type() != element::anInstrument && elem->type() != element::aDrift)
        has_next_element = true;
    }
    raw_beamline_->add(elem);
    //break;  // finished to parse
  }
  interaction_point_->setS(0.);  // by convention
  raw_beamline_->add(interaction_point_);
}

element::ElementPtr Twiss::parseElement(const ValuesCollection& values) {
  // first check if the "correct" number of element properties is parsed
  if (values.size() != elements_fields_.size())
    throw H_ERROR << "Twiss file seems corrupted!\n\t"
                  << "Element " << trim(values.at(0)) << " has " << values.size() << " fields"
                  << " when " << elements_fields_.size() << " are expected.";

  // then perform the 3-fold matching key <-> value <-> value type
  pmap::Ordered<float> elem_map_floats;
  pmap::Ordered<std::string> elem_map_str;
  for (size_t i = 0; i < values.size(); i++) {
    const std::string key = elements_fields_.key(i), value = values.at(i);
    const ValueType type = elements_fields_.value(i);
    switch (type) {
      case String:
        elem_map_str.add(key, value);
        break;
      case Float:
        elem_map_floats.add(key, std::stod(value));
        break;
      case Unknown:
      default: {
        throw H_ERROR << "Twiss file predicts an unknown-type optics element parameter:\n\t"
                      << " (" << elements_fields_.key(i) << ") for " << trim(values.at(0)) << ".";
      } break;
    }
  }

  const std::string name = trim(elem_map_str.get("name"));
  const float s = elem_map_floats.get("s"), length = elem_map_floats.get("l");

  // convert the element type from string to object
  const element::Type elemtype = (elem_map_str.hasKey("keyword"))
                                     ? findElementTypeByKeyword(lowercase(trim(elem_map_str.get("keyword"))))
                                     : findElementTypeByName(name);

  element::ElementPtr elem;

  try {
    // build the element through the elements factory
    std::string module;
    double strength = 0.;
    switch (elemtype) {
      case element::aGenericQuadrupole: {
        if (length <= 0.)
          throw H_ERROR << "Trying to add a quadrupole with invalid length (l=" << length << " m).";
        const double k1l = elem_map_floats.get("k1l");
        module = k1l > 0 ? "hquadrupole" : "vquadrupole";
        strength = -k1l / length;
      } break;
      case element::aSextupole: {
        const double k2l = elem_map_floats.get("k2l");
        if (!sextupoles_ || k2l == 0. || length <= 0.)  // not simulated, no effect or thin (not supported): drift
          return elem;
        module = "sextupole";
        strength = k2l / length;
      } break;
      case element::aRectangularDipole:
      case element::aSectorDipole: {
        const double k0l = elem_map_floats.get("k0l");
        if (length <= 0.)
          throw H_ERROR << "Trying to add a dipole with invalid length (l=" << length << " m).";
        if (k0l == 0.)
          throw H_ERROR << "Trying to add a dipole (" << name << ") with k0l=" << k0l << ".";
        module = elemtype == element::aRectangularDipole ? "rdipole" : "sdipole";
        strength = k0l / length;
      } break;
      case element::anHorizontalKicker:
        strength = elem_map_floats.get("hkick");
        if (strength == 0.)
          return 0;
        module = "hkicker";
        break;
      case element::aVerticalKicker:
        strength = elem_map_floats.get("vkick");
        if (strength == 0.)
          return 0;
        module = "vkicker";
        break;
      case element::aRectangularCollimator:
      case element::anEllipticalCollimator:
      case element::aCircularCollimator:
      case element::aCollimator:
        module = "collimator";
        break;
      case element::aMarker:
        module = "marker";
        break;
      case element::anInstrument:
        module = "instrument";
        break;
      case element::aMonitor:
        module = "monitor";
        break;
      case element::aDrift:
        module = "drift";
        break;
      default:  // element not handled: skip it
        return elem;
    }
    elem = ElementsFactory::get().build(module, name, s, length, strength);

    const TwoVector env_pos(elem_map_floats.get("x"), elem_map_floats.get("y"));

    elem->setRelativePosition(env_pos);
    elem->setDispersion(TwoVector(elem_map_floats.get("dx"), elem_map_floats.get("dy")));
    elem->setBeta(TwoVector(elem_map_floats.get("betx"), elem_map_floats.get("bety")));

    // associate the aperture type to the element
    if (elem_map_str.hasKey("apertype")) {
      const aperture::Type apertype = findApertureTypeByApertype(lowercase(trim(elem_map_str.get("apertype"))));
      const double aper_1 = elem_map_floats.get("aper_1");  // MAD-X provides it in m
      const double aper_2 = elem_map_floats.get("aper_2");
      std::string aper_module;
      std::vector<double> shape;
      switch (apertype) {
        case aperture::aCircularAperture:
          aper_module = "circular";
          shape = {aper_1};
          break;
        case aperture::aRectangularAperture:
          aper_module = "rectangular";
          shape = {aper_1, aper_2};
          break;
        case aperture::anEllipticAperture:
          aper_module = "elliptic";
          shape = {aper_1, aper_2};
          break;
        case aperture::aRectEllipticAperture:
          aper_module = "rect-elliptic";
          // (as in the LHC aperture model, a vanishing half-axis stands for an unknown/unbounded dimension)
          shape = {unboundedIfNull(aper_1),
                   unboundedIfNull(aper_2),
                   unboundedIfNull(elem_map_floats.get("aper_3")),
                   unboundedIfNull(elem_map_floats.get("aper_4"))};
          break;
        case aperture::aRectCircularAperture:  // "lhcscreen"
          aper_module = "rect-circular";
          shape = {unboundedIfNull(aper_1), unboundedIfNull(aper_2), unboundedIfNull(elem_map_floats.get("aper_3"))};
          break;
        case aperture::aRaceTrackAperture:
          aper_module = "racetrack";
          shape = {aper_1, aper_2, elem_map_floats.get("aper_3")};
          break;
        default:
          if (apertype == aperture::anInvalidAperture && lowercase(trim(elem_map_str.get("apertype"))) == "none")
            break;  // (no aperture defined)
          H_WARNING << "Aperture type \"" << elem_map_str.get("apertype") << "\" of element \"" << name
                    << "\" is not supported: the element is considered without aperture.";
          break;
      }
      if (!aper_module.empty())
        elem->setAperture(AperturesFactory::get().build(aper_module, shape, env_pos));
    }

  } catch (const Exception& e) {
    e.dump(std::cerr);
  }
  return elem;
}

element::Type Twiss::findElementTypeByName(std::string name) {
  try {
    if (std::regex_match(name, rgx_drift_name_))
      return element::aDrift;
    if (std::regex_match(name, rgx_quadrup_name_))
      return element::aGenericQuadrupole;
    if (std::regex_match(name, rgx_sect_dipole_name_))
      return element::aSectorDipole;
    if (std::regex_match(name, rgx_rect_dipole_name_))
      return element::aRectangularDipole;
    if (std::regex_match(name, rgx_ip_name_))
      return element::aMarker;
    if (std::regex_match(name, rgx_monitor_name_))
      return element::aMonitor;
    if (std::regex_match(name, rgx_rect_coll_name_))
      return element::aRectangularCollimator;
  } catch (std::regex_error& e) {
    throw H_ERROR << "Error while retrieving the element type!\n\t" << e.what();
  }
  return element::anInvalidElement;
}

element::Type Twiss::findElementTypeByKeyword(std::string keyword) {
  if (keyword == "marker")
    return element::aMarker;
  if (keyword == "drift")
    return element::aDrift;
  if (keyword == "monitor")
    return element::aMonitor;
  if (keyword == "quadrupole")
    return element::aGenericQuadrupole;
  if (keyword == "sextupole")
    return element::aSextupole;
  if (keyword == "multipole")
    return element::aMultipole;
  if (keyword == "sbend" || keyword == "bend")  // "Bend": Xsuite
    return element::aSectorDipole;
  if (keyword == "rbend")
    return element::aRectangularDipole;
  if (keyword == "hkicker")
    return element::anHorizontalKicker;
  if (keyword == "vkicker")
    return element::aVerticalKicker;
  if (keyword == "collimator")
    return element::aCollimator;
  if (keyword == "rcollimator")
    return element::aRectangularCollimator;
  if (keyword == "ecollimator")
    return element::anEllipticalCollimator;
  if (keyword == "ccollimator")
    return element::aCircularCollimator;
  if (keyword == "placeholder")
    return element::aPlaceholder;
  if (keyword == "instrument")
    return element::anInstrument;
  if (keyword == "solenoid")
    return element::aSolenoid;
  return element::anInvalidElement;
}

aperture::Type Twiss::findApertureTypeByApertype(std::string apertype) {
  if (apertype == "none")
    return aperture::anInvalidAperture;
  if (apertype == "rectangle")
    return aperture::aRectangularAperture;
  if (apertype == "ellipse")
    return aperture::anEllipticAperture;
  if (apertype == "circle")
    return aperture::aCircularAperture;
  if (apertype == "rectellipse")
    return aperture::aRectEllipticAperture;
  if (apertype == "lhcscreen")  // rectangle (a, b) and circle (r)
    return aperture::aRectCircularAperture;
  if (apertype == "racetrack")
    return aperture::aRaceTrackAperture;
  if (apertype == "octagon")
    return aperture::anOctagonalAperture;
  return aperture::anInvalidAperture;
}

namespace hector::io {
  std::ostream& operator<<(std::ostream& os, const Twiss::ValueType& type) {
    switch (type) {
      case io::Twiss::Unknown:
        os << "unknown";
        break;
      case io::Twiss::String:
        os << "string";
        break;
      case io::Twiss::Float:
        os << "float";
        break;
      case io::Twiss::Integer:
        os << "integer";
        break;
    }
    return os;
  }
}  // namespace hector::io

REGISTER_BEAMLINE_BUILDER(
    "twiss",
    [](const std::string& filename, const std::string& ip, const LatticeContext& context) {
      Twiss file(filename, ip, -1., 0., context);
      return std::make_unique<Beamline>(*file.beamline());
    },
    "MAD-X/Xsuite Twiss table (the interaction point name is required)");
