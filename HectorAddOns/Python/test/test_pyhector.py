#!/usr/bin/env python3
"""Unit tests of the pybind11 Python bindings, including the parsing/propagation checks on the Twiss fixtures."""

import math
import os
import tempfile
import unittest

import pyhector as hector

try:  # transfer matrices are exchanged as numpy arrays
    import numpy
except ImportError:
    numpy = None
needs_numpy = unittest.skipIf(numpy is None, 'numpy is required to retrieve the transfer matrices')

# Twiss fixtures (see test/data): the directory is given by CMake, or found from the source tree
DATA = os.environ.get('HECTOR_TEST_DATA') or os.path.join(os.path.dirname(os.path.abspath(__file__)), '..', '..', '..', 'test', 'data')
SYNTHETIC = os.path.join(DATA, 'twiss_synthetic.tfs')
LHC = os.path.join(DATA, 'twiss_lhcb1_ip5.tfs')


def make_beamline():
    """IP marker, a gap, a quadrupole with a 2 cm half-width aperture, a gap, and a monitor."""
    ip = hector.buildElement('marker', 'IP')
    bl = hector.Beamline(30., ip)
    bl.add(ip)
    quad = hector.buildElement('hquadrupole', 'Q1', 10., 2., -0.01)
    quad.aperture = hector.buildAperture('rectangular', [0.02, 0.02])
    bl.add(quad)
    bl.add(hector.buildElement('monitor', 'BPM', 20.))
    return bl


def shoot(x, tx, energy=6500.):
    sv = hector.StateVector()
    sv.position = (x, 0.)
    sv.angles = (tx, 0.)
    sv.mass = 0.938272046
    sv.energy = energy
    return hector.Particle(sv, 0.)


class FactoriesTest(unittest.TestCase):
    def test_registries(self):
        for name in ('drift', 'marker', 'monitor', 'instrument', 'collimator', 'hquadrupole', 'vquadrupole',
                     'rdipole', 'sdipole', 'hkicker', 'vkicker'):
            self.assertIn(name, hector.elements())
        self.assertEqual(set(hector.apertures()),
                         {'circular', 'elliptic', 'rectangular', 'rect-elliptic', 'rect-circular', 'racetrack', 'polygon'})
        self.assertIn('gun', hector.generators())
        self.assertEqual(set(hector.beamlineBuilders()), {'hbl', 'twiss'})
        self.assertTrue(all(hector.elements().values()))  # all described

    def test_unknown_modules(self):
        with self.assertRaises(hector.Exception):
            hector.buildElement('nonexistent', 'X')
        with self.assertRaises(hector.Exception):
            hector.buildAperture('triangular', [0.1])
        with self.assertRaises(hector.Exception):
            hector.buildAperture('circular', [])  # wrong number of parameters
        with self.assertRaises(hector.Exception):
            hector.loadLibrary('libdoes_not_exist.so')

    def test_exception_attributes(self):
        try:
            hector.buildElement('nonexistent', 'X')
        except hector.Exception as e:
            self.assertEqual(e.type, hector.ExceptionType.fatal)
            self.assertIn('nonexistent', str(e))
        else:
            self.fail('no exception raised')


class ElementsTest(unittest.TestCase):
    def test_element_properties(self):
        elem = hector.buildElement('vquadrupole', 'Q', 3., 2., 0.01)
        self.assertEqual((elem.name, elem.s, elem.length), ('Q', 3., 2.))
        self.assertAlmostEqual(elem.magneticStrength, 0.01)
        self.assertEqual(elem.type, hector.ElementType.verticalQuadrupole)
        self.assertIsNone(elem.aperture)
        elem.name = 'Q2'
        self.assertEqual(elem.name, 'Q2')
        clone = elem.clone()
        self.assertEqual(clone.name, 'Q2')
        self.assertIsNot(clone, elem)

    @needs_numpy
    def test_drift_matrix(self):
        mat = hector.buildElement('drift', 'D', 0., 2.5).matrix(hector.LatticeContext(), 0.)
        self.assertEqual(mat.shape, (6, 6))
        self.assertAlmostEqual(mat[0, 1], 2.5, places=5)  # x - tx
        self.assertAlmostEqual(mat[2, 3], 2.5, places=5)  # y - ty
        self.assertAlmostEqual(float(mat.trace()), 6., places=5)

    @needs_numpy
    def test_quadrupole_matrix(self):
        k, length = 0.01, 2.5
        omega = length * math.sqrt(k)
        mat = hector.buildElement('hquadrupole', 'Q', 0., length, -k).matrix(hector.LatticeContext(), 0.)
        self.assertAlmostEqual(mat[0, 0], math.cos(omega), places=5)
        self.assertAlmostEqual(mat[0, 1], math.sin(omega) / math.sqrt(k), places=5)
        self.assertAlmostEqual(mat[2, 2], math.cosh(omega), places=5)
        with self.assertRaises(hector.Exception):  # wrong sign for the focusing plane
            hector.buildElement('hquadrupole', 'Q', 0., length, +k).matrix(hector.LatticeContext(), 0.)

    @needs_numpy
    def test_python_element(self):
        class Kick(hector.Element):
            def __init__(self, name, s, length):
                hector.Element.__init__(self, hector.ElementType.placeholder, name, s, length)

            def matrix(self, ctx, eloss, mp=-1., qp=0):
                return numpy.eye(6, dtype='float32') * 2.

            def clone(self):
                return Kick(self.name, self.s, self.length)

        kick = Kick('K', 1., 2.)
        self.assertEqual(kick.matrix(hector.LatticeContext(), 0.).trace(), 12.)
        bl = hector.Beamline(10.)
        bl.add(kick)
        self.assertEqual(len(bl), 1)

    def test_field_strength(self):
        quad = hector.buildElement('hquadrupole', 'Q', 0., 2., -0.01)
        ctx = hector.LatticeContext()
        self.assertAlmostEqual(quad.fieldStrength(ctx, 0.), -0.01, places=7)
        self.assertAlmostEqual(quad.fieldStrength(ctx, 0., -1., -1), 0.01, places=7)
        self.assertGreater(abs(quad.fieldStrength(ctx, 500.)), 0.01)


class AperturesTest(unittest.TestCase):
    def test_shapes(self):
        pos = hector.TwoVector(0.01, -0.02)
        circ = hector.buildAperture('circular', [0.05], pos)
        self.assertTrue(circ.contains((0.01, -0.02)))  # sequences are converted into 2-vectors
        self.assertFalse(circ.contains(hector.TwoVector(0.5, 0.)))
        self.assertAlmostEqual(circ.limits.x, 0.05, places=6)
        ell = hector.buildAperture('elliptic', [0.05, 0.02])
        self.assertTrue(ell.contains((0.049, 0.)))
        self.assertFalse(ell.contains((0.04, 0.02 * 0.7)))
        rect = hector.buildAperture('rect-circular', [0.05, 0.04, 0.03])
        self.assertTrue(rect.contains((0.02, 0.02)))
        self.assertFalse(rect.contains((0.035, 0.)))

    def test_element_aperture(self):
        elem = hector.buildElement('drift', 'D', 0., 1.)
        elem.aperture = hector.buildAperture('circular', [0.05])
        self.assertTrue(elem.aperture.contains((0., 0.)))
        elem.offset((0.01, 0.))
        self.assertAlmostEqual(elem.aperture.x, 0.01, places=6)


class VectorsTest(unittest.TestCase):
    def test_two_vector(self):
        v = hector.TwoVector(1., 2.)
        w = v + hector.TwoVector(0.5, 0.5)
        self.assertEqual((w.x, w.y), (1.5, 2.5))
        self.assertAlmostEqual((v * 2.).y, 4.)
        self.assertAlmostEqual(hector.TwoVector(3., 4.).norm, 5., places=5)
        v += hector.TwoVector(1., 1.)
        self.assertEqual((v.x, v.y), (2., 3.))
        with self.assertRaises(ValueError):
            hector.TwoVector([1., 2., 3.])

    def test_lorentz_vector(self):
        v = hector.LorentzVector(0., 0., 3., 5.)
        self.assertAlmostEqual(v.m, 4., places=5)
        self.assertEqual(v.pz, 3.)

    def test_state_vector(self):
        sv = hector.StateVector(hector.TwoVector(1.e-3, 2.e-3), hector.TwoVector(1.e-5, 2.e-5), 6500.)
        self.assertAlmostEqual(sv.x, 1.e-3, places=7)
        self.assertAlmostEqual(sv.Ty, 2.e-5, places=9)
        self.assertEqual(sv.energy, 6500.)
        self.assertAlmostEqual(sv.xi(6500.), 0.)


class BeamTest(unittest.TestCase):
    def test_reference(self):
        ref = hector.Reference(7000.)
        self.assertAlmostEqual(ref.xiFromEnergy(ref.energyFromXi(0.05)), 0.05)
        ref.validate()
        with self.assertRaises(hector.Exception):
            hector.Reference(0.5).validate()

    def test_distributions(self):
        values = hector.Gaussian(2., 0.5).sample(20000, 1)
        mean = sum(values) / len(values)
        self.assertAlmostEqual(mean, 2., delta=0.02)
        self.assertEqual(hector.Fixed(3.5).sample(3), [3.5, 3.5, 3.5])
        self.assertTrue(all(1. <= x <= 3. for x in hector.Uniform(1., 3.).sample(100)))
        with self.assertRaises(hector.Exception):
            hector.Uniform(2., 1.)

    def test_gun(self):
        ref = hector.Reference(7000.)
        params = hector.GunParameters(seed=42, x=hector.Gaussian(0., 1.e-3), xi=hector.Uniform(0.02, 0.1))
        guns = [hector.GunGenerator(ref, params), hector.GunGenerator(ref, params)]
        for _ in range(20):
            p1, p2 = [gun.shoot() for gun in guns]
            self.assertEqual(p1.firstStateVector.energy, p2.firstStateVector.energy)
            xi = 1. - p1.firstStateVector.energy / ref.energy
            self.assertTrue(0.02 - 1.e-6 <= xi <= 0.1 + 1.e-6)
        with self.assertRaises(hector.Exception):
            hector.Gaussian(0., -1.)  # invalid distributions cannot be built

    def test_gun_parameters(self):
        params = hector.GunParameters()
        self.assertEqual(params.seed, 1)
        params.x = hector.Gaussian(0., 1.e-5)
        self.assertEqual(params.x.sigma, 1.e-5)
        self.assertIsNone(params.energy)
        params.energy = hector.Fixed(6000.)
        gun = hector.GunGenerator(hector.Reference(6500.), params)
        self.assertAlmostEqual(gun.shoot().firstStateVector.energy, 6000.)
        # the configuration can be changed afterwards
        params.energy = None
        params.xi = hector.Grid(0., 0.1, 3)
        gun.parameters = params
        self.assertAlmostEqual(gun.parameters.xi.num_points, 3)

    def test_gun_scan(self):
        ref = hector.Reference(6500.)
        gun = hector.GunGenerator(ref, hector.GunParameters(xi=hector.Grid(0., 0.1, 5)))
        xis = [1. - gun.shoot().firstStateVector.energy / ref.energy for _ in range(5)]
        for i, xi in enumerate(xis):
            self.assertAlmostEqual(xi, 0.025 * i, places=9)

    def test_gaussian_gun(self):
        gun = hector.GunGenerator(hector.Reference(6500.),
                                  hector.GunParameters(seed=7, x=hector.Gaussian(0., 0.), tx=hector.Gaussian(1.e-4, 0.)))
        part = gun.shoot()
        self.assertAlmostEqual(part.firstStateVector.Tx, 1.e-4, places=8)
        self.assertEqual(part.charge, 1)

    def test_generator_factory(self):
        gen = hector.buildGenerator('gun', hector.Reference(7000.))
        self.assertIsInstance(gen, hector.GunGenerator)
        gen.parameters = hector.GunParameters(xi=hector.Uniform(0.02, 0.1))
        evt = gen.generate()
        self.assertEqual(len(evt), 1)


class PropagationTest(unittest.TestCase):
    def test_sequencing(self):
        raw = make_beamline()
        seq = hector.Beamline.sequencedBeamline(raw)
        self.assertEqual(len(raw), 3)
        self.assertGreater(len(seq), len(raw))
        self.assertEqual(raw.get('Q1').name, 'Q1')
        self.assertEqual([e.name for e in raw.find('^Q')], ['Q1'])

    def test_propagation(self):
        seq = hector.Beamline.sequencedBeamline(make_beamline())
        prop = hector.Propagator(seq)
        part = shoot(1.e-4, 1.e-5)
        prop.propagate(part, 20.)
        k, omega = 0.01, 2. * math.sqrt(0.01)
        x1, tx1 = 1.e-4 + 10. * 1.e-5, 1.e-5
        expected = x1 * math.cos(omega) + tx1 * math.sin(omega) / math.sqrt(k)
        self.assertAlmostEqual(part.stateVectorAt(12.).x, expected, places=6)
        self.assertGreater(len(part.positions), 2)  # a dictionary {s: state vector}

    def test_stopped_particle(self):
        seq = hector.Beamline.sequencedBeamline(make_beamline())
        prop = hector.Propagator(seq)
        lost = shoot(0.05, 0.)
        threshold = hector.loggingThreshold()
        hector.setLoggingThreshold(hector.ExceptionType.fatal)
        try:
            with self.assertRaises(hector.ParticleStoppedException) as ctx:
                prop.propagate(lost, 20.)
        finally:
            hector.setLoggingThreshold(threshold)
        self.assertEqual(ctx.exception.stoppingElement.name, 'Q1')
        self.assertIsInstance(ctx.exception, hector.Exception)  # a specialisation of the generic exception
        # no aperture acceptance: the particle goes through
        through = shoot(0.05, 0.)
        hector.Propagator(seq, False).propagate(through, 20.)
        self.assertNotEqual(through.stateVectorAt(20.).x, 0.)

    def test_particles_list_is_modified_in_place(self):
        seq = hector.Beamline.sequencedBeamline(make_beamline())
        parts = hector.Particles()
        parts.append(shoot(1.e-4, 1.e-5))
        before = len(parts[0].positions)
        hector.Propagator(seq).propagate(parts, 20.)
        self.assertGreater(len(parts[0].positions), before)

    @needs_numpy
    def test_beamline_matrix(self):
        seq = hector.Beamline.sequencedBeamline(make_beamline())
        mat = seq.matrix(0.)
        self.assertEqual(mat.shape, (6, 6))


class IOTest(unittest.TestCase):
    def test_hbl_round_trip(self):
        bl = make_beamline()
        bl.reference = hector.Reference(7000.)
        model = hector.TransportModel()
        model.kickers = True
        bl.model = model
        with tempfile.TemporaryDirectory() as tmp:
            path = os.path.join(tmp, 'test.hbl')
            hector.HBLparser.write(bl, path)
            read = hector.HBLparser(path).beamline
            self.assertEqual(len(read), 3)
            self.assertEqual(read.reference.energy, 7000.)
            self.assertTrue(read.model.kickers)
            self.assertIsNotNone(read.get('Q1').aperture)
            built = hector.buildBeamline('hbl', path)  # through the beamline builders
            self.assertEqual(len(built), 3)
        with self.assertRaises(hector.Exception):
            hector.HBLparser('/nonexistent.hbl')

@unittest.skipUnless(os.path.isfile(SYNTHETIC) and os.path.isfile(LHC), 'Twiss fixtures not found (HECTOR_TEST_DATA)')
class TwissFixturesTest(unittest.TestCase):
    def setUp(self):
        self.threshold = hector.loggingThreshold()
        hector.setLoggingThreshold(hector.ExceptionType.fatal)

    def tearDown(self):
        hector.setLoggingThreshold(self.threshold)

    def test_synthetic_parsing(self):
        parser = hector.Twissparser(SYNTHETIC, 'IP5')
        self.assertEqual(parser.context.reference.energy, 6500.)
        names = [e.name for e in parser.rawBeamline.elements]
        self.assertEqual(names, ['IP5', 'MQ.A.R5', 'MQ.B.R5', 'MB.A.R5', 'MCBH.R5', 'BPM.R5', 'MQ.C.R5', 'MQ.D.R5'])
        quad = parser.beamline.get('MQ.A.R5')
        self.assertEqual(quad.type, hector.ElementType.horizontalQuadrupole)
        self.assertAlmostEqual(quad.s, 10.)
        self.assertAlmostEqual(quad.magneticStrength, -0.01, places=6)
        self.assertEqual(quad.aperture.type, hector.ApertureType.rectangular)
        self.assertAlmostEqual(quad.aperture.limits.x, 0.04, places=6)
        self.assertGreater(len(parser.beamline), len(parser.rawBeamline))  # drifts have been added
        for name in ('MB.A.R5', 'MQ.D.R5'):
            self.assertIsNotNone(parser.beamline.get(name).aperture)

    def test_parsing_failures(self):
        with self.assertRaises(hector.Exception):
            hector.Twissparser('/nonexistent/twiss.tfs', 'IP5')
        with self.assertRaises(hector.Exception):
            hector.Twissparser(SYNTHETIC, 'IP9')

    def test_synthetic_propagation(self):
        prop = hector.Propagator(hector.Twissparser(SYNTHETIC, 'IP5').beamline)
        sv = hector.StateVector()
        sv.position, sv.angles, sv.mass, sv.energy = (1.e-4, 2.e-4), (5.e-6, -3.e-6), 0.938272046, 6500.
        part = hector.Particle(sv, 0.)
        prop.propagate(part, 112.)
        k, omega = 0.01, 0.2  # first quadrupole: l=2 m, k=0.01 m^-2, after a 10 m drift
        x0, tx0, y0, ty0 = 1.e-4 + 10. * 5.e-6, 5.e-6, 2.e-4 - 10. * 3.e-6, -3.e-6
        at_exit = part.stateVectorAt(12.)
        self.assertAlmostEqual(at_exit.x, x0 * math.cos(omega) + tx0 * math.sin(omega) / math.sqrt(k), delta=1.e-9)
        self.assertAlmostEqual(at_exit.y, y0 * math.cosh(omega) + ty0 * math.sinh(omega) / math.sqrt(k), delta=1.e-9)
        self.assertAlmostEqual(part.stateVectorAt(112.).x, 1.3391e-3, delta=1.e-6)  # regression
        self.assertAlmostEqual(part.stateVectorAt(112.).Tx, 2.5983e-5, delta=1.e-8)

    def test_synthetic_apertures(self):
        bl = hector.Twissparser(SYNTHETIC, 'IP5').beamline
        with self.assertRaises(hector.ParticleStoppedException) as ctx:
            hector.Propagator(bl).propagate(shoot(0.05, 0.), 112.)
        self.assertEqual(ctx.exception.stoppingElement.name, 'MQ.A.R5')
        hector.Propagator(bl).propagate(shoot(0.035, 0.), 112.)  # fits everywhere
        hector.Propagator(bl, False).propagate(shoot(0.05, 0.), 112.)  # apertures ignored

    def test_hbl_round_trip(self):
        parser = hector.Twissparser(SYNTHETIC, 'IP5')
        with tempfile.TemporaryDirectory() as tmp:
            path = os.path.join(tmp, 'synthetic.hbl')
            hector.HBLparser.write(parser.beamline, path)
            read = hector.HBLparser(path).beamline
        self.assertEqual(len(read), len(parser.beamline))
        for elem in parser.beamline.elements:
            other = read.get(elem.name)
            self.assertEqual(other.type, elem.type, elem.name)
            self.assertAlmostEqual(other.s, elem.s, places=4)
            self.assertAlmostEqual(other.magneticStrength, elem.magneticStrength, places=6)
            self.assertEqual(other.aperture is None, elem.aperture is None, elem.name)

    def test_lhc_fixture(self):
        parser = hector.Twissparser(LHC, 'IP5', 250.)
        self.assertAlmostEqual(parser.context.reference.energy, 6800., places=2)
        self.assertEqual(len(parser.rawBeamline), 17)
        self.assertEqual(len(parser.beamline), 33)
        self.assertEqual(parser.rawBeamline.elements[0].name, 'ip5')
        triplet = parser.beamline.get('mqxa.1r5/b1')
        self.assertEqual(triplet.type, hector.ElementType.verticalQuadrupole)
        self.assertAlmostEqual(triplet.s, 22.965, places=2)
        self.assertEqual(str(parser.header['timestamp']), '2026-11-04 11:22:12')
        self.assertIn('production_date', parser.header)
        part = shoot(0., 191.5e-6, 6800.)
        hector.Propagator(parser.beamline).propagate(part, 250.)
        for s, x, tx in ((100., -0.027247, -0.0011634), (200., -0.093665, 6.4396e-4), (250., -0.075921, -2.4663e-5)):
            sv = part.stateVectorAt(s)
            self.assertAlmostEqual(sv.x, x, delta=1.e-3 * abs(x))
            self.assertAlmostEqual(sv.Tx, tx, delta=1.e-3 * abs(tx))
            self.assertEqual(sv.y, 0.)
        built = hector.buildBeamline('twiss', LHC, 'IP5')  # whole file, from IP5 onwards
        self.assertGreaterEqual(len(built), len(parser.beamline))


if __name__ == '__main__':
    unittest.main()
