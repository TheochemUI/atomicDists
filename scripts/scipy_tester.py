"""Compare the output of atmdist with distances from SciPy.

    python scripts/scipy_tester.py build/CppCore/atmdist [--arrow]

SciPy does not know about periodic boundaries. The reference is the smallest of
its distances to all images that can be the nearest one. With --arrow, the Arrow
files are read back too.
"""

import itertools
import json
import subprocess
import sys
import tempfile
import unittest
from pathlib import Path

import numpy as np
from scipy.spatial.distance import cdist, pdist, squareform

CELLS = {
    "cubic": 8 * np.eye(3),
    "orthorhombic": np.diag([6.0, 9.0, 14.0]),
    "hexagonal": np.array([[8, 0, 0], [-4, 48**0.5, 0], [0, 0, 12]]),
    "triclinic": np.array([[9, 0, 0], [3.5, 7, 0], [-2.5, 4, 8]]),
    "strongly sheared": np.array([[10.0, 0, 0], [9, 3, 0], [8, -4, 5]]),
    "rotated": np.array([[0, 0, 7.0], [9, 0, 0], [0, 11, 0]]),
}
PERIODIC = list(itertools.product([True, False], repeat=3))
CUBE = {"con_spec_version": 2, "lattice_vectors": CELLS["cubic"].tolist()}
NORMS = {"euclidean": 2, "manhattan": 1, "3": 3, "1.5": 1.5}


def con_frame(xyz, metadata, lengths=(1, 1, 1), angles=(90, 90, 90), ids=None):
    """A frame of a con file, with one Cu atom followed by H atoms."""
    ids = range(len(xyz)) if ids is None else ids
    lines = [
        "",
        json.dumps(metadata) if metadata else "",
        " ".join(map(repr, map(float, lengths))),
        " ".join(map(repr, map(float, angles))),
        "",
        "",
        "2",
        f"1 {len(xyz) - 1}",
        "63.546 1.008",
    ]
    atoms = [
        f"{x!r} {y!r} {z!r} 0 {id}" for (x, y, z), id in zip(xyz.tolist(), ids)
    ]
    lines += ["Cu", "Coordinates of Component 1", atoms[0]]
    lines += ["H", "Coordinates of Component 2", *atoms[1:]]
    return "\n".join(lines) + "\n"


def lattice_shifts(cell, periodic, largest):
    """The lattice vectors that can lead to the nearest image of a difference.

    The image with fractional coordinates between -1/2 and 1/2 is no longer than
    R, half the sum of the lengths of the periodic vectors, in the space that
    they span. The nearest image is not longer than that one, so its fractional
    coordinate i is at most R |d_i|, where d_i is the dual vector of lattice
    vector i. That of the difference itself is at most |d_i| times its length.
    """
    vectors = cell[list(periodic)]
    if len(vectors) == 0:
        return np.zeros((1, 3))
    dual = np.linalg.norm(np.linalg.pinv(vectors), axis=0)
    radius = np.linalg.norm(vectors, axis=1).sum() / 2
    counts = np.floor((radius + largest) * dual).astype(int)
    steps = itertools.product(*(range(-n, n + 1) for n in counts))
    return np.array(list(steps)) @ vectors


def nearest(xyz, shifts, p):
    """The distance from each point in xyz to the nearest image of each point."""
    images = (xyz + shifts[:, np.newaxis]).reshape(-1, 3)
    distances = cdist(xyz, images, "minkowski", p=p)
    return distances.reshape(len(xyz), len(shifts), len(xyz)).min(axis=1)


class AtmdistTest(unittest.TestCase):
    program = None
    arrow = False

    def setUp(self):
        self.random = np.random.default_rng(1)
        directory = tempfile.TemporaryDirectory()
        self.addCleanup(directory.cleanup)
        self.directory = Path(directory.name)

    def run_program(self, text, *options):
        path = self.directory / "in.con"
        path.write_text(text)
        return subprocess.run(
            [self.program, *options, path], capture_output=True, text=True
        )

    def matrix(self, text, *options):
        run = self.run_program(text, *options)
        self.assertEqual(run.returncode, 0, run.stderr)
        return np.loadtxt(run.stdout.splitlines(), ndmin=2)

    def assert_error(self, message, text, *options):
        run = self.run_program(text, *options)
        self.assertEqual(run.returncode, 1)
        self.assertEqual(run.stdout, "")
        self.assertIn(message, run.stderr)

    def compare(self, cell, periodic, norm, frames):
        """Check both kinds of matrix for frames, an array (frame, atom, xyz)."""
        metadata = {
            "con_spec_version": 2,
            "lattice_vectors": cell.tolist(),
            "pbc": periodic,
        }
        text = "".join(con_frame(xyz, metadata) for xyz in frames)
        p = NORMS[norm]
        size = np.linalg.norm(np.ptp(frames, axis=(0, 1)))
        shifts = lattice_shifts(cell, periodic, size)
        # A component of a difference between images is the sum of two
        # coordinates and three products. Each of these at most 8 operations
        # adds a relative error of eps / 2 at most, in atmdist and here, and the
        # norm adds up at most as many of these errors as there are coordinates.
        largest = np.abs(frames).max() + np.abs(shifts).max()
        tolerance = 8 * np.finfo(float).eps * frames[0].size * largest

        np.testing.assert_allclose(
            self.matrix(text, "--atoms=2", f"--norm={norm}"),
            nearest(frames[1], shifts, p),
            rtol=0,
            atol=tolerance,
        )
        each_atom = [
            nearest(frames[:, atom], shifts, p) for atom in range(frames.shape[1])
        ]
        np.testing.assert_allclose(
            self.matrix(text, f"--norm={norm}"),
            np.linalg.norm(each_atom, ord=p, axis=0),
            rtol=0,
            atol=tolerance,
        )

    def test_nearest_images(self):
        for (name, cell), periodic in itertools.product(CELLS.items(), PERIODIC):
            with self.subTest(cell=name, periodic=periodic):
                frames = self.random.uniform(-12, 12, (3, 5, 3))
                self.compare(cell, periodic, "euclidean", frames)

    def test_norms(self):
        for name, norm in itertools.product(
            ["cubic", "orthorhombic", "rotated"], NORMS
        ):
            with self.subTest(cell=name, norm=norm):
                frames = self.random.uniform(-12, 12, (3, 5, 3))
                self.compare(CELLS[name], (True, True, False), norm, frames)

    def test_norms_need_vectors_along_the_axes(self):
        metadata = CUBE | {"lattice_vectors": CELLS["hexagonal"].tolist()}
        text = con_frame(np.zeros((2, 3)), metadata)
        self.assert_error("Euclidean", text, "--norm=manhattan")
        self.assert_error("Euclidean", text, "--norm=3")
        self.matrix(text, "--norm=2")
        self.matrix(text, "--norm=manhattan", "--open")

    def test_open(self):
        xyz = self.random.uniform(-12, 12, (6, 3))
        text = con_frame(xyz, CUBE)
        for norm, p in NORMS.items():
            np.testing.assert_allclose(
                self.matrix(text, "--atoms", "--open", f"--norm={norm}"),
                squareform(pdist(xyz, "minkowski", p=p)),
                rtol=1e-14,
            )

    def test_cell_from_lengths_and_angles(self):
        xyz = np.array([[0.5, 0, 0], [-3.5, 6.5, 0.5], [7.5, 0, 11]])
        cell = CELLS["hexagonal"]
        expected = nearest(xyz, lattice_shifts(cell, [True] * 3, 20), 2)
        self.assertAlmostEqual(expected[0, 2], 2**0.5, 14)
        for metadata in [None, {"con_spec_version": 2}]:
            text = con_frame(xyz, metadata, (8, 8, 12), (90, 90, 120))
            np.testing.assert_allclose(
                self.matrix(text, "--atoms"), expected, rtol=1e-14
            )

    def test_right_angles_allow_every_norm(self):
        xyz = np.array([[0.5, 0.5, 1], [7.5, 8.5, 2]])
        text = con_frame(xyz, None, (8, 9, 12), (90, 90, 90))
        self.assertEqual(self.matrix(text, "--atoms", "--norm=manhattan")[0, 1], 3)

    def test_atoms_are_matched_by_id(self):
        xyz = self.random.uniform(0, 8, (4, 3))
        text = con_frame(xyz, CUBE, ids=[5, 2, 9, 4])
        text += con_frame(xyz[[0, 3, 1, 2]], CUBE, ids=[5, 4, 2, 9])
        np.testing.assert_array_equal(self.matrix(text), np.zeros((2, 2)))
        text += con_frame(xyz, CUBE, ids=[5, 2, 9, 3])
        self.assert_error("atmdist: ", text)
        self.assert_error("atmdist: ", con_frame(xyz, CUBE, ids=[5, 2, 2, 4]))

    def test_frames_with_different_cells(self):
        xyz = np.zeros((2, 3))
        for change in [
            {"lattice_vectors": CELLS["orthorhombic"].tolist()},
            {"pbc": [True, True, False]},
        ]:
            text = con_frame(xyz, CUBE) + con_frame(xyz, CUBE | change)
            self.assert_error("frame 2 has another cell or unit", text)
            self.matrix(text, "--open")
        units = {"con_spec_version": 3, "units": {"length": "bohr", "energy": "eV"}}
        text = con_frame(xyz, CUBE) + con_frame(xyz, CUBE | units)
        self.assert_error("frame 2 has another cell or unit", text, "--open")

    def test_description(self):
        units = {"con_spec_version": 3, "units": {"length": "bohr", "energy": "eV"}}
        text = con_frame(np.zeros((2, 3)), CUBE)
        first = self.run_program(text).stdout.splitlines()[0]
        self.assertEqual(
            first, "# distances between the frames, norm: euclidean, unit: angstrom"
        )
        text = con_frame(np.zeros((2, 3)), CUBE | units)
        first = self.run_program(text, "--atoms", "--norm=3").stdout.splitlines()[0]
        self.assertEqual(
            first, "# distances between the atoms of frame 1, norm: 3, unit: bohr"
        )

    def test_invalid_input(self):
        text = con_frame(np.zeros((2, 3)), CUBE)
        for option in ["--atoms=0", "--atoms=-1", "--atoms=1x", "--atoms="]:
            self.assert_error("not the number of a frame", text, option)
        self.assert_error("no frame 2, the last one is 1", text, "--atoms=2")
        self.assert_error("no frame 1, the last one is 0", "", "--atoms")
        for option in ["--norm=max", "--norm=2x", "--norm=", "--norm=nan"]:
            self.assert_error("not a norm", text, option)
        self.assert_error("p must be", text, "--norm=0")
        for option in ["--norm", "--open=1", "--atom"]:
            self.assert_error("not an option", text, option)
        self.assert_error("more than one file", text, "other.con")
        self.assert_error("no frames", "")
        self.assert_error("atmdist: ", "not a con file\n")

    def test_help(self):
        run = subprocess.run([self.program, "--help"], capture_output=True, text=True)
        self.assertEqual(run.returncode, 0)
        self.assertIn("--norm=NORM", run.stdout)
        self.assertEqual("--arrow=OUT" in run.stdout, self.arrow)

    def test_arrow(self):
        text = con_frame(self.random.uniform(0, 8, (4, 3)), CUBE)
        path = self.directory / "out.arrow"
        options = ["--atoms", "--norm=3", f"--arrow={path}"]
        if not self.arrow:
            self.assert_error("not an option", text, *options)
            return
        from pyarrow import feather

        self.assertEqual(self.run_program(text, *options).stdout, "")
        table = feather.read_table(str(path))
        self.assertEqual(table.column_names, ["1", "2", "3", "4"])
        self.assertEqual(
            table.schema.metadata,
            {b"between": b"atoms of frame 1", b"norm": b"3", b"unit": b"angstrom"},
        )
        np.testing.assert_array_equal(
            np.column_stack([column.to_numpy() for column in table.columns]),
            self.matrix(text, *options[:2]),
        )
        self.assert_error("missing", text, f"--arrow={path.parent}/missing/out.arrow")


if __name__ == "__main__":
    AtmdistTest.program = sys.argv.pop(1)
    AtmdistTest.arrow = "--arrow" in sys.argv
    if AtmdistTest.arrow:
        sys.argv.remove("--arrow")
    unittest.main()
