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

#include <Hector/Beamline.h>
#include <Hector/IO/TwissHandler.h>
#include <Hector/ParticleStoppedException.h>
#include <Hector/Propagator.h>
#include <Hector/Utils/ArgsParser.h>
#include <Hector/Utils/BeamProducer.h>
#include <Hector/Utils/Timer.h>
#include <TAxis.h>
#include <TGraph.h>
#include <TH2.h>
#include <THStack.h>
#include <TMultiGraph.h>
#include <TStyle.h>

#include <iostream>

#include "HectorROOT/Canvas.h"
#include "HectorROOT/DrawUtils.h"

using namespace std;

TGraphErrors mean_trajectory(const TMultiGraph&);

int main(int argc, char* argv[]) {
  //hector::Exception::setLoggingThreshold(hector::ExceptionType::info);

  vector<string> twiss_filenames, meas_filenames;
  vector<int> colours;
  string ip_name;
  vector<double> crossing_angles_x, crossing_angles_y, offset;
  double max_s;
  double beam_lateral_width_ip, beam_angular_divergence_ip;
  double xi;
  double scale_x, scale_y;
  unsigned int num_particles;
  bool show_paths = false, dipoles_enable, kickers_enable, sextupoles_enable, reference_orbit, draw_monitors = false, dump_beamlines, draw_apertures;

  hector::ArgsParser(
      argc,
      argv,
      {{"twiss-files", "beamline(s) Twiss file(s)", &twiss_filenames, 'i'}},
      {{"ip-name", "name of the interaction point", "IP5", &ip_name, 'c'},
       {"max-s", "maximal s-coordinate (m)", 250., &max_s},
       {"num-parts", "number of particles to generate", 2000, &num_particles, 'n'},
       {"xi", "particles momentum loss", 0.1, &xi},
       {"offset", "beam position at bunch crossing (m)", vector<double>(2, 0.), &offset, 'o'},
       {"alpha-x", "crossing angle in the x direction (rad)", vector<double>(2, 180.e-6), &crossing_angles_x, 'x'},
       {"alpha-y", "crossing angle in the y direction (rad)", vector<double>(2, 0.), &crossing_angles_y, 'y'},
       {"scale-x", "horizontal coordinate scaling (m)", 0.1, &scale_x},
       {"scale-y", "vertical coordinate scaling (m)", 0.05, &scale_y},
       {"beam-divergence", "beam angular divergence (rad)", 30.23e-6, &beam_angular_divergence_ip, 'r'},
       {"beam-width", "beam transverse width (m)", 16.63e-6, &beam_lateral_width_ip, 'w'},
       {"show-paths", "show individual particle paths", false, &show_paths},
       {"simulate-dipoles", "Simulate the dipole effects?", true, &dipoles_enable},
       {"simulate-kickers", "Simulate the kickers effects?", false, &kickers_enable},
       {"reference-orbit",
        "coordinates relative to the reference orbit (instead of a fixed straight frame)",
        false,
        &reference_orbit},
       {"simulate-sextupoles", "Simulate the sextupoles effects (thin-lens kicks)?", false, &sextupoles_enable},
       {"meas-files", "list of measurements files", vector<string>{}, &meas_filenames, 'm'},
       {"draw-monitors", "show monitors output", false, &draw_monitors},
       {"draw-apertures",
        "show the apertures extension, and where the particles are stopped by them",
        true,
        &draw_apertures},
       {"colours", "beam colours", vector<int>{kBlue + 1, kRed + 1}, &colours},
       {"dump-beamlines", "dump beamlines in terminal", false, &dump_beamlines, 'd'}});

  if (offset.size() < 1)
    throw H_ERROR << "Beam position at bunch crossing is invalid.";
  else if (offset.size() < 2)
    offset.emplace_back(offset.at(0));

  //--- general propagation parameters
  hector::LatticeContext ctx;
  ctx.model.kickers = kickers_enable;
  ctx.model.dipoles = dipoles_enable;
  ctx.model.sextupoles = sextupoles_enable;
  ctx.model.energy_deviation = reference_orbit;

  //--- define the propagator objects
  vector<hector::Propagator> propagators;

  vector<TMultiGraph*> mg_x, mg_y;
  vector<std::unique_ptr<TH1D> > h_timing;
  vector<map<hector::element::Element*, std::unique_ptr<TH2D> > > monitors_plts(twiss_filenames.size());

  for (const auto& fn : twiss_filenames)
    h_timing.emplace_back(new TH1D(("timing" + fn).c_str(), "Propagation time@@Event@@ms?.2f", 100, 0., 10.));

  unsigned short i = 0;
  for (const auto& fn : twiss_filenames) {
    if (fn == "")
      continue;
    const hector::io::Twiss parser(fn, ip_name, max_s, 0., ctx);
    ctx = parser.context();  // reference particle of the Twiss file header (the last one is retained)
    parser.beamline()->checkReferenceFrame(max_s);
    //parser.beamline()->offsetElementsAfter( 120., hector::TwoVector( 0.097, 0. ) );
    //parser.beamline()->offsetElementsAfter( 120., hector::TwoVector( +0.097, 0. ) );
    //parser.printInfo();
    if (!parser.beamline())
      throw runtime_error("Failed to parse the beamline!");
    auto bl = new hector::Beamline(*parser.beamline());

    propagators.emplace_back(bl);
    mg_x.emplace_back(new TMultiGraph);
    mg_y.emplace_back(new TMultiGraph);

    if (draw_monitors)
      for (const auto& elemPtr : bl->elements())
        if (elemPtr->type() == hector::element::aMonitor)
          monitors_plts[i][elemPtr.get()].reset(
              new TH2D(Form("bl%d_%s", i, elemPtr->name().c_str()),
                       Form("%s (s=%.2fm);x (mm);y (mm)", elemPtr->name().c_str(), elemPtr->s()),
                       100,
                       -25.,
                       25.,
                       100,
                       -25.,
                       25.));

    //--- look at the beamline(s)
    if (dump_beamlines)
      bl->dump(std::cout);

    auto rps = bl->find("XRPH\\.");
    cout << "---> beamline " << fn << " has " << rps.size() << " horizontal Roman pots!" << endl;
    for (const auto& rp : rps)
      cout << " >> Roman pot " << rp->name() << " at s=" << rp->s() << " m" << endl;
    ++i;
  }

  using namespace hector::beam;
  GunGenerator gun(ctx.reference,
                   {.x = Gaussian{offset.at(0), beam_lateral_width_ip}, .y = Gaussian{offset.at(1), beam_lateral_width_ip}});
  H_INFO << gun.parameters();

  hector::Timer tmr;

  // where the particles are stopped (one trajectory end point per stopped particle) and by which element
  vector<TGraph> gr_stop_x(propagators.size()), gr_stop_y(propagators.size());
  vector<map<string, unsigned int> > stopped_by(propagators.size());
  vector<unsigned int> num_stopped(propagators.size(), 0), num_shot(propagators.size(), 0);

  for (size_t i = 0; i < num_particles; ++i) {
    if (num_particles > 10 && i % (num_particles / 10) == 0)
      cout << "> event " << i << " / " << num_particles << endl;

    unsigned short j = 0;
    for (const auto& prop : propagators) {
      const double crossing_angle_x =
          (crossing_angles_x.size() == propagators.size()) ? crossing_angles_x.at(j) : crossing_angles_x.at(0);
      const double crossing_angle_y =
          (crossing_angles_y.size() == propagators.size()) ? crossing_angles_y.at(j) : crossing_angles_y.at(0);
      auto params = gun.parameters();  // (the crossing angle depends on the beamline)
      params.tx = Gaussian{crossing_angle_x, beam_angular_divergence_ip};
      params.ty = Gaussian{crossing_angle_y, beam_angular_divergence_ip};
      gun.setParameters(params);
      hector::Particle p = gun.shoot();
      p.firstStateVector().setXi(xi, ctx.reference.energy);
      //      p.firstStateVector().setKick( 0. );
      //      cout << p.firstStateVector().kick() << endl;
      //----- beamline propagation
      TGraph gr_x, gr_y;  // 1 graph for each trajectory
      tmr.reset();
      ++num_shot[j];
      bool stopped = false;
      try {
        prop.propagate(p, max_s);
      } catch (hector::ParticleStoppedException& e) {
        stopped = true;
        ++num_stopped[j];
        ++stopped_by[j][e.stoppingElement()->name()];
      }
      h_timing[j]->Fill(tmr.elapsed() * 1.e3);  // in ms
      if (stopped) {                            // last point of the trajectory computed before the particle was stopped
        gr_stop_x[j].SetPoint(gr_stop_x[j].GetN(), p.lastS(), p.lastStateVector().position().x());
        gr_stop_y[j].SetPoint(gr_stop_y[j].GetN(), p.lastS(), p.lastStateVector().position().y());
      }
      for (const auto& pos : p) {
        gr_x.SetPoint(gr_x.GetN(), pos.first, pos.second.position().x());
        gr_y.SetPoint(gr_y.GetN(), pos.first, pos.second.position().y());
      }
      if (draw_monitors) {
        for (const auto& elemPtr : prop.beamline()->elements()) {
          if (elemPtr->type() != hector::element::aMonitor)
            continue;
          try {
            const auto sv_mon = p.stateVectorAt(elemPtr->s() + 0.5 * elemPtr->length());
            monitors_plts[j][elemPtr.get()]->Fill(sv_mon.x() * 1.e3, sv_mon.y() * 1.e3);
          } catch (hector::Exception&) {
          }
        }
      }
      gr_x.SetLineColorAlpha(colours.at(j), 0.05);
      gr_y.SetLineColorAlpha(colours.at(j), 0.05);
      gr_x.SetLineWidth(1);
      gr_y.SetLineWidth(1);
      mg_x[j]->Add((TGraph*)gr_x.Clone());
      mg_y[j]->Add((TGraph*)gr_y.Clone());
      ++j;
    }
  }

  // fraction of particles stopped by the apertures, and where
  for (size_t j = 0; j < propagators.size(); ++j) {
    H_INFO.log([&](auto& log) {
      log << Form("Beam %zu: %.1f%% of the particles (%u/%u) stopped by the apertures before s = %.1f m",
                  j + 1,
                  num_shot[j] > 0 ? 100. * num_stopped[j] / num_shot[j] : 0.,
                  num_stopped[j],
                  num_shot[j],
                  max_s);
      for (const auto& [name, num] : stopped_by[j])
        log << Form("\n\t>> %5.1f%% in %s", 100. * num / num_shot[j], name.c_str());
    });
  }

  // drawing part

  {
    ostringstream os_xa;
    for (unsigned short i = 0; i < crossing_angles_x.size(); ++i) {
      if (i > 0)
        os_xa << "/";
      os_xa << Form("%.1f", crossing_angles_x.at(i) * 1.e6);
    }
    hector::root::Canvas c("beamline",
                           Form("E_{p} = %.1f TeV, #alpha_{X} = %s #murad",
                                ctx.reference.energy * 1.e-3, /* GeV->TeV */
                                os_xa.str().c_str()),
                           true);
    c.SetWindowSize(800, 800);
    //c.SetGrayscale();

    TGraph gr_bpm_meas_x[5], gr_rp_meas_x[5];
    unsigned short ifn = 0;
    for (const auto& fn : meas_filenames) {
      ifstream mf(fn);
      while (!mf.eof()) {
        vector<string> fields;
        string str;
        getline(mf, str);
        istringstream iss(str);
        if (str[0] == '#')
          continue;
        unsigned short j = 0;
        while (iss >> str) {
          if (j > 3)
            break;
          fields.emplace_back(str);
          ++j;
        }
        if (fields.size() == 0)
          continue;
        switch (stoi(fields.at(0))) {
          case 1:  // BPM
            if (stod(fields.at(2)) != -1.)
              gr_bpm_meas_x[ifn].SetPoint(gr_bpm_meas_x[ifn].GetN(), stod(fields.at(1)), +stod(fields.at(2)) * 1.e-3);
            if (stod(fields.at(3)) != -1.)
              gr_bpm_meas_x[ifn].SetPoint(gr_bpm_meas_x[ifn].GetN(), stod(fields.at(1)), -stod(fields.at(3)) * 1.e-3);
            break;
          case 2:  // RP
            if (stod(fields.at(2)) != -1.)
              gr_rp_meas_x[ifn].SetPoint(gr_rp_meas_x[ifn].GetN(), stod(fields.at(1)), +stod(fields.at(2)) * 1.e-3);
            if (stod(fields.at(3)) != -1.)
              gr_rp_meas_x[ifn].SetPoint(gr_rp_meas_x[ifn].GetN(), stod(fields.at(1)), -stod(fields.at(3)) * 1.e-3);
            break;
        }
      }
      ++ifn;
    }

    struct plot_t {
      char axis;
      vector<TMultiGraph*>& gr;
      double scale;
    };

    unsigned short i = 0;
    TMultiGraph* mg[2];
    for (auto& plt : vector<plot_t>{{'x', mg_x, scale_x}, {'y', mg_y, scale_y}}) {
      c.cd(i + 1);
      mg[i] = new TMultiGraph;
      for (unsigned short j = 0; j < propagators.size(); ++j) {
        TGraphErrors g_mean = mean_trajectory(*plt.gr[j]);
        g_mean.SetLineColor(colours.at(j));
        g_mean.SetFillColorAlpha(colours.at(j), 0.33);
        if (show_paths)  // TMultiGraph::Add() only accepts a TGraph: copy the individual paths
          for (auto* path : *plt.gr[j]->GetListOfGraphs())
            mg[i]->Add(static_cast<TGraph*>(path->Clone()));
        mg[i]->Add((TGraph*)g_mean.Clone());
      }
      mg[i]->Draw("a2");
      mg[i]->SetTitle(Form(".@@%c (m)", plt.axis));
      mg[i]->GetXaxis()->SetLimits(0., max_s);
      mg[i]->GetYaxis()->SetRangeUser(-plt.scale, plt.scale);
      c.Prettify(mg[i]->GetHistogram());

      unsigned short j = 0;
      for (const auto& prop : propagators) {
        hector::root::drawBeamline(
            plt.axis, prop.beamline(), j, ip_name.c_str(), plt.scale, 0., max_s, draw_apertures, colours.at(j));
        if (draw_apertures) {  // end points of the trajectories of the particles stopped by an aperture
          auto& gr_stop = (plt.axis == 'x') ? gr_stop_x.at(j) : gr_stop_y.at(j);
          if (gr_stop.GetN() > 0) {
            auto* markers = static_cast<TGraph*>(gr_stop.Clone());
            markers->SetMarkerStyle(kFullCircle);
            markers->SetMarkerSize(0.4);
            markers->SetMarkerColorAlpha(colours.at(j), 0.5);
            markers->Draw("p same");
          }
        }
        ++j;
      }

      if (i == 0)
        for (unsigned short j = 0; j < meas_filenames.size(); ++j) {
          gr_bpm_meas_x[j].SetMarkerStyle(26);
          gr_bpm_meas_x[j].Draw("p,same");
          gr_rp_meas_x[j].SetMarkerStyle(20);
          gr_rp_meas_x[j].Draw("p,same");
        }

      mg[i]->Draw("l3");
      mg[i]->GetXaxis()->SetLabelSize(0.055);
      if (i > 0)
        mg[i]->GetXaxis()->SetTitleOffset(0.7);
      mg[i]->GetYaxis()->SetLabelSize(0.055);
      mg[i]->GetYaxis()->SetTitleSize(0.1);
      mg[i]->GetYaxis()->SetTitleOffset(0.65);
      mg[i]->GetXaxis()->SetTitle("");
      c.GetPad(i + 1)->SetGrid(1, 1);
      ++i;
    }

    c.cd();
    ostringstream os;
    unsigned short j = 1;
    for (const auto& fn : twiss_filenames) {
      os << ((j == 1) ? "" : " - ") << "#color[" << colours[j - 1] << "]{Beam " << j
         << "}: " << Form("%s", fn.substr(fn.find_last_of("/\\") + 1).c_str());
      ++j;
    }
    const char* label = Form("#scale[0.33]{%s}", os.str().c_str());
    hector::root::Canvas::PaveText pt(0.0, 0.0, 0.15, 0.01, label);
    pt.SetTextAlign(kHAlignLeft + kVAlignBottom);
    pt.Draw();

    c.Save("pdf");
    for (unsigned short k = 0; k < i; ++k)
      delete mg[k];
  }
  {  // draw the legend
    hector::root::Canvas c("beamline_legend", "", false, false);
    hector::root::ElementsLegend leg;
    gStyle->SetOptStat(0);
    for (const auto& prop : propagators)
      leg.feedBeamline(prop.beamline());
    leg.Draw();
    c.Save("pdf");
  }
  if (draw_monitors) {
    unsigned short i = 0;
    for (auto& mp : monitors_plts) {
      hector::root::Canvas c(Form("monitors_beam%d", i + 1), Form("Beam %d", i + 1));
      const unsigned short num_x = ceil(sqrt(mp.size())), num_y = ceil(mp.size() * 1. / num_x);
      c.Divide(num_x, num_y);
      unsigned short j = 0;
      for (auto& plt : mp) {
        c.cd(++j);
        plt.second->Draw("colz");
        //c.Prettify( plt.second );
      }
      c.Save("pdf");
      ++i;
    }
  }
  {
    hector::root::Canvas c("propagation_time", Form("%d events, s_{max} = %.1f m", num_particles, max_s));
    gStyle->SetOptStat(1111);
    THStack hs;
    unsigned short i = 0;
    for (auto& h : h_timing) {
      if (i == 0)
        hs.SetTitle(h->GetTitle());
      h->SetLineColor(colours.at(i));
      h->SetFillColor(colours.at(i));
      h->SetFillStyle(3004 + i);
      c.AddLegendEntry(h.get(), Form("Beam %d", ++i), "f");
      hs.Add(h.get());
    }
    hs.Draw("h,nostack");
    c.Prettify(hs.GetHistogram());
    hs.SetTitle("");
    c.SetLogy();
    c.Save("pdf");
  }

  return 0;
}

TGraphErrors mean_trajectory(const TMultiGraph& amg) {
  map<double, double> mean_val;
  map<double, unsigned int> num_vals;
  // first loop to extract the mean and number of points
  for (const auto& obj : *amg.GetListOfGraphs()) {
    const auto gr = dynamic_cast<TGraph*>(obj);
    for (int i = 0; i < gr->GetN(); ++i) {
      double x, y;
      gr->GetPoint(i, x, y);
      mean_val[x] += y;
      num_vals[x]++;
    }
  }

  for (auto& v : mean_val)
    v.second /= num_vals[v.first];  // extract the mean

  // second loop to extract the variance
  map<double, double> err_val;

  for (const auto& obj : *amg.GetListOfGraphs()) {
    const auto gr = dynamic_cast<TGraph*>(obj);
    for (int i = 0; i < gr->GetN(); ++i) {
      double x, y;
      gr->GetPoint(i, x, y);
      err_val[x] += pow(y - mean_val.at(x), 2) / num_vals.at(x);
    }
  }

  for (auto& v : err_val)
    v.second = sqrt(v.second);
  assert(err_val.size() == mean_val.size());

  TGraphErrors out;
  unsigned short i = 0, j = 0;
  for (const auto& v : mean_val)
    out.SetPoint(i++, v.first, v.second);
  for (const auto& v : err_val)
    out.SetPointError(j++, 0., v.second);
  return out;
}
