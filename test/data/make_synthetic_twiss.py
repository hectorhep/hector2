#!/usr/bin/env python3
"""Generate test/data/twiss_synthetic.tfs, a small MAD-X-style Twiss table used by the tests.

The lattice is deliberately simple: the checked quantities (transfer matrices, apertures, stopping elements) can be
computed by hand. The beta/dispersion columns are placeholders: they are read, but never used by the propagation.
S is the entrance of each element, which is the convention of the Hector Twiss parser.
Usage: make_synthetic_twiss.py > twiss_synthetic.tfs
"""

IP = 100.  # position of the interaction point in the table (m)

# name, keyword, s - s_IP (m), length (m), k0l, k1l, hkick, vkick, (apertype, aper_1..4)
NONE = ('NONE', 0., 0., 0., 0.)
ELEMENTS = [
    ('MQ.A.L5', 'QUADRUPOLE', -30., 2., 0., -0.02, 0., 0., NONE),
    ('BPM.L5', 'MONITOR', -20., 0., 0., 0., 0., 0., NONE),
    ('IP5', 'MARKER', 0., 0., 0., 0., 0., 0., NONE),
    ('MQ.A.R5', 'QUADRUPOLE', 10., 2., 0., 0.02, 0., 0., ('RECTANGLE', 0.04, 0.04, 0., 0.)),
    ('MQ.B.R5', 'QUADRUPOLE', 30., 2., 0., -0.02, 0., 0., ('RECTANGLE', 0.04, 0.04, 0., 0.)),
    ('MB.A.R5', 'SBEND', 50., 4., 2.e-5, 0., 0., 0., ('CIRCLE', 0.03, 0., 0., 0.)),
    ('MCBH.R5', 'HKICKER', 60., 0.5, 0., 0., 1.e-5, 0., NONE),
    ('BPM.R5', 'MONITOR', 80., 0., 0., 0., 0., 0., NONE),
    ('MQ.C.R5', 'QUADRUPOLE', 90., 2., 0., 0.02, 0., 0., ('ELLIPSE', 0.04, 0.03, 0., 0.)),
    ('MQ.D.R5', 'QUADRUPOLE', 110., 2., 0., -0.02, 0., 0., ('RECTELLIPSE', 0.03, 0.03, 0.04, 0.04)),
]

HEADER = [
    ('NAME', 's', 'TWISS'), ('TYPE', 's', 'TWISS'), ('SEQUENCE', 's', 'LHCB1'), ('PARTICLE', 's', 'PROTON'),
    ('MASS', 'le', 0.938272046), ('CHARGE', 'le', 1.), ('ENERGY', 'le', 6500.), ('LENGTH', 'le', 140.),
    ('DATE', 's', '07/12/26'), ('TIME', 's', '12.00.00'),
]
COLUMNS = ['NAME', 'KEYWORD', 'S', 'L', 'BETX', 'BETY', 'X', 'Y', 'DX', 'DY', 'K0L', 'K1L', 'HKICK', 'VKICK',
           'APERTYPE', 'APER_1', 'APER_2', 'APER_3', 'APER_4']
TYPES = ['%s', '%s'] + ['%le'] * 12 + ['%s'] + ['%le'] * 4

print('\n'.join('@ %-12s %%%s %s' % (k, t, ('"%s"' % v) if t == 's' else '%.10g' % v) for k, t, v in HEADER))
print('* ' + ' '.join('%-12s' % c for c in COLUMNS))
print('$ ' + ' '.join('%-12s' % t for t in TYPES))
for name, kw, s, length, k0l, k1l, hk, vk, (aptype, a1, a2, a3, a4) in ELEMENTS:
    num = [IP + s, length, 100. + s % 20., 80. - s % 20., 0., 0., 0., 0., k0l, k1l, hk, vk]
    print(' ' + ' '.join(['"%s"' % name, '"%s"' % kw] + ['%.10g' % v for v in num] + ['"%s"' % aptype] +
                         ['%.10g' % v for v in (a1, a2, a3, a4)]))
