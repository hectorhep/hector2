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

#ifndef Hector_Beamline_h
#define Hector_Beamline_h

#include <map>
#include <memory>

#include "Hector/Elements/Element.h"
#include "Hector/Elements/ElementFwd.h"
#include "Hector/Reference.h"
#include "Hector/Utils/Algebra.h"

namespace hector {
  /// A beamline, or collection of optics elements
  class Beamline {
  public:
    /// List of markers in the beamline
    typedef std::map<double, element::ElementPtr> MarkersMap;

  public:
    Beamline() = default;
    Beamline(const Beamline&, bool copy_elements = true);  ///< Copy constructor
    /// Build a beamline from a longitudinal size and a interaction point position
    /// \param[in] length Longitudinal length of the beamline
    /// \param[in] ip Position of the interaction point
    explicit Beamline(double length, const element::ElementPtr& ip = nullptr);
    ~Beamline();

    /// Compute all drifts between each element in the beamline
    static std::unique_ptr<Beamline> sequencedBeamline(const Beamline*);

    void clear();  ///< Remove and clean all elements in the beamline
    /// Print all useful information on a beamline and all its enclosing elements
    /// \param[inout] os Output stream where to dump the information
    /// \param[in] show_drifts Do we show the intermediate drifts
    void dump(std::ostream& os, bool show_drifts = true) const;

    /// Set the position of the interaction point
    void setInteractionPoint(const element::ElementPtr& ip) { ip_ = ip; }
    /// Retrieve the position of the interaction point
    const element::ElementPtr& interactionPoint() const { return ip_; }

    /// Lattice context: reference (design) particle and transport model, as seen by all elements
    const LatticeContext& context() const { return context_; }
    void setContext(const LatticeContext& ctx) { context_ = ctx; }     ///< Set the lattice context
    const Reference& reference() const { return context_.reference; }  ///< Reference (design) particle of the lattice
    /// Set the reference (design) particle of the lattice
    void setReference(const Reference& ref) { context_.reference = ref; }
    /// Choices made for the transport through the lattice
    const TransportModel& model() const { return context_.model; }
    /// Set the choices made for the transport through the lattice
    void setModel(const TransportModel& model) { context_.model = model; }

    /// Are the overlapping elements split when added (true), or do they raise an error (false)?
    bool correctOverlaps() const { return correct_overlaps_; }
    /// Set whether the overlapping elements are split when added, or raise an error
    void setCorrectOverlaps(bool correct) { correct_overlaps_ = correct; }

    /// Add a new element in the beamline
    /// \param[in] elem Element to be copied and added to the beamline
    void add(const element::ElementPtr& elem);
    /// Get the full beamline content (vector of elements)
    const element::Elements& elements() const { return elements_; }
    /// Get the full beamline content (vector of elements)
    element::Elements& elements() { return elements_; }
    /// Retrieve a beamline element given its name
    /// \param[in] name Name of the element to be retrieved
    element::ElementPtr& get(const std::string& name);
    /// Retrieve a beamline element given its name
    /// \param[in] name Name of the element to be retrieved
    const element::ElementPtr& get(const std::string& name) const;
    /// Retrieve a beamline element given its s-position
    /// \param[in] s s-position of the element (computed wrt the interaction point)
    element::ElementPtr& get(double s);
    /// Retrieve a beamline element given its s-position
    /// \param[in] s s-position of the element (computed wrt the interaction point)
    const element::ElementPtr& get(double s) const;
    element::Elements find(const std::string&);                      ///< Find an element by name
    unsigned short numElements() const { return elements_.size(); }  ///< Number of elements in the beamline

    /// Iterator to the first element in the beamline
    element::Elements::iterator begin() { return elements_.begin(); }
    /// Iterator to the last element in the beamline
    element::Elements::iterator end() { return elements_.end(); }
    /// Constant iterator to the first element in the beamline
    const element::Elements::const_iterator begin() const { return elements_.begin(); }
    /// Constant iterator to the last element in the beamline
    const element::Elements::const_iterator end() const { return elements_.end(); }

    void addMarker(const element::ElementPtr& marker);  ///< Add a new marker element to the collection
    /// Constant iterator to the first marker in the beamline
    const MarkersMap::const_iterator markers_begin() const { return markers_.begin(); }
    /// Constant iterator to the last marker in the beamline
    const MarkersMap::const_iterator markers_end() const { return markers_.end(); }

    void setLength(double length) { max_length_ = length; }  ///< Set the longitudinal length of the beamline,in m
    double length() const;                                   ///< Longitudinal length of the beamline, in m
    double maxLength() const { return max_length_; }         ///< Maximal length of the beamline, in m

    void offsetElementsAfter(double s, const TwoVector& offset);  ///< Offset all elements after a given s-coordinate
    void tiltElementsAfter(double s, const TwoVector& offset);    ///< Tilt all elements after a given s-coordinate

    /// Total propagation matrix of all combined beamline elements
    Matrix matrix(double eloss, double mp = -1., int qp = 0) const;

  private:
    void setElements(const Beamline& moth_bl);  ///< Copy the list of elements from one beamline to this one
    double max_length_{0.};                     ///< Beamline maximal length, in m
    bool correct_overlaps_{true};               ///< Are the overlapping elements split when added?
    LatticeContext context_;                    ///< Reference particle and transport model
    element::ElementPtr ip_;                    ///< Pointer to the interaction point

    element::Elements elements_;  ///< List of elements defining the beamline
    MarkersMap markers_;          ///< List of markers in the beamline
  };
}  // namespace hector

#endif
