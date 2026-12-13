# Copyright (c) 2026 Lewis James Seals Jr. (ljrseals-dev)
# SPDX-License-Identifier: MIT
from __future__ import annotations
import unittest
from ltx2_inference import MODEL_ID, STAGE2_LORA, build_parser, validate_args

class LTX2ContractTests(unittest.TestCase):
    def test_upstream_model_and_stage_two_adapter_are_explicit(self):
        self.assertEqual(MODEL_ID, "Lightricks/LTX-2")
        self.assertEqual(STAGE2_LORA, "ltx-2-19b-distilled-lora-384.safetensors")

    def test_two_stage_output_dimensions_are_bounded(self):
        args = build_parser().parse_args(["--prompt", "test"])
        validate_args(args)
        self.assertEqual(args.width * 2, 1536)
        self.assertEqual(args.height * 2, 1024)
        args.width = 2048
        with self.assertRaises(ValueError):
            validate_args(args)
        args.width = 768
        args.frames = 120
        with self.assertRaises(ValueError):
            validate_args(args)

    def test_invalid_dimensions_rejected(self):
        args = build_parser().parse_args(["--prompt", "test", "--width", "777"])
        with self.assertRaises(ValueError):
            validate_args(args)

if __name__ == "__main__":
    unittest.main()
