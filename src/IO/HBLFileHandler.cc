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

#include <fstream>
#include <sstream>

#include "Hector/Apertures/ApertureFactory.h"
#include "Hector/Elements/ElementsFactory.h"
#include "Hector/Exception.h"
#include "Hector/IO/BeamlineFactory.h"
#include "Hector/IO/HBLFileHandler.h"
#include "Hector/IO/HBLFileStructures.h"
#include "Hector/Reference.h"

using namespace hector::io;

namespace {
  /// Name of the registered module for a (stored) element type
  std::string elementModule(const hector::element::Type& type) {
    switch (type) {
      case hector::element::aMarker:
        return "marker";
      case hector::element::aMonitor:
        return "monitor";
      case hector::element::anInstrument:
        return "instrument";
      case hector::element::aDrift:
        return "drift";
      case hector::element::aRectangularDipole:
        return "rdipole";
      case hector::element::aSectorDipole:
        return "sdipole";
      case hector::element::aVerticalQuadrupole:
        return "vquadrupole";
      case hector::element::anHorizontalQuadrupole:
        return "hquadrupole";
      case hector::element::aVerticalKicker:
        return "vkicker";
      case hector::element::anHorizontalKicker:
        return "hkicker";
      case hector::element::aRectangularCollimator:
      case hector::element::anEllipticalCollimator:
      case hector::element::aCircularCollimator:
      case hector::element::aCollimator:
        return "collimator";
      default:
        throw H_ERROR << "Invalid element type: " << (int)type << ".";
    }
  }
  /// Name of the registered module for a (stored) aperture type
  std::string apertureModule(const hector::aperture::Type& type) {
    switch (type) {
      case hector::aperture::aRectangularAperture:
        return "rectangular";
      case hector::aperture::anEllipticAperture:
        return "elliptic";
      case hector::aperture::aCircularAperture:
        return "circular";
      case hector::aperture::aRectEllipticAperture:
        return "rect-elliptic";
      case hector::aperture::aRectCircularAperture:
        return "rect-circular";
      case hector::aperture::aRaceTrackAperture:
        return "racetrack";
      default:
        throw H_ERROR << "Invalid aperture type: " << (int)type << ".";
    }
  }
}  // namespace

HBL::HBL(const std::string& filename) : beamline_(new Beamline) { parse(filename); }

HBL::HBL(HBL& rhs) : beamline_(std::move(rhs.beamline_)) {}

void HBL::parse(const std::string& filename) {
  std::ifstream file(filename, std::ios::binary | std::ios::in);
  if (!file.is_open())
    throw H_ERROR << "Impossible to open file \"" << filename << "\" for reading!";

  HBLHeader hdr;
  file.read(reinterpret_cast<char*>(&hdr), sizeof(HBLHeader));
  if (hdr.magic != magic_number)
    throw H_ERROR << "Invalid magic number retrieved for file \"" << filename << "\"!";

  if (hdr.version > version)
    throw H_ERROR << "Version " << hdr.version << " is not (yet) supported! Currently peaking at " << version << "!";

  if (hdr.version >= 200) {  // lattice context, as of version 2.0.0
    HBLContext ctx;
    if (!file.read(reinterpret_cast<char*>(&ctx), sizeof(HBLContext)))
      throw H_ERROR << "Failed to read the lattice context of file \"" << filename << "\"!";
    LatticeContext context;
    context.reference = {ctx.reference_energy, ctx.reference_mass, ctx.reference_charge};
    context.reference.validate();
    context.model = {ctx.relative_energy != 0, ctx.energy_deviation != 0, ctx.dipoles != 0, ctx.kickers != 0};
    beamline_->setContext(context);
  }

  HBLElement el;
  element::ElementPtr elem;
  while (file.read(reinterpret_cast<char*>(&el), sizeof(HBLElement))) {
    if (Exception::loggingThreshold() > ExceptionType::warning)
      H_INFO << "Retrieved a " << (element::Type)el.element_type << " element\n\t"
             << "with name " << el.element_name << "\n\tat s=" << el.element_s << " m\n\t"
             << "with length=" << el.element_length << " m (magnetic strength=" << el.element_magnetic_strength << ").";
    // the element and aperture shapes are built through their respective factories
    elem = ElementsFactory::get().build(elementModule((element::Type)el.element_type),
                                        std::string(el.element_name),
                                        el.element_s,
                                        el.element_length,
                                        el.element_magnetic_strength);
    if ((aperture::Type)el.aperture_type != aperture::anInvalidAperture) {
      const auto type = (aperture::Type)el.aperture_type;
      std::vector<double> shape{el.aperture_p1};
      if (type != aperture::aCircularAperture)
        shape.emplace_back(el.aperture_p2);
      if (type == aperture::aRectEllipticAperture || type == aperture::aRectCircularAperture ||
          type == aperture::aRaceTrackAperture)
        shape.emplace_back(el.aperture_p3);
      if (type == aperture::aRectEllipticAperture)
        shape.emplace_back(el.aperture_p4);
      elem->setAperture(
          AperturesFactory::get().build(apertureModule(type), shape, TwoVector(el.aperture_x, el.aperture_y)));
    }
    if (elem)
      beamline_->add(elem);
  }
  if (beamline_->numElements() != hdr.num_elements)
    throw H_ERROR << "Expecting " << hdr.num_elements << " elements, retrieved " << beamline_->numElements() << "!";
}

void HBL::write(const Beamline* beamline, const std::string& filename) {
  std::ofstream file(filename, std::ios::binary | std::ios::out);
  {  // start by writing the file header
    HBLHeader hdr;
    hdr.magic = magic_number;
    hdr.version = version;
    hdr.num_elements = beamline->numElements();
    file.write(reinterpret_cast<char*>(&hdr), sizeof(HBLHeader));
  }
  {  // lattice context
    const auto& ref = beamline->reference();
    const auto& model = beamline->model();
    HBLContext ctx;
    ctx.reference_energy = ref.energy;
    ctx.reference_mass = ref.mass;
    ctx.reference_charge = ref.charge;
    ctx.relative_energy = model.relative_energy;
    ctx.energy_deviation = model.energy_deviation;
    ctx.dipoles = model.dipoles;
    ctx.kickers = model.kickers;
    file.write(reinterpret_cast<char*>(&ctx), sizeof(HBLContext));
  }
  {  // then add all individual elements
    for (const auto& elem : beamline->elements()) {
      HBLElement el;
      el.element_type = elem->type();
      if (!elem->name().empty())
        elem->name().copy(el.element_name, sizeof(el.element_name));
      el.element_s = elem->s();
      el.element_length = elem->length();
      el.element_magnetic_strength = elem->magneticStrength();
      if (elem->aperture()) {
        if (elem->aperture()->type() == aperture::aPolygonAperture)
          throw H_ERROR << "Polygon apertures (element \"" << elem->name() << "\") cannot be stored in a binary lattice file.";
        el.aperture_type = elem->aperture()->type();
        if (elem->aperture()->parameters().size() > 0)
          el.aperture_p1 = elem->aperture()->p(0);
        if (elem->aperture()->parameters().size() > 1)
          el.aperture_p2 = elem->aperture()->p(1);
        if (elem->aperture()->parameters().size() > 2)
          el.aperture_p3 = elem->aperture()->p(2);
        if (elem->aperture()->parameters().size() > 3)
          el.aperture_p4 = elem->aperture()->p(3);
        el.aperture_x = elem->aperture()->x();
        el.aperture_y = elem->aperture()->y();
      }
      file.write(reinterpret_cast<char*>(&el), sizeof(HBLElement));
    }
  }
}

REGISTER_BEAMLINE_BUILDER(
    "hbl",
    [](const std::string& filename, const std::string&, const hector::LatticeContext&) {
      HBL file(filename);
      return std::make_unique<hector::Beamline>(*file.beamline());
    },
    "Hector binary lattice file");
