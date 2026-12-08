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

#ifndef Hector_Elements_Element_h
#define Hector_Elements_Element_h

#include <iosfwd>
#include <memory>

#include "Hector/Apertures/Aperture.h"
#include "Hector/Elements/ElementFwd.h"
#include "Hector/Elements/ElementType.h"
#include "Hector/Reference.h"
#include "Hector/Utils/Algebra.h"

/// Collection of beamline elements
namespace hector::element {
  /// A generic beamline element object
  class Element {
  public:
    /// Build a new element
    /// \param[in] type Element type (see element::Type)
    /// \param[in] name Element name
    /// \param[in] spos s-position of the element in the beamline
    /// \param[in] length Element length (in m)
    explicit Element(const Type& type,
                     const std::string& name = "invalid element",
                     double spos = 0.,
                     double length = 0.);
    Element(Element& elem);        ///< Copy constructor (moving the associated aperture if any)
    Element(const Element& elem);  ///< Copy constructor (cloning the associated aperture if any)

    friend std::ostream& operator<<(std::ostream&, const Element&);  ///< Printout of the properties of an element
    friend std::ostream& operator<<(std::ostream&, const Element*);  ///< Printout of the properties of an element

    virtual ElementPtr clone() const = 0;  ///< Return a pointer to a clone of the current element
    /// Check if two elements (and their properties) are identical
    bool operator==(const Element&) const;
    /// Check if two elements (and their properties) are different
    bool operator!=(const Element& rhs) const { return !(*this == rhs); }

    /// Compute the propagation matrix for this element
    /// \param[in] ctx Lattice context (reference particle, transport model)
    /// \param[in] eloss Particle energy loss in the element (GeV)
    /// \param[in] mp Particle mass (GeV), the reference one if negative
    /// \param[in] qp Particle charge (e), the reference one if null
    virtual Matrix matrix(const LatticeContext& ctx, double eloss, double mp = -1., int qp = 0) const = 0;

    /// Does the element apply a non-linear kick (on top of its transfer matrix)?
    /// \note If so, the element is propagated as a drift of half its length, then the kick, then another half-drift
    virtual bool hasKick() const { return false; }
    /// Apply the non-linear kick to a state vector, expressed with respect to the element reference orbit
    /// \param[inout] state State vector (relative to the element position and tilt)
    /// \param[in] ctx Lattice context (reference particle, transport model)
    /// \param[in] eloss Particle energy loss in the element (GeV)
    /// \param[in] mp Particle mass (GeV), the reference one if negative
    /// \param[in] qp Particle charge (e), the reference one if null
    virtual void kick(Vector& state, const LatticeContext& ctx, double eloss, double mp = -1., int qp = 0) const {}

    void setName(const std::string& name) { name_ = name; }  ///< Set the name of the element
    const std::string name() const { return name_; }         ///< Element name
    void setType(const Type& type) { type_ = type; }         ///< Set the element type
    Type type() const { return type_; }                      ///< Element type
    const std::string typeName() const;                      ///< Human-readable element type

    void setS(double s) { s_ = s; }                ///< Set the longitudinal position of the entrance of the element
    double s() const { return s_; }                ///< Longitudinal position
    void offsetS(double s_offs) { s_ += s_offs; }  ///< Offset the longitudinal position by a given distance (in m)

    void setPosition(const TwoVector& pos) { pos_ = pos; }  ///< Set the x-y position of the centre of the element
    void offset(const TwoVector& offset);                   ///< Change the x-y position of the element
    TwoVector position() const { return pos_; }             ///< x-y position of the element at a given s
    double x() const { return pos_.x(); }                   ///< Horizontal position, in m
    double y() const { return pos_.y(); }                   ///< Vertical position, in m

    /// Set the horizontal and vertical angles of the element (computed with respect to the s coordinate)
    void setAngles(const TwoVector& angles) { angles_ = angles; }
    void tilt(const TwoVector& tilt) { angles_ += tilt; }  ///< Change the orientation of the element
    TwoVector angles() const { return angles_; }           ///< Horizontal/vertical tilts of the element (wrt s-axis)
    double Tx() const { return angles_.x(); }              ///< Horizontal angle, in rad
    double Ty() const { return angles_.y(); }              ///< Vertical angle, in rad

    void setLength(double length) { length_ = length; }  ///< Set the element length, in m
    double length() const { return length_; }            ///< Element length, in m

    /// Set the element magnetic field strength
    /// \note Strength \f$ k = \frac{e}{p}\frac{\partial B}{\partial x} \f$
    void setMagneticStrength(double k) { magnetic_strength_ = k; }
    double magneticStrength() const { return magnetic_strength_; }  ///< Magnetic field strength

    void setBeta(const TwoVector& beta) { beta_ = beta; }  ///< Set the beta factor
    TwoVector beta() const { return beta_; }               ///< Beta factor

    void setDispersion(const TwoVector& disp) { disp_ = disp; }  ///< Set the x-y (horizontal and vertical) dispersions
    TwoVector dispersion() const { return disp_; }               ///< Horizontal and vertical dispersions

    void setRelativePosition(const TwoVector& pos) { rel_pos_ = pos; };  ///< Set the rel. position of the element, in m
    TwoVector relativePosition() const { return rel_pos_; }              ///< Relative position of the element, in m

    void setAperture(aperture::Aperture* apert);                      ///< Set the aperture for this element
    void setAperture(const aperture::AperturePtr& apert);             ///< Set the aperture for this element
    aperture::Aperture* aperture() const { return aperture_.get(); }  ///< Aperture object associated to this element

    void setParentElement(const ElementPtr& parent) { parent_elem_ = parent; }  ///< Set the parent element if splitted
    Element* parentElement() const { return parent_elem_.get(); }  ///< Parent element if this one is splitted

    /// Compute the modified field strength of the element for a given energy loss of a particle of given mass and charge
    /// \note \f$ k_e = k \cdot \frac{p}{p-\mathrm{d}p} \cdot \frac{q_{\mathrm{part}}}{q_{\mathrm{b}}} \f$
    double fieldStrength(const LatticeContext&, double, double = -1., int = 0) const;

  protected:
    Type type_;                       ///< Element type
    std::string name_;                ///< Element name
    aperture::AperturePtr aperture_;  ///< Pointer to the associated aperture object (if any)
    ElementPtr parent_elem_;          ///< Pointer to the parent element (if divided)

    double length_{0.};             ///< Element longitudinal length, in m
    double magnetic_strength_{0.};  ///< Magnetic strength of the object

    TwoVector pos_;     ///< x-y position of the element, in m
    TwoVector angles_;  ///< Horizontal and vertical angles of the element, in rad
    double s_{0.};      ///< Longitudinal position of the element, in m

    TwoVector beta_;     ///< Beta factor
    TwoVector disp_;     ///< Dispersion, in m
    TwoVector rel_pos_;  ///< Relative position of the element, in m
  };

  /// Sorting methods for the beamline construction (using the s position of each elements)
  struct ElementsSorter {
    /// Compare the pointers to two elements
    inline bool operator()(const Element* lhs, const Element* rhs) const {
      if (!lhs || !rhs)
        return false;
      if (lhs->s() < rhs->s())
        return true;
      if (lhs->s() + lhs->length() < rhs->s() + rhs->length())
        return true;
      return false;
    }
    /// Compare the references to two elements
    inline bool operator()(const Element& lhs, const Element& rhs) const { return (&lhs < &rhs); }
    /// Compare the smart pointers to two elements
    inline bool operator()(const ElementPtr& lhs, const ElementPtr& rhs) const {
      if (lhs->s() < rhs->s())
        return true;
      if (lhs->s() + lhs->length() < rhs->s() + rhs->length())
        return true;
      return false;
    }
  };

  /// Build the transfer matrix of a field-free drift of a given length (shared by all elements without any field)
  /// \param[in] length drift length
  /** \note \f$
   * \mathbf{M} = \left(
   * \begin{array}{cccccc}
   * 1 & L & 0 & 0 & 0 & 0\\
   * 0 & 1 & 0 & 0 & 0 & 0\\
   * 0 & 0 & 1 & L & 0 & 0\\
   * 0 & 0 & 0 & 1 & 0 & 0\\
   * 0 & 0 & 0 & 0 & 1 & 0\\
   * 0 & 0 & 0 & 0 & 0 & 1\\
   * \end{array}
   * \right)
   * \f$
   */
  Matrix driftMatrix(double length);
}  // namespace hector::element

#endif
