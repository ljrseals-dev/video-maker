#!/usr/bin/env python3
"""Fail-closed four-gate verifier for video-maker PR #17's V2 raymarch adapter."""
from __future__ import annotations

import argparse
import json
import os
from pathlib import Path
import re
import shlex
import shutil
import subprocess
import sys
from datetime import datetime, timezone

TARGET_SHA = "b685192dc088d8034618d0840402502a1de8cd1d"
BACKEND_SHA = "861dcb598c269ecf04f2c4a692c5636351abd781"
FORBIDDEN_PATH_PARTS = ("engine-cinema", "engine_cinema", "/cinema/")


class Runner:
    def __init__(self, output: Path):
        self.output = output
        self.logs = output / "logs"
        self.logs.mkdir(parents=True, exist_ok=True)
        self.evidence: list[dict] = []

    def command(self, gate: str, name: str, argv: list[str], cwd: Path,
                env: dict[str, str] | None = None) -> bool:
        log = self.logs / f"{gate}-{name}.log"
        with log.open("w", encoding="utf-8") as stream:
            stream.write("$ " + shlex.join(argv) + "\n")
            stream.write(f"# cwd: {cwd}\n\n")
            stream.flush()
            try:
                result = subprocess.run(
                    argv, cwd=cwd, env=env, text=True,
                    stdout=stream, stderr=subprocess.STDOUT, check=False)
                code = result.returncode
            except OSError as exc:
                stream.write(f"\nEXECUTION ERROR: {exc}\n")
                code = 127
        self.evidence.append({
            "gate": gate, "command": name, "argv": argv,
            "cwd": str(cwd), "exit_code": code, "log": str(log)
        })
        return code == 0

    @staticmethod
    def git(root: Path, *args: str) -> str:
        result = subprocess.run(
            ["git", *args], cwd=root, text=True,
            stdout=subprocess.PIPE, stderr=subprocess.PIPE, check=False)
        if result.returncode:
            raise RuntimeError(
                f"git {' '.join(args)} failed: {result.stderr.strip()}")
        return result.stdout.strip()

    @staticmethod
    def git_ok(root: Path, *args: str) -> bool:
        return subprocess.run(
            ["git", *args], cwd=root,
            stdout=subprocess.DEVNULL, stderr=subprocess.DEVNULL,
            check=False).returncode == 0


def parse_args() -> argparse.Namespace:
    root = Path(__file__).resolve().parents[2]
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--source-root", type=Path, default=root)
    parser.add_argument("--backend-source", type=Path, required=True)
    parser.add_argument("--backend-commit", default=BACKEND_SHA)
    parser.add_argument("--target-commit", default=TARGET_SHA)
    parser.add_argument("--base-ref", default="origin/main")
    parser.add_argument("--output-dir", type=Path,
                        default=root / "build-volumetric-lighting-verification")
    return parser.parse_args()


def main() -> int:
    args = parse_args()
    root = args.source_root.resolve()
    backend = args.backend_source.resolve()
    output = args.output_dir.resolve()
    runner = Runner(output)
    gates: dict[str, dict] = {
        "consumer": {"status": "NOT_RUN", "details": []},
        "pixel_equivalence": {"status": "NOT_RUN", "details": []},
        "sample_link": {"status": "NOT_RUN", "details": []},
        "sanitizers": {"status": "NOT_RUN", "details": []},
    }
    blockers: list[str] = []
    failures: list[str] = []

    def detail(gate: str, message: str) -> None:
        gates[gate]["details"].append(message)

    try:
        if not (root / "CMakeLists.txt").is_file():
            raise RuntimeError(f"not a video-maker source root: {root}")
        cmake_source = root / "verification/volumetric-lighting"
        if not (backend / "src/renderer3d.cpp").is_file():
            raise RuntimeError(f"missing backend source: {backend}/src/renderer3d.cpp")

        # Check only this branch's delta. Unrelated existing main files do not
        # become scope violations merely because they exist in the repository.
        changed = Runner.git(root, "diff", "--name-only",
                             f"{args.base_ref}...HEAD").splitlines()
        forbidden = [
            path for path in changed
            if any(part in path.lower() for part in FORBIDDEN_PATH_PARTS)
        ]
        if forbidden:
            raise RuntimeError(
                "scope guard rejected changed paths: " + ", ".join(forbidden))
        detail("consumer", "scope guard: no engine-cinema/cinema paths in PR delta")

        Runner.git(root, "cat-file", "-e", f"{args.target_commit}^{{commit}}")
        if not Runner.git_ok(root, "merge-base", "--is-ancestor",
                             args.target_commit, "HEAD"):
            raise RuntimeError("PR #17 target SHA is not an ancestor of tested HEAD")
        detail("consumer", f"PR #17 target ancestry verified: {args.target_commit}")

        backend_head = Runner.git(backend, "rev-parse", "HEAD")
        if backend_head != args.backend_commit:
            raise RuntimeError(
                f"backend pin mismatch: expected {args.backend_commit}, got {backend_head}")

        # Build against the exact historical PR #17 tree, not a later main
        # checkout. The harness itself remains in the current verification branch.
        target_checkout = output / "target-video-maker"
        if target_checkout.exists():
            shutil.rmtree(target_checkout)
            Runner.git(root, "worktree", "prune")
        if not runner.command(
                "consumer", "checkout_exact_pr17",
                ["git", "worktree", "add", "--detach",
                 str(target_checkout), args.target_commit], root):
            raise RuntimeError("could not create detached worktree at PR #17 SHA")
        if Runner.git(target_checkout, "rev-parse", "HEAD") != args.target_commit:
            raise RuntimeError("detached consumer checkout does not match PR #17 SHA")
        detail("consumer", f"consumer source checked out at exact PR #17 SHA: {args.target_commit}")

        backend_source = (backend / "src/renderer3d.cpp").read_text(
            encoding="utf-8", errors="replace")
        volumetric_source_path = backend / "src/volumetric.cpp"
        volumetric_header_path = backend / "include/parallaxforge/volumetric.hpp"
        volumetric_source = (
            volumetric_source_path.read_text(encoding="utf-8", errors="replace")
            if volumetric_source_path.is_file() else "")
        volumetric_header = (
            volumetric_header_path.read_text(encoding="utf-8", errors="replace")
            if volumetric_header_path.is_file() else "")
        normalized = re.sub(r"\s+", "", backend_source)
        has_raymarch_loop = "for(inti=0;i<420&&t<340;++i)" in normalized
        has_sample_count = bool(re.search(
            r"\b(view_steps|shadow_steps|sample_count|max_samples|raymarch_steps)\b",
            volumetric_source + "\n" + volumetric_header))
        volumetric_tokens = (
            "integrate_volumetric", "integrate_screen_space_fallback",
            "light_scattering", "lightmarch", "god_ray"
        )
        volumetric_implementation = (
            volumetric_source + "\n" + volumetric_header).lower()
        has_volumetric_path = (
            volumetric_source_path.is_file() and volumetric_header_path.is_file()
            and all(token in volumetric_implementation for token in volumetric_tokens[:2])
        )
        detail("consumer", f"backend SHA pinned: {backend_head}")
        detail("consumer", f"fixed raymarch loop found: {has_raymarch_loop}")
        detail("consumer", f"configurable sample-count symbol found: {has_sample_count}")
        detail("consumer", f"dedicated volumetric-lighting API and screen-space fallback found: {has_volumetric_path}")

        build_root = output / "consumer"
        configure = [
            "cmake", "-S", str(cmake_source), "-B", str(build_root),
            f"-DVIDEO_MAKER_SOURCE_DIR={target_checkout}",
            f"-DPARALLAXFORGE_V2_SOURCE_DIR={backend}",
            "-DCMAKE_BUILD_TYPE=Debug",
        ]
        if not runner.command("consumer", "configure", configure, root):
            gates["consumer"]["status"] = "FAIL"
            failures.append("consumer configure failed")
        else:
            build = [
                "cmake", "--build", str(build_root),
                "--target", "test_parallaxforge_v2_adapter",
                "pr17_raymarch_consumer", "pf-volumetric-reference-scenes",
                "--parallel", "2"
            ]
            if runner.command("consumer", "build", build, root):
                gates["consumer"]["status"] = "PASS"
                detail("consumer", "adapter consumer and standalone raymarch consumer built")
            else:
                gates["consumer"]["status"] = "FAIL"
                failures.append("consumer build failed")

        if gates["consumer"]["status"] == "PASS":
            adapter_test = [
                "ctest", "--test-dir", str(build_root),
                "-R", "^parallaxforge_v2_adapter$", "--output-on-failure"
            ]
            if runner.command("pixel_equivalence", "native_adapter_pixels",
                              adapter_test, root):
                detail("pixel_equivalence",
                       "PR #17 adapter output exactly matches native V2 2D/3D RGB8 output")
            else:
                gates["pixel_equivalence"]["status"] = "FAIL"
                failures.append("native adapter pixel-equivalence test failed")

            sample_test = [
                "ctest", "--test-dir", str(build_root),
                "-R", "^pr17_raymarch_consumer$", "--output-on-failure"
            ]
            if runner.command("sample_link", "sample_consumer", sample_test, root):
                gates["sample_link"]["status"] = "PASS"
                detail("sample_link",
                       "standalone consumer linked to adapter/backend and executed ray-marched 3D path")
            else:
                gates["sample_link"]["status"] = "FAIL"
                failures.append("standalone raymarch consumer failed")

        scenarios = json.loads(
            (cmake_source / "scenarios.json").read_text(encoding="utf-8"))
        reference_dir = output / "oracle-reference-scenes"
        golden_harness_present = all(
            (cmake_source / name).is_file()
            for name in ("render_golden_scenes.py", "compare_golden_scenes.py",
                         "reference_oracle.py")
        )
        missing_scenarios = list(scenarios["required_golden_scenarios"])
        golden_compare_status = "BLOCKED"
        if gates["consumer"]["status"] == "PASS" and golden_harness_present:
            candidate_dir = output / "candidate-scenes"
            renderer_name = ("pf-volumetric-reference-scenes.exe"
                             if os.name == "nt" else "pf-volumetric-reference-scenes")
            renderer = build_root / "parallaxforge-v2" / renderer_name
            render_ok = runner.command(
                "pixel_equivalence", "render_candidate_scenes",
                ["python3", str(cmake_source / "render_golden_scenes.py"),
                 "--renderer", str(renderer), "--output-dir", str(candidate_dir)],
                root)
            if not render_ok:
                gates["pixel_equivalence"]["status"] = "FAIL"
                failures.append("candidate volumetric scene rendering failed")
                golden_compare_status = "FAIL"
            else:
                detail("pixel_equivalence",
                       "four deterministic candidate scenes rendered by the pinned backend")
                oracle_ok = runner.command(
                    "pixel_equivalence", "render_independent_reference_oracle",
                    ["python3", str(cmake_source / "reference_oracle.py"),
                     "--output-dir", str(reference_dir)],
                    root)
                if not oracle_ok:
                    gates["pixel_equivalence"]["status"] = "FAIL"
                    failures.append("independent scalar reference renderer failed")
                    golden_compare_status = "FAIL"
                else:
                    missing_scenarios = [
                        name for name in scenarios["required_golden_scenarios"]
                        if not (reference_dir / f"{name}.ppm").is_file()
                    ]
                    detail("pixel_equivalence",
                           "independent Python float64 oracle rendered reference images")
                    report_path = output / "golden-comparison.json"
                    compare_ok = runner.command(
                        "pixel_equivalence", "compare_backend_to_independent_oracle",
                        ["python3", str(cmake_source / "compare_golden_scenes.py"),
                         "--candidate-dir", str(candidate_dir),
                         "--golden-dir", str(reference_dir),
                         "--manifest", str(cmake_source / "scenarios.json"),
                         "--report", str(report_path)],
                        root)
                    if compare_ok:
                        golden_compare_status = "PASS"
                        detail("pixel_equivalence",
                               "all four scenes matched independent reference within explicit error limits")
                    elif report_path.is_file():
                        comparison = json.loads(report_path.read_text(encoding="utf-8"))
                        golden_compare_status = comparison.get("overall", "BLOCKED")
                        detail("pixel_equivalence",
                               "independent reference comparison result: " + golden_compare_status)
                        detail("pixel_equivalence",
                               "missing reference scenes/thresholds: " +
                               ", ".join(comparison.get("missing_references_or_thresholds", [])))
                        if golden_compare_status == "FAIL":
                            gates["pixel_equivalence"]["status"] = "FAIL"
                            failures.append("one or more independent reference comparisons exceeded limits")
                    else:
                        gates["pixel_equivalence"]["status"] = "FAIL"
                        failures.append("reference comparison did not produce a report")
                        golden_compare_status = "FAIL"
        if gates["pixel_equivalence"]["status"] != "FAIL":
            if (missing_scenarios or not has_volumetric_path or
                    not golden_harness_present or golden_compare_status != "PASS"):
                gates["pixel_equivalence"]["status"] = "BLOCKED"
                blockers.append(
                    "volumetric golden gate blocked: independent reference outputs or explicit per-scene max/mean thresholds are missing")
                detail("pixel_equivalence",
                       "native adapter exact-pixel comparison is not an artistic golden-image test")
                detail("pixel_equivalence",
                       "missing oracle scenes: " + ", ".join(missing_scenarios))
                detail("pixel_equivalence",
                       f"dedicated volumetric lighting and screen-space fallback found: {has_volumetric_path}")
                detail("pixel_equivalence",
                       f"reference render/compare harness present: {golden_harness_present}")
            else:
                gates["pixel_equivalence"]["status"] = "PASS"

        # ASan + UBSan are combined with GCC coverage. The sample and adapter
        # test both run under the instrumented build.
        sanitizer_root = output / "sanitizers"
        sanitizer_flags = (
            "-O0 -g -fsanitize=address,undefined "
            "-fno-omit-frame-pointer --coverage -fprofile-update=atomic"
        )
        sanitizer_configure = [
            "cmake", "-S", str(cmake_source), "-B", str(sanitizer_root),
            f"-DVIDEO_MAKER_SOURCE_DIR={target_checkout}",
            f"-DPARALLAXFORGE_V2_SOURCE_DIR={backend}",
            "-DCMAKE_BUILD_TYPE=Debug",
            f"-DCMAKE_CXX_FLAGS={sanitizer_flags}",
            "-DCMAKE_EXE_LINKER_FLAGS=-fsanitize=address,undefined --coverage",
        ]
        if runner.command("sanitizers", "configure", sanitizer_configure, root):
            sanitizer_build = [
                "cmake", "--build", str(sanitizer_root),
                "--target", "test_parallaxforge_v2_adapter",
                "pr17_raymarch_consumer", "--parallel", "2"
            ]
            if runner.command("sanitizers", "build", sanitizer_build, root):
                sanitizer_env = os.environ.copy()
                sanitizer_env["ASAN_OPTIONS"] = "detect_leaks=1:halt_on_error=1"
                sanitizer_env["UBSAN_OPTIONS"] = "halt_on_error=1:print_stacktrace=1"
                sanitizer_tests = [
                    "ctest", "--test-dir", str(sanitizer_root),
                    "-R", "^(parallaxforge_v2_adapter|pr17_raymarch_consumer)$",
                    "--output-on-failure"
                ]
                if runner.command("sanitizers", "asan_ubsan_tests",
                                  sanitizer_tests, root, sanitizer_env):
                    detail("sanitizers", "ASan+UBSan adapter test and sample completed")
                    gcda = list(sanitizer_root.rglob("volumetric.cpp.gcda"))
                    gcov = shutil.which("gcov")
                    loop_hit = False
                    loop_branch_counts: list[int] = []
                    gcno = gcda[0].with_suffix(".gcno") if gcda else None
                    if gcda and gcov and gcno and gcno.is_file():
                        gcov_ok = runner.command(
                            "sanitizers", "volumetric_sample_count_coverage",
                            [gcov, "-b", "-c", "-o", str(gcno),
                             str(backend / "src/volumetric.cpp")],
                            output)
                        gcov_file = output / "volumetric.cpp.gcov"
                        if gcov_ok and gcov_file.is_file():
                            coverage_lines = gcov_file.read_text(
                                encoding="utf-8", errors="replace").splitlines()
                            for index, line in enumerate(coverage_lines):
                                if "for(inti=0;i<s.view_steps;++i)" in line.replace(" ", ""):
                                    match = re.match(r"\s*(\d+|\#+):", line)
                                    line_hit = bool(
                                        match and match.group(1).isdigit()
                                        and int(match.group(1)) > 0)
                                    candidate_counts: list[int] = []
                                    for branch_line in coverage_lines[index + 1:]:
                                        if re.match(r"\s*(\d+|\#+):", branch_line):
                                            break
                                        never = re.search(
                                            r"\bbranch\s+\d+\s+never executed",
                                            branch_line)
                                        taken = re.search(
                                            r"\bbranch\s+\d+\s+taken\s+(-?\d+)",
                                            branch_line)
                                        if never:
                                            candidate_counts.append(0)
                                        elif taken:
                                            candidate_counts.append(int(taken.group(1)))
                                    # The screen-space fallback has a similarly
                                    # shaped loop but is intentionally not called
                                    # by the world-space sample. Keep scanning
                                    # until we find the executed world-space loop.
                                    if (line_hit and len(candidate_counts) >= 2
                                            and all(count > 0 for count in candidate_counts)):
                                        loop_hit = True
                                        loop_branch_counts = candidate_counts
                                        break
                                    if not loop_branch_counts:
                                        loop_branch_counts = candidate_counts
                    detail("sanitizers",
                           f"configurable volumetric view-step branch coverage hit: {loop_hit}")
                    detail("sanitizers",
                           f"volumetric view-step branch execution counts: {loop_branch_counts}")
                    if not gcda:
                        detail("sanitizers", "volumetric.cpp.gcda missing")
                    if not gcov:
                        detail("sanitizers", "gcov unavailable")
                    if gcda and (not gcno or not gcno.is_file()):
                        detail("sanitizers", "volumetric.cpp.gcno notes file missing")
                    if loop_hit and has_sample_count:
                        gates["sanitizers"]["status"] = "PASS"
                    else:
                        gates["sanitizers"]["status"] = "BLOCKED"
                        blockers.append(
                            "sanitizer gate lacks branch-coverage proof for configurable volumetric view_steps")
                else:
                    gates["sanitizers"]["status"] = "FAIL"
                    failures.append("ASan+UBSan test/sample failed")
            else:
                gates["sanitizers"]["status"] = "FAIL"
                failures.append("sanitizer build failed")
        else:
            gates["sanitizers"]["status"] = "FAIL"
            failures.append("sanitizer configure failed")

    except Exception as exc:
        failures.append(str(exc))
        for gate in gates.values():
            if gate["status"] == "NOT_RUN":
                gate["status"] = "FAIL"

    statuses = [gate["status"] for gate in gates.values()]
    overall = "FAIL" if "FAIL" in statuses else (
        "BLOCKED" if "BLOCKED" in statuses else "PASS")
    tested_head = None
    if (root / ".git").exists():
        try:
            tested_head = Runner.git(root, "rev-parse", "HEAD")
        except RuntimeError:
            pass
    report = {
        "schema_version": 1,
        "generated_at": datetime.now(timezone.utc).isoformat(),
        "target": {
            "repository": "ljrseals-dev/video-maker",
            "pull_request": 17,
            "sha": args.target_commit,
            "tested_head": tested_head,
            "tested_target_checkout": args.target_commit,
        },
        "backend": {
            "repository": "ljrseals-dev/ParallaxForge-V2",
            "expected_sha": args.backend_commit,
        },
        "overall": overall,
        "gates": gates,
        "failures": failures,
        "blockers": blockers,
        "commands": runner.evidence,
        "scope": {
            "engine_cinema_touched": False,
            "cinema_adapter_touched": False,
            "automatic_golden_updates": False,
        },
    }
    output.mkdir(parents=True, exist_ok=True)
    (output / "summary.json").write_text(
        json.dumps(report, indent=2) + "\n", encoding="utf-8")
    print(json.dumps({
        "overall": overall,
        "gates": {key: value["status"] for key, value in gates.items()},
        "summary": str(output / "summary.json"),
        "failures": failures,
        "blockers": blockers,
    }, indent=2))
    return 1 if overall == "FAIL" else (2 if overall == "BLOCKED" else 0)


if __name__ == "__main__":
    sys.exit(main())
