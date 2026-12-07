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

#include "Hector/Elements/Drift.h"
#include "Hector/Elements/ElementsFactory.h"
#include "Hector/Utils/StateVector.h"

using namespace hector;
using namespace hector::element;

Drift::Drift(const std::string& name, double spos, double length) : Element(aDrift, name, spos, length) {}

Drift::Drift(const std::string& name, const Type& type, double spos, double length)
    : Element(type, name, spos, length) {}

Matrix Drift::matrix(const LatticeContext&, double, double, int) const { return genericMatrix(length_); }

Matrix Drift::genericMatrix(double length) {
  Matrix mat = Matrix::Identity(6, 6);
  mat(StateVector::X, StateVector::TX) = length;
  mat(StateVector::Y, StateVector::TY) = length;
  return mat;
}

REGISTER_ELEMENT("drift", Drift, "Field-free drift space");
H_REGISTER_MODULE(
    hector::ElementsFactory,
    "monitor",
    [](const std::string& n, double s, double l, double) -> std::unique_ptr<Element> {
      return std::make_unique<Drift>(n, aMonitor, s, l);
    },
    "Monitor (treated as a drift)");
H_REGISTER_MODULE(
    hector::ElementsFactory,
    "instrument",
    [](const std::string& n, double s, double l, double) -> std::unique_ptr<Element> {
      return std::make_unique<Drift>(n, anInstrument, s, l);
    },
    "Instrument (treated as a drift)");
