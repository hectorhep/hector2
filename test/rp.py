#!/usr/bin/env python3

import pyhector
from sys import argv
from ROOT import TFile, TH1D, TH2D

def main(argv):
    num_particles = 100
    if len(argv) > 1:
        num_particles = int(argv[1])

    parser = pyhector.Twissparser(argv[0], 'IP5', 250.)
    print('Twiss file generated on:', parser.header['production_date'])
    #parser.beamline.offsetElementsAfter(120., pyhector.TwoVector(-0.097, 0.))
    prop = pyhector.Propagator(parser.beamline)  # the Twiss beamline is already sequenced
    #print(parser.beamline.elements)
    rps = parser.beamline.find(r'XRPH\.')
    #print([rp.name for rp in rps])
    max_s = max([rp.s+rp.length for rp in rps])*1.01
    hm_pot = {}  # by RP name
    stopping_elements = {}
    for rp in rps:
        hm_pot[rp.name] = TH2D('hm_pot_'+rp.name, rp.name+';x (mm);y (mm)', 200, -25., 25., 200, -25., 25. )

    gun_params = pyhector.GunParameters(
        x=pyhector.Gaussian(0., 10.e-6), y=pyhector.Gaussian(0., 10.e-6),  # vertex size
        tx=pyhector.Gaussian(191.546e-6, 20.e-6), ty=pyhector.Gaussian(0., 20.e-6))  # crossing angle / beam divergence
    gun = pyhector.GunGenerator(parser.context.reference, gun_params)

    xi_values = [0.05]  # the momentum loss is drawn from a fixed spectrum, set for each value below

    hm_vertex = TH2D('hm_vertex', ';x (mm);y (mm)', 200, -1.e-1, 1.e-1, 200, -1.e-1, 1.e-1)
    h_tx = TH1D('h_tx', ';#theta_{x} (mrad);Events', 250, -1., 1. )
    for i in range(num_particles):
        if i % max(num_particles // 10, 1) == 0:
            print('particle', i, '/', num_particles, 'generated')
        for xi in xi_values:
            gun_params.xi = pyhector.Fixed(xi)
            gun.parameters = gun_params
            p = gun.shoot()
            initial_state = p.firstStateVector
            hm_vertex.Fill(initial_state.x*1.e3, initial_state.y*1.e3)
            h_tx.Fill(initial_state.Tx*1.e3)
            try:
                prop.propagate(p, max_s)
            except pyhector.ParticleStoppedException as e:
                elem = e.stoppingElement.name+' '+str(e.stoppingElement.type)
                #print(e.stoppingElement.s)
                stopping_elements[elem] = stopping_elements.get(elem, 0) + 1
                continue
            for rp in rps:
                sv = p.stateVectorAt(rp.s)
                hm_pot[rp.name].Fill(sv.x*1.e3, sv.y*1.e3)

    for elem, num_stop in sorted(stopping_elements.items(), key=lambda kv: (kv[1], kv[0]), reverse=True):
        print('%.2f%% of particles stopped in %s' % (100.*num_stop/num_particles, elem))

    f = TFile('output.root', 'recreate')
    hm_vertex.Write()
    h_tx.Write()
    for rp in rps:
        hm_pot[rp.name].Write()
    f.Write()

if __name__ == '__main__':
    if len(argv) < 2:
        print('Usage:', argv[0], 'Twiss-file')
        exit(0)
    main(argv[1:])
