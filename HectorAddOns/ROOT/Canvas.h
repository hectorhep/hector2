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

#ifndef Hector_test_Canvas_h
#define Hector_test_Canvas_h

#include <TCanvas.h>
#include <TGraph.h>
#include <TGraphErrors.h>
#include <TH1.h>
#include <TLegend.h>
#include <TLine.h>
#include <TObjArray.h>
#include <TObjString.h>
#include <TPaveText.h>

#include <memory>
#include <string>

/// ROOT font code: Times-like (13x) in precision 2 (scalable)
#define font_type(x) 130 + x

namespace hector::root {
  /// A TCanvas with the Hector look and feel: logo, top label, legend, nicely formatted axes
  class Canvas : public TCanvas {
  public:
    /// Transparent text box in NDC coordinates; "@@" in the text starts a new line
    class PaveText : public TPaveText {
    public:
      PaveText(float x1, float y1, float x2, float y2, const char* text = "");
    };

  public:
    /// Build a canvas
    /// \param[in] name Canvas name (also used as file name stem when saving)
    /// \param[in] title Label drawn on the top right of the plot
    /// \param[in] ratio Split the canvas in a main and a ratio pad?
    /// \param[in] draw_logo Draw the Hector logo?
    Canvas(const char* name, const char* title = "", bool ratio = false, bool draw_logo = true);

    void SetSize(float size = 600) { TCanvas::SetCanvasSize(size, 600); }

    /// Format the axes of an object. Its title is parsed as "x title@@y title@@unit?format@@distribution", where the
    /// last three fields are optional
    void Prettify(TH1* obj);

    /// Draw the diagonal of a histogram
    void DrawDiagonal(const TH1* obj);

    void SetTopLabel(const char* lab = "");

    void SetLegendX1(double x) { fLegX1 = x; }
    void SetLegendY1(double y) { fLegY1 = y; }
    /// Add an entry to the legend. The legend height follows the number of entries.
    void AddLegendEntry(const TObject* obj, const char* title, Option_t* option = "lpf");

    /// Save the canvas as a pdf, png, svg, C or root file, named after the canvas, in an existing directory
    /// \param[in] ext extension(s), e.g. "pdf" or "pdf,png"
    void Save(const char* ext, const char* out_dir = ".");

  private:
    void Build();
    void DivideCanvas();
    void BuildTopLabel();
    TLegend* BuildLegend(Double_t x1 = -1.,
                         Double_t y1 = -1.,
                         Double_t x2 = 0.3,
                         Double_t y2 = 0.15,
                         const char* title = "",
                         Option_t* option = "") override;
    static float GetBinning(const TH1* h);

    std::string fTitle;
    std::unique_ptr<PaveText> fTopLabel, fTopLogo;
    std::unique_ptr<TLegend> fLeg;
    double fLegX1, fLegY1;
    bool fRatio, fDrawLogo;
  };
}  // namespace hector::root

#endif
