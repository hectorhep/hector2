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

#ifndef Hector_IO_TwissHandler_h
#define Hector_IO_TwissHandler_h

#include <fstream>
#include <memory>
#include <regex>
#include <string>

#include "Hector/Apertures/ApertureType.h"
#include "Hector/Elements/ElementFwd.h"
#include "Hector/Elements/ElementType.h"
#include "Hector/Parameters.h"
#include "Hector/Utils/OrderedParametersMap.h"
#include "Hector/Utils/UnorderedParametersMap.h"

using std::ostream;

namespace hector {
  class Beamline;
}  // namespace hector

namespace hector::io {
  /// Parsing tool for MAD-X Twiss output files
  /// \note A list of variables stored in Twiss files can be retrieved from http://mad.web.cern.ch/mad/madx.old/Introduction/tables.html
  class Twiss {
  public:
    /// Class constructor
    /// \param[in] filename Path to the MAD-X Twiss file to parse
    /// \param[in] ip_name Name of the interaction point
    /// \param[in] min_s Minimal s-coordinate from which the Twiss file must be parsed
    /// \param[in] max_s Maximal s-coordinate at which the Twiss file must be parsed
    /// \param[in] params Run parameters to start from. The beam properties found in the file header (energy, mass,
    ///            charge) override the ones given here: retrieve the effective set with parameters().
    explicit Twiss(std::string filename,
                   std::string ip_name,
                   float max_s = -1.,
                   float min_s = 0.,
                   const Parameters& params = Parameters());
    /// Copy constructor (without the beamline)
    Twiss(const Twiss&);
    /// Copy constructor
    Twiss(Twiss&);
    ~Twiss() {}

    /// Run parameters, as completed by the beam properties of the Twiss file header
    const Parameters& parameters() const { return params_; }

    /// Retrieve the sequenced beamline parsed from the MAD-X Twiss file
    Beamline* beamline() const;
    /// Retrieve the raw beamline parsed from the MAD-X Twiss file
    Beamline* rawBeamline() const { return raw_beamline_.get(); }

    /// Get a Hector element type from a Twiss element name string
    static element::Type findElementTypeByName(std::string name);
    /// Get a Hector element type from a Twiss element keyword string
    static element::Type findElementTypeByKeyword(std::string keyword);
    /// Get a Hector element aperture type from a Twiss element apertype string
    static aperture::Type findApertureTypeByApertype(std::string apertype);

    /// Print all useful information parsed from the MAD-X Twiss file
    void printInfo() const;
    /// List of all string variables parsed from the Twiss file
    std::map<std::string, std::string> headerStrings() const;
    /// List of all floating-point variables parsed from the Twiss file
    std::map<std::string, float> headerFloats() const;

  private:
    /// A collection of values to be propagated through this parser
    typedef std::vector<std::string> ValuesCollection;
    /// Type of content stored in the parameters map
    enum ValueType : short { Unknown = -1, String, Float, Integer };
    /// Human-readable printout of a value type
    friend std::ostream& operator<<(std::ostream&, const ValueType&);

    void parseHeader();
    void parseElementsFields();
    void parseElements();
    void findInteractionPoint();
    element::ElementPtr parseElement(const ValuesCollection&);

    pmap::Ordered<std::string> header_str_;
    pmap::Ordered<float> header_float_;

    pmap::Unordered<ValueType> elements_fields_;

    std::ifstream in_file_;
    std::streampos in_file_lastline_;

    std::unique_ptr<Beamline> beamline_;
    std::unique_ptr<Beamline> raw_beamline_;
    element::ElementPtr interaction_point_;

    std::string ip_name_;
    float min_s_;
    Parameters params_;

    static std::regex rgx_typ_, rgx_hdr_, rgx_elm_hdr_;
    static std::regex rgx_drift_name_, rgx_ip_name_, rgx_monitor_name_;
    static std::regex rgx_quadrup_name_;
    static std::regex rgx_sect_dipole_name_, rgx_rect_dipole_name_;
    static std::regex rgx_rect_coll_name_;
  };
}  // namespace hector::io

#endif
