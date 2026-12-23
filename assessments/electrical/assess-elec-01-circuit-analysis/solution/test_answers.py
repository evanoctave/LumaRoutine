"""Check the quiz key of this assessment against the ngspice netlists."""
import re
import shutil
import subprocess
import unittest
from pathlib import Path

import yaml

HERE = Path(__file__).resolve().parent
LINE = re.compile(r"^(\w+)\s*=\s*([-+]?\d[\d.eE+-]*)", re.M)

# question id -> (netlist, variable)
MAP = {
    "q01": ("p1", "va"), "q02": ("p1", "vb"), "q03": ("p1", "pmw"),
    "q04": ("p2", "rth"), "q05": ("p2", "iload_ma"), "q06": ("p2", "pmax_mw"),
    "q07": ("p3", "vhi"), "q08": ("p3", "vlo"),
    "q09": ("p4", "t_rise_ms"), "q10": ("p4", "t_fall_ms"),
    "q11": ("p5", "fc"), "q12": ("p5", "gain_db"), "q13": ("p5", "phase_deg"),
    "q14": ("p6", "iled_ma"), "q15": ("p6", "vout"), "q16": ("p6", "bw_khz"),
    "q17": ("p7", "rb"),
}


def simulate(name):
    out = subprocess.run(["ngspice", "-b", str(HERE / f"{name}.cir")],
                         capture_output=True, text=True, timeout=60).stdout
    return {k: float(v) for k, v in LINE.findall(out)}


@unittest.skipUnless(shutil.which("ngspice"), "ngspice not installed")
class AnswerKey(unittest.TestCase):
    def test_every_question_matches_simulation(self):
        quiz = yaml.safe_load((HERE.parent / "quiz.yaml").read_text(encoding="utf-8"))
        self.assertEqual({q["id"] for q in quiz["questions"]}, set(MAP))
        runs = {}
        for q in quiz["questions"]:
            net, var = MAP[q["id"]]
            if net not in runs:
                runs[net] = simulate(net)
            with self.subTest(q["id"]):
                self.assertIn(var, runs[net])
                self.assertAlmostEqual(abs(runs[net][var]), abs(q["answer"]), delta=q["tolerance"])
                if q["id"] in ("q12", "q13"):
                    self.assertLess(runs[net][var], 0)


if __name__ == "__main__":
    unittest.main()
