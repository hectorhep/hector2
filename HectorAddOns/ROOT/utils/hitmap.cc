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
#include <TH1.h>
#include <TH2.h>

#include <cmath>

#include "HectorROOT/Canvas.h"
#include "HectorROOT/DrawUtils.h"

using namespace std;

int main(int argc, char* argv[]) {
  string twiss_filename, interaction_point;
  unsigned int num_particles;
  double crossing_angle_x, crossing_angle_y;
  double hitmaps_dist = -1.;
  double beam_angular_divergence_ip, beam_lateral_width_ip, particles_energy;
  double half_range_x, half_range_y, centre_x, centre_y;
  double s_pos;
  bool reference_orbit;

  hector::ArgsParser args(
      argc,
      argv,
      {{"twiss-file", "Twiss file", &twiss_filename}, {"s-pos", "s-coordinate (m)", &s_pos}},
      {{"show-every", "s-step between two hitmaps", -1, &hitmaps_dist},
       {"num-parts", "number of particles to generate", 1000, &num_particles},
       {"ip-name", "name of the interaction point", "IP5", &interaction_point},
       {"xingangle-x", "crossing angle in the x direction (rad)", 180.e-6, &crossing_angle_x},
       {"xingangle-y", "crossing angle in the y direction (rad)", 0., &crossing_angle_y},
       {"angular-divergence",
        "beam angular divergence at the interaction point (rad)",
        30.23e-6,
        &beam_angular_divergence_ip},
       {"beam-width", "beam lateral width at the interaction point (m)", 13.63e-6, &beam_lateral_width_ip},
       {"particles-energy",
        "beam particles energy (GeV, default: reference energy of the beamline)",
        -1.,
        &particles_energy},
       {"range-x", "horizontal half-range of the hitmaps (mm)", 25., &half_range_x},
       {"range-y", "vertical half-range of the hitmaps (mm)", 50., &half_range_y},
       {"reference-orbit",
        "coordinates relative to the reference orbit (instead of a fixed straight frame)",
        false,
        &reference_orbit},
       {"centre-x", "horizontal centre of the hitmaps (mm, default: mean hit position)", std::nan(""), &centre_x},
       {"centre-y", "vertical centre of the hitmaps (mm, default: mean hit position)", std::nan(""), &centre_y}});
  hector::LatticeContext ctx;
  ctx.model.energy_deviation = reference_orbit;
  hector::io::Twiss parser(twiss_filename, interaction_point, s_pos, 0., ctx);
  parser.beamline()->checkReferenceFrame(s_pos);
  parser.printInfo();

  //const hector::TwoVector offset( -0.097, 0. );
  const hector::TwoVector offset(0., 0.);
  parser.beamline()->offsetElementsAfter(120., offset);

  hector::Propagator prop(parser.beamline());

  if (particles_energy <= 0.)  // by default, particles carry the energy of the lattice reference particle
    particles_energy = parser.context().reference.energy;
  // hits are stored first, as the plotting window is centred on the beam (which is displaced by the crossing angle)
  using Hits = vector<hector::TwoVector>;  // (in mm)
  Hits hits;
  map<float, Hits> m_hits;
  if (hitmaps_dist > 0.)
    for (double s = 0.; s <= s_pos; s += hitmaps_dist)
      m_hits[s] = Hits{};

  using namespace hector::beam;
  GunGenerator gun(*parser.beamline(),
                   {.x = Gaussian{0., beam_lateral_width_ip},
                    .y = Gaussian{0., beam_lateral_width_ip},
                    .tx = Gaussian{crossing_angle_x, beam_angular_divergence_ip},
                    .ty = Gaussian{crossing_angle_y, beam_angular_divergence_ip},
                    .energy = Fixed{particles_energy}});
  H_INFO << gun.parameters();

  unsigned int num_stopped = 0;
  map<const hector::element::ElementPtr, unsigned short> stopped_at;
  const size_t progress_step = std::max<size_t>(1, num_particles / 10);
  for (size_t i = 0; i < num_particles; ++i) {
    if (i % progress_step == 0)
      H_INFO << ">>> Generating particle " << i << " / " << num_particles;

    hector::Particle p = gun.shoot();
    try {  // propagation through the beamline
      prop.propagate(p, s_pos);
      const hector::TwoVector pos(p.stateVectorAt(s_pos).position() - offset);
      hits.emplace_back(pos.x() * 1.e3, pos.y() * 1.e3);
    } catch (hector::ParticleStoppedException& pse) {
      stopped_at[pse.stoppingElement()]++;
      num_stopped++;
    }
    // the trajectory already computed (up to the stopping point, if any) is used for all intermediate hitmaps
    for (auto& hm : m_hits) {
      try {
        const hector::TwoVector pos(p.stateVectorAt(hm.first).position() - offset);
        hm.second.emplace_back(pos.x() * 1.e3, pos.y() * 1.e3);  // (in mm, as the histograms)
      } catch (hector::Exception&) {
        continue;  // the particle did not reach this position
      }
    }
  }
  // histograms centred on the mean hit position (unless specified), to follow the beam displacement
  auto build_hitmap = [&](const string& name, const Hits& pts) {
    double mean_x = 0., mean_y = 0.;
    for (const auto& pt : pts) {
      mean_x += pt.x() / pts.size();
      mean_y += pt.y() / pts.size();
    }
    const double cx = std::isnan(centre_x) ? mean_x : centre_x, cy = std::isnan(centre_y) ? mean_y : centre_y;
    auto* hm = new TH2D(name.c_str(),
                        "x (mm)@@y (mm)",
                        200,
                        cx - half_range_x,
                        cx + half_range_x,
                        200,
                        cy - half_range_y,
                        cy + half_range_y);
    unsigned int num_outside = 0;
    for (const auto& pt : pts) {
      hm->Fill(pt.x(), pt.y());
      if (std::fabs(pt.x() - cx) >= half_range_x || std::fabs(pt.y() - cy) >= half_range_y)
        ++num_outside;
    }
    if (num_outside > 0)
      H_WARNING << num_outside << " particles are outside the window of " << name << " (centre: (" << cx << ", " << cy
                << ") mm, half-ranges: (" << half_range_x << ", " << half_range_y
                << ") mm): consider the --range-x/--range-y options.";
    return hm;
  };
  auto* hitmap_ptr = build_hitmap("hitmap", hits);
  auto& hitmap = *hitmap_ptr;
  map<float, TH2D*> m_hitmaps;
  for (const auto& hm : m_hits)
    m_hitmaps[hm.first] = build_hitmap(Form("hitmap_s%.3f", hm.first), hm.second);
  H_INFO.log([&](auto& log) {
    log << Form("%.1f%% of particles (%d/%d) stopped before s = %.2f",
                100. * num_stopped / num_particles,
                num_stopped,
                num_particles,
                s_pos);
    for (const auto& se : stopped_at) {
      log << "\n\t>> "
          << Form("%.1f%% of particles (%d/%d) stopped in ", 100. * se.second / num_particles, se.second, num_particles)
          << se.first->name() << " " << se.first->typeName();
    }
  });

  const string top_label = Form("s = %.2f m, #alpha_{X} = %.1f #murad", s_pos, crossing_angle_x * 1.e6);
  {
    hector::root::Canvas c("hitmap", top_label.c_str());
    hitmap.Draw("colz");
    c.Prettify(&hitmap);  // (also reserves the space for the palette)

    hector::root::Canvas::PaveText(
        0.01,
        0.,
        0.05,
        0.05,
        Form("#scale[0.3]{Beamline: %s}", twiss_filename.substr(twiss_filename.find_last_of("/\\") + 1).c_str()))
        .Draw();

    c.Save("pdf");
  }
  if (m_hitmaps.size() > 0) {
    hector::root::Canvas c("hitmap_combined", top_label.c_str());
    unsigned int num_rows = sqrt(m_hitmaps.size()),
                 num_cols = m_hitmaps.size() / num_rows + (m_hitmaps.size() % num_rows == 0 ? 0 : 1);
    c.Divide(num_cols, num_rows);  // (columns first)
    c.Pad()->SetTopMargin(0.2);
    unsigned short i = 0;
    for (auto& hm : m_hitmaps) {
      c.cd(i + 1);
      hm.second->Draw("colz");
      c.Prettify(hm.second);
      i++;
    }
    c.Save("pdf");
  }

  return 0;
}
