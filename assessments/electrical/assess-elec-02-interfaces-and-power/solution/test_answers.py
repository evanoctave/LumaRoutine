"""Check the quiz key of this assessment against ngspice netlists and plain arithmetic."""
import math
import re
import shutil
import subprocess
import unittest
from pathlib import Path

import yaml

HERE = Path(__file__).resolve().parent
LINE = re.compile(r"^(\w+)\s*=\s*([-+]?\d[\d.eE+-]*)", re.M)

FCLK, BAUD = 16e6, 115200
P_LDO = (5.0 - 3.3) * 0.25 + 5.0 * 0.001


def baud_error(n):
    return (FCLK / (16 * n) - BAUD) / BAUD * 100


ARITHMETIC = {
    "q01": (3.3 - 0.4) / 3e-3,
    "q02": 300e-9 / (math.log(7 / 3) * 150e-12),
    "q04": baud_error(round(FCLK / (16 * BAUD))),
    "q05": baud_error(round(FCLK / BAUD) / 16),
    "q06": 64 * 10 / BAUD * 1000,
    "q10": P_LDO,
    "q11": 60 + P_LDO * 100,
    "q12": ((125 - 60) / 100 - 0.005) / 1.7 * 1000,
    "q13": 3.3 * 0.25 / 0.9 / 12 * 1000,
    "q16": 0.2 * 50e-6 / (0.1 - 0.2 * 0.1) * 1e6,
}
SIMULATED = {
    "q03": ("e1", "tr_ns"), "q07": ("e3", "vhigh"), "q08": ("e3", "tr_a_ns"),
    "q09": ("e3", "tr_b_us"), "q14": ("e5", "avg_ma"), "q15": ("e5", "days"),
    "q17": ("e7", "e_uj"), "q18": ("e7", "t_ms"),
}


def simulate(name):
    out = subprocess.run(["ngspice", "-b", str(HERE / f"{name}.cir")],
                         capture_output=True, text=True, timeout=120).stdout
    return {k: float(v) for k, v in LINE.findall(out)}


def key():
    quiz = yaml.safe_load((HERE.parent / "quiz.yaml").read_text(encoding="utf-8"))
    return {q["id"]: q for q in quiz["questions"]}


class Arithmetic(unittest.TestCase):
    def test_every_question_is_covered(self):
        self.assertEqual(set(key()), set(ARITHMETIC) | set(SIMULATED))

    def test_arithmetic_answers(self):
        for qid, value in ARITHMETIC.items():
            with self.subTest(qid):
                self.assertAlmostEqual(value, key()[qid]["answer"], delta=key()[qid]["tolerance"])


@unittest.skipUnless(shutil.which("ngspice"), "ngspice not installed")
class Simulation(unittest.TestCase):
    def test_simulated_answers(self):
        runs = {}
        for qid, (net, var) in SIMULATED.items():
            runs.setdefault(net, simulate(net))
            with self.subTest(qid):
                self.assertIn(var, runs[net])
                self.assertAlmostEqual(runs[net][var], key()[qid]["answer"], delta=key()[qid]["tolerance"])

    def test_limits_that_support_the_worked_solution(self):
        e1, e6 = simulate("e1"), simulate("e6")
        self.assertAlmostEqual(e1["tr_rmax_ns"], 300, delta=3)
        self.assertAlmostEqual(abs(e1["isink_ma"]), 3.0, delta=0.01)
        self.assertAlmostEqual(e6["droop_mv"], 100, delta=1)


if __name__ == "__main__":
    unittest.main()
