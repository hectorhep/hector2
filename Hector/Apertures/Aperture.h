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

#ifndef Hector_Apertures_Aperture_h
#define Hector_Apertures_Aperture_h

#include <iosfwd>
#include <memory>
#include <vector>

#include "Hector/Apertures/ApertureFwd.h"
#include "Hector/Apertures/ApertureType.h"
#include "Hector/Utils/Algebra.h"

namespace hector::aperture {
  /// A generic aperture object for a beamline element
  class Aperture {
  public:
    typedef std::vector<double> Parameters;  ///< Collection of shape parameters for this aperture

  public:
    /// Build a new aperture to an element
    /// \param[in] type Aperture type (see aperture::Type)
    /// \param[in] pos Aperture position
    /// \param[in] param Shape parameters
    explicit Aperture(const Type& type, const TwoVector& pos, const std::vector<double>& param);
    virtual ~Aperture();

    /// Human-readable printout of the properties of an aperture
    friend std::ostream& operator<<(std::ostream&, const Aperture&);
    /// Human-readable printout of the properties of an aperture
    friend std::ostream& operator<<(std::ostream&, const Aperture*);

    virtual AperturePtr clone() const = 0;   ///< Return a pointer to a clone of the current aperture
    bool operator==(const Aperture&) const;  ///< Check if two apertures (and their properties) are identical
    /// Check if two apertures (and their properties) are different
    bool operator!=(const Aperture& rhs) const { return !(*this == rhs); }

    virtual bool contains(const TwoVector&) const = 0;  ///< Check if a position is contained in the aperture
    virtual TwoVector limits() const = 0;               ///< Get the outer boundaries of the aperture

    Type type() const { return type_; }  ///< Type of aperture (rectangular, elliptic, rect-elliptic, circular)
    void setType(const Type& type) { type_ = type; }  ///< Set the type of aperture
    const std::string typeName() const;               ///< Human-readable aperture type

    /// Retrieve a shape parameter of the aperture
    double p(size_t i) const { return i < param_.size() ? param_.at(i) : -1.0; }
    const Parameters& parameters() const { return param_; }  ///< Aperture shape parameters

    TwoVector position() const { return pos_; }             ///< Get the transverse position of the aperture barycentre
    void setPosition(const TwoVector& pos) { pos_ = pos; }  ///< Set the transverse position of the aperture barycentre

    double x() const { return pos_.x(); }  ///< Get the horizontal position of the aperture barycentre
    void setX(double x) { pos_[0] = x; }   ///< Set the horizontal position of the aperture barycentre
    double y() const { return pos_.y(); }  ///< Get the vertical position of the aperture barycentre
    void setY(double y) { pos_[1] = y; }   ///< Set the vertical position of the aperture barycentre

    void offset(const TwoVector& offs) { pos_ += offs; }  ///< Change the x-y position of the aperture barycentre

  protected:
    Type type_{Type::anInvalidAperture};  ///< Type of aperture
    TwoVector pos_;                       ///< Transverse position of the aperture
    Parameters param_;                    ///< Aperture shape parameters
  };
}  // namespace hector::aperture

#endif
