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

#ifndef Hector_IO_HBLFileStructures_h
#define Hector_IO_HBLFileStructures_h

namespace hector::io {
  /// Common header to HBL files
  /// \version 2.0.0
  struct HBLHeader {
    unsigned long long magic;  ///< HBL file magic number (should be 0x464c4248 = 'HBL')
    unsigned short version;    ///< HBL file version
    /// Number of beamline elements stored in HBL file
    /// \note Used in file corruption checks
    unsigned short num_elements;
  };
  /// The lattice context (reference particle and transport model) as stored in HBL files (since version 2.0.0)
  struct HBLContext {
    double reference_energy;
    double reference_mass;
    int reference_charge;
    unsigned char relative_energy, energy_deviation, dipoles, kickers;
  };
  /// An element as stored in HBL files
  struct HBLElement {
    HBLElement() = default;  ///< HBL element default constructor
    /// HBL element copy constructor
    HBLElement(const HBLElement& rhs)
        : element_type(rhs.element_type),
          element_s(rhs.element_s),
          element_length(rhs.element_length),
          element_magnetic_strength(rhs.element_magnetic_strength),
          aperture_type(rhs.aperture_type),
          aperture_p1(rhs.aperture_p1),
          aperture_p2(rhs.aperture_p1),
          aperture_p3(rhs.aperture_p3),
          aperture_p4(rhs.aperture_p4),
          aperture_x(rhs.aperture_x),
          aperture_y(rhs.aperture_y) {
      std::copy(rhs.element_name, rhs.element_name + sizeof(rhs.element_name), element_name);
    }
    short element_type{-1};                ///< Enumerator handling the beamline element type
    char element_name[50]{0};              ///< Beamline element name
    double element_s{0.};                  ///< Beamline element \f$s\f$ position
    double element_length{0.};             ///< Beamline element length
    double element_magnetic_strength{0.};  ///< Beamline element magnetic strength
    short aperture_type{-1};               ///< Enumerator handling the beamline element aperture type
    double aperture_p1{0.};                ///< Aperture first shape parameter
    double aperture_p2{0.};                ///< Aperture second shape parameter
    double aperture_p3{0.};                ///< Aperture third shape parameter
    double aperture_p4{0.};                ///< Aperture fourth shape parameter
    double aperture_x{0.};                 ///< Aperture middle horizontal position
    double aperture_y{0.};                 ///< Aperture middle vertical position
  };
}  // namespace hector::io

#endif
