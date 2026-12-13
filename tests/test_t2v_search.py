# Copyright (c) 2026 Lewis James Seals Jr. (ljrseals-dev)
# SPDX-License-Identifier: MIT
from __future__ import annotations
import json
import tempfile
import unittest
from pathlib import Path
from brute_genius_client import count_combinations, enumerate_candidates, load_space
from orchestrator import canonical_id, estimate_cost_usd, load_completed

ROOT = Path(__file__).resolve().parents[1]

class SearchContractTests(unittest.TestCase):
    def test_search_space_shape_and_cardinality(self):
        space = load_space(ROOT / "search_space.json")
        self.assertEqual(set(space), {
            "guidance_scale", "num_inference_steps", "negative_prompt_mode", "seed", "post_sr"
        })
        self.assertEqual(count_combinations(space), 48)
        self.assertEqual(len(list(enumerate_candidates(space))), 48)

    def test_enumerator_is_unique(self):
        values = list(enumerate_candidates({"a": [1, 2], "b": ["x", "y", "z"]}))
        self.assertEqual(len(values), 6)
        self.assertEqual(len({json.dumps(v, sort_keys=True) for v in values}), 6)

    def test_cost_estimate(self):
        self.assertAlmostEqual(estimate_cost_usd(48, 900, 2), 24)
        with self.assertRaises(ValueError):
            estimate_cost_usd(1, 0, 2)

    def test_candidate_id_stability(self):
        self.assertEqual(canonical_id("p", {"seed": 1}), canonical_id("p", {"seed": 1}))
        self.assertNotEqual(canonical_id("p", {"seed": 1}), canonical_id("p", {"seed": 2}))

    def test_corrupt_resume_checkpoint_fails_closed(self):
        with tempfile.TemporaryDirectory() as directory:
            path = Path(directory) / "results.jsonl"
            path.write_text("{bad\n", encoding="utf-8")
            with self.assertRaises(RuntimeError):
                load_completed(path)

if __name__ == "__main__":
    unittest.main()
