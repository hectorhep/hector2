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
#include "Hector/Reference.h"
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
    /// \param[in] context Lattice context to start from. The reference particle found in the file header (energy, mass,
    ///            charge) overrides the one given here. The effective context is the one of the parsed beamline.
    /// \param[in] correct_overlaps Split the overlapping elements, instead of raising an error?
    explicit Twiss(std::string filename,
                   std::string ip_name,
                   float max_s = -1.,
                   float min_s = 0.,
                   const LatticeContext& context = LatticeContext(),
                   bool correct_overlaps = true);
    Twiss(const Twiss&);  ///< Copy constructor (without the beamline)
    Twiss(Twiss&);        ///< Copy constructor
    ~Twiss() {}

    /// Run parameters, as completed by the beam properties of the Twiss file header
    const LatticeContext& context() const { return beamline()->context(); }

    Beamline* beamline() const;                                    ///< Sequenced beamline parsed from the Twiss file
    Beamline* rawBeamline() const { return raw_beamline_.get(); }  ///< Raw beamline parsed from the Twiss file

    static element::Type findElementTypeByName(std::string name);            ///< Element type from Twiss element name
    static element::Type findElementTypeByKeyword(std::string keyword);      ///< Element type from Twiss elem.keyword
    static aperture::Type findApertureTypeByApertype(std::string apertype);  ///< Aperture type from Twiss apertype

    void printInfo() const;  ///< Print all useful information parsed from the MAD-X Twiss file
    std::map<std::string, std::string> headerStrings() const;  ///< List of all string variables parsed from Twiss file
    std::map<std::string, float> headerFloats() const;  ///< List of all floating-point variables parsed from Twiss file

  private:
    typedef std::vector<std::string> ValuesCollection;  ///< Collection of values to be propagated through this parser
    enum ValueType : short { Unknown = -1, String, Float, Integer };   ///< Type of content stored in the parameters map
    friend std::ostream& operator<<(std::ostream&, const ValueType&);  ///< Human-readable printout of a value type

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
    bool sextupoles_{false};  ///< Build the sextupoles (as thin-lens kicks)?
    float min_s_;

    static std::regex rgx_typ_, rgx_hdr_, rgx_elm_hdr_;
    static std::regex rgx_drift_name_, rgx_ip_name_, rgx_monitor_name_;
    static std::regex rgx_quadrup_name_;
    static std::regex rgx_sect_dipole_name_, rgx_rect_dipole_name_;
    static std::regex rgx_rect_coll_name_;
  };
}  // namespace hector::io

#endif
