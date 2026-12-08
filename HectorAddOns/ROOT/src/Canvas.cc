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

#include <TAxis.h>
#include <TH1.h>
#include <TVirtualPad.h>
#include <TString.h>

#include <algorithm>
#include <sstream>
#include <vector>

#include "HectorROOT/Canvas.h"

using namespace hector::root;

namespace {
  constexpr int kFont = 132;                 ///< font used everywhere (Times, scalable)
  constexpr double kLabelSize = 0.038;       ///< axis labels size
  constexpr double kTitleSize = 0.05;        ///< axis titles size
  constexpr double kLegendRowHeight = 0.04;  ///< height of one legend row (NDC)

  /// Split a string on a separator (single or multi-character), without ROOT's owning arrays
  std::vector<std::string> split(const std::string& str, const std::string& sep) {
    std::vector<std::string> out;
    size_t start = 0, pos;
    while ((pos = str.find(sep, start)) != std::string::npos) {
      out.emplace_back(str.substr(start, pos - start));
      start = pos + sep.size();
    }
    out.emplace_back(str.substr(start));
    return out;
  }
}  // namespace

//------------------------------------------------------------------
// Text box
//------------------------------------------------------------------

Canvas::PaveText::PaveText(float x1, float y1, float x2, float y2, const char* text)
    : TPaveText(x1, y1, x2, y2, "NDC") {
  for (const auto& line : split(text, "@@"))
    if (!line.empty())
      AddText(line.c_str());
  SetFillColor(0);
  SetFillStyle(0);
  SetLineColor(0);
  SetLineWidth(0);
  SetBorderSize(0);  // no frame: a bordered box would hide part of the axes it overlaps
  SetShadowColor(0);
  SetTextAlign(kHAlignLeft + kVAlignTop);
  SetTextFont(kFont);
  SetTextSize(0.058);
}

//------------------------------------------------------------------
// Canvas
//------------------------------------------------------------------

Canvas::Canvas(const char* name, const char* title, bool ratio, bool draw_logo)
    : TCanvas(name, "", 800, 800), fTitle(title), fLegX1(0.5), fLegY1(0.75), fRatio(ratio), fDrawLogo(draw_logo) {
  Build();
}

void Canvas::Build() {
  SetLeftMargin(0.14);
  SetTopMargin(0.06);
  SetRightMargin(0.1);
  SetBottomMargin(0.15);
  SetTicks(1, 1);

  cd();
  if (fDrawLogo) {
    fTopLogo = std::make_unique<PaveText>(0.14, 0.95, 0.2, 1.01);
    fTopLogo->SetTextSize(0.04);
    fTopLogo->SetTextAlign(kHAlignLeft + kVAlignTop);
    fTopLogo->AddText("#font[32]{Hector}");
    fTopLogo->AddText("#scale[0.7]{simulation}");
  }
  SetTopLabel();
  if (fRatio)
    DivideCanvas();
}

void Canvas::DivideCanvas() {
  Divide(1, 2);
  auto *p1 = dynamic_cast<TPad*>(GetPad(1)), *p2 = dynamic_cast<TPad*>(GetPad(2));
  p1->SetPad(0., 0.5, 1., 1.);
  p2->SetPad(0., 0.0, 1., 0.5);
  for (auto* p : {p1, p2}) {
    p->SetLeftMargin(GetLeftMargin());
    p->SetRightMargin(GetRightMargin());
    p->SetTicks(1, 1);
  }
  p1->SetBottomMargin(0.07);
  p2->SetTopMargin(0.07);
  p1->SetTopMargin(GetTopMargin() + 0.08);
  p2->SetBottomMargin(GetBottomMargin() + 0.03);
  cd(1);
}

float Canvas::GetBinning(const TH1* h) {
  if (!h)
    return -1.;
  return (h->GetXaxis()->GetXmax() - h->GetXaxis()->GetXmin()) / h->GetXaxis()->GetNbins();
}

void Canvas::Prettify(TH1* obj) {
  for (auto* ax : {obj->GetXaxis(), obj->GetYaxis(), obj->GetZaxis()}) {
    ax->SetLabelFont(kFont);
    ax->SetLabelSize(kLabelSize);
    ax->SetTitleFont(kFont);
    ax->SetTitleSize(kTitleSize);
  }
  obj->GetYaxis()->SetTitleOffset(1.4);
  if (fRatio) {
    obj->GetXaxis()->SetTitleOffset(1.4);
    obj->GetXaxis()->SetTickLength(0.05);
    obj->GetYaxis()->SetTickLength(0.03);
  }
  obj->SetStats(false);
  if (obj->InheritsFrom("TH2") && gPad)  // room for the colour palette
    gPad->SetRightMargin(0.16);

  // axis titles, parsed from "x@@y@@unit?format@@distribution"
  const std::string title = obj->GetTitle();
  if (title.find("@@") == std::string::npos) {
    obj->GetXaxis()->SetTitle(title.c_str());
    obj->SetTitle("");
    return;
  }
  const auto tok = split(title, "@@");
  std::string x_title = tok[0], y_title = tok.size() > 1 ? tok[1] : "", unit, form_spec;
  if (tok.size() > 2) {
    unit = tok[2];
    if (const auto sep = unit.find('?'); sep != std::string::npos) {  // extract the format specifier
      form_spec = unit.substr(sep + 1);
      unit = unit.substr(0, sep);
    }
  }
  const std::string distrib = tok.size() > 3 ? tok[3] : "";
  if (!unit.empty() || !form_spec.empty()) {
    if (!unit.empty())
      x_title = Form("%s (%s)", x_title.c_str(), unit.c_str());
    const std::string bin = form_spec.empty() ? std::to_string(static_cast<unsigned int>(GetBinning(obj)))
                                              : std::string(Form(("%" + form_spec).c_str(), GetBinning(obj)));
    if (!distrib.empty())
      y_title = Form("%s (%s / %s %s)", y_title.c_str(), distrib.c_str(), bin.c_str(), unit.c_str());
    else
      y_title = Form("%s / %s %s", y_title.c_str(), bin.c_str(), unit.c_str());
  }
  obj->GetXaxis()->SetTitle(x_title.c_str());
  obj->GetYaxis()->SetTitle(y_title.c_str());
  obj->SetTitle("");
}

void Canvas::DrawDiagonal(const TH1* obj) {
  TLine l;
  l.SetLineWidth(2);
  l.SetLineColor(kGray);
  l.SetLineStyle(2);
  l.DrawLine(
      obj->GetXaxis()->GetXmin(), obj->GetYaxis()->GetXmin(), obj->GetXaxis()->GetXmax(), obj->GetYaxis()->GetXmax());
}

void Canvas::SetTopLabel(const char* lab) {
  cd();
  if (lab && *lab)
    fTitle = lab;
  if (!fTopLabel)
    BuildTopLabel();
  else
    fTopLabel->Clear();
  fTopLabel->AddText(fTitle.c_str());
}

void Canvas::BuildTopLabel() {
  cd();
  fTopLabel = std::make_unique<PaveText>(0.5, 0.945, 0.925, 0.96);
  fTopLabel->SetTextSize(0.035);
  fTopLabel->SetTextAlign(kHAlignRight + kVAlignBottom);
}

TLegend* Canvas::BuildLegend(Double_t x1, Double_t y1, Double_t, Double_t, const char*, Option_t*) {
  if (!fLeg) {
    if (fRatio)
      cd(1);
    if (x1 > 0.)
      fLegX1 = x1;
    if (y1 > 0.)
      fLegY1 = y1;
    fLeg = std::make_unique<TLegend>(fLegX1, fLegY1, fLegX1 + 0.3, fLegY1 + kLegendRowHeight);
    fLeg->SetBorderSize(0);
    fLeg->SetFillStyle(0);
    fLeg->SetTextFont(kFont);
    fLeg->SetTextSize(0.035);
  }
  return fLeg.get();
}

void Canvas::AddLegendEntry(const TObject* obj, const char* title, Option_t* option) {
  if (!fLeg)
    BuildLegend();
  fLeg->AddEntry(obj, title, option);
  // the legend grows downwards from its top edge, with a height following the number of entries
  const double y2 = fLegY1 + 0.15;
  fLeg->SetY2(y2);
  fLeg->SetY1(y2 - fLeg->GetNRows() * kLegendRowHeight);
}

void Canvas::Save(const char* ext, const char* out_dir) {
  cd();
  if (fLeg)
    fLeg->Draw();
  if (fTopLogo)
    fTopLogo->Draw();
  if (fTopLabel)
    fTopLabel->Draw();
  std::stringstream ss(ext);
  std::string e;
  while (std::getline(ss, e, ',')) {
    if (e != "pdf" && e != "png" && e != "svg" && e != "C" && e != "root")
      continue;
    SaveAs(Form("%s/%s.%s", out_dir, GetName(), e.c_str()));
  }
}
