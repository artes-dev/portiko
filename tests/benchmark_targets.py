"""Exercise the benchmark goal independently of the hardware used for the study."""
import csv
import json
from pathlib import Path
import shutil
import sys
import tempfile
import unittest

sys.path.insert(0, str(Path(__file__).resolve().parents[1] / "scripts"))
import benchmark_kde_report as report


class BenchmarkTargets(unittest.TestCase):
    def test_resize_followup(self):
        folder = Path(__file__).resolve().parents[1] / "docs/benchmarks/kde/resize"
        page = (folder / "README.md").read_text()
        modes = {"off": "Raster", "on": "OpenGL"}
        tables = {"Time in ms": {"details_ms": "Initial listing", "ready_ms": "Image ready",
                                  "cpu_ms": "CPU", "paint_p95_ms": "Input to paint p95", "wall_ms": "Elapsed"},
                  "PSS in MiB": {"details_kib": "Initial listing", "active_kib": "Resizing",
                                 "after_kib": "After closing"}}
        for name, base in [("KDE", "91651ee"), ("Control", "49091a3")]:
            data = json.loads((folder / (name.lower() + ".json")).read_text())
            self.assertEqual((data["suite"], data["platform"]), ("resize", "wayland"))
            self.assertEqual(data["commits"]["baseline"][:7], base)
            self.assertEqual(data["commits"]["candidate"][:7], "3ba1089")
            for row in data["samples"]:
                self.assertEqual(row["task"], "image")
                self.assertEqual(row["renderer"].lower(), modes[row["mode"]].lower())
                self.assertGreaterEqual(row["wall_ms"], 119 * 20)
                self.assertGreaterEqual(row["paints"], 120)
            pairs = report.groups(data["samples"], modes, lambda row: row["mode"],
                                  lambda row: ["baseline", "candidate"].index(row["build"]), 6)
            for title, metrics in tables.items():
                self.assertIn(report.measurements(f"{name} · {title}", modes, pairs, metrics), page)

    def test_video_followup(self):
        folder = Path(__file__).resolve().parents[1] / "docs/benchmarks/kde/video"
        page = (folder / "README.md").read_text()
        for table in report.video_followup(folder):
            self.assertIn(table, page)
        with tempfile.TemporaryDirectory() as scratch:
            copy = shutil.copytree(folder, Path(scratch) / "video")
            path = copy / "paints.json"
            data = json.loads(path.read_text())
            data["samples"][0]["rgb"] = "changed"
            path.write_text(json.dumps(data))
            with self.assertRaisesRegex(ValueError, "initial images differed"):
                report.video_followup(copy)

    def test_desktop_followup(self):
        folder = Path(__file__).resolve().parents[1] / "docs/benchmarks/kde/focus"
        page = (folder / "README.md").read_text()
        env = json.loads((folder / "environment.json").read_text())
        self.assertEqual(env["runs"], 20)
        for key in ("baseline", "commit"):
            self.assertIn(env[key][:7], page)

        def pairs(name, labels, runs=20):
            def build(row):
                if name == "memory.csv":
                    return int(row["binary"]) - 1
                return ["Baseline", "Portiko"].index(row["app"])

            with (folder / name).open() as stream:
                return report.groups(csv.DictReader(stream), labels, lambda row: row["task"], build, runs)

        desktop = pairs("samples.csv", report.DESKTOP)
        self.assertIn(report.desktop_results(desktop), page)
        chart = report.chart(
            desktop, report.DESKTOP, "Portiko desktop latency reduction",
            "Median time until filenames and item counts match the reference image.",
            "Time to display filenames and item counts", "Median latency reduction by desktop task")
        self.assertEqual(chart, (folder / "desktop.svg").read_text())
        self.assertIn(report.measurements(
            "Ctrl+F and first key in ms", {"filter": "Filter"}, pairs("immediate.csv", ["filter"]),
            {"names_ms": "Names", "ready_ms": "Names and count"}), page)
        self.assertIn(report.measurements(
            "Desktop memory in MiB", dict(zip(report.MEMORY, report.MEMORY)),
            pairs("memory.csv", report.MEMORY, 5),
            {"pss_kib": "PSS", "uss_kib": "USS", "rss_kib": "RSS"}), page)

    def test_complete_study(self):
        source = Path(__file__).resolve().parents[1] / "docs/benchmarks/kde/scroll"
        with tempfile.TemporaryDirectory() as scratch:
            folder = shutil.copytree(source, Path(scratch) / "report")
            result = report.report(folder)
            self.assertEqual(set(result), {"results.md", "grid.svg", "desktop.svg"})
            self.assertIn("## Distinct-image control", result["results.md"])
            self.assertIn("## Video playback by round", result["results.md"])

            def rejected(name, reason, mutate):
                path = folder / name
                original = path.read_text()
                data = json.loads(original)
                mutate(data)
                path.write_text(json.dumps(data))
                with self.assertRaisesRegex(ValueError, reason):
                    report.report(folder)
                path.write_text(original)

            rejected("environment.json", "20 desktop pairs", lambda d: d.update(runs=19))
            rejected("environment.json", "desktop workload", lambda d: d.update(large=1000))
            for name in ("quick.json", "media.json"):
                with self.subTest(name=name):
                    rejected(name, "Wrong reference", lambda d: d["commits"].update(baseline="other"))
                    rejected(name, "Mismatched build", lambda d: d["commits"].update(candidate="other"))
                    rejected(name, "Mismatched build", lambda d: d.update(platform="xcb"))
                    rejected(name, "Incomplete pairs", lambda d: d["samples"].pop())
            rejected("quick.json", "Qt Quick workload", lambda d: d["samples"][0].update(count=1))
            rejected("media.json", "used wrong", lambda d: d["samples"][0].update(renderer="wrong"))
            (folder / "previews.json").write_text("{}")
            with self.assertRaisesRegex(ValueError, "Cannot mix"):
                report.report(folder)

    def test_desktop_rerun(self):
        source = Path(__file__).resolve().parents[1] / "docs/benchmarks/kde/panels"
        with tempfile.TemporaryDirectory() as scratch:
            folder = shutil.copytree(source, Path(scratch) / "report")
            environment = folder / "navigation.json"
            env = json.loads((folder / "environment.json").read_text())
            environment.write_text(json.dumps(env))
            for original, name, metric, build, before, after in (
                ("samples.csv", "navigation.csv", "ready_ms", "app", "81", "43"),
                ("memory.csv", "navigation-memory.csv", "uss_kib", "binary", "81920", "40960"),
            ):
                with (folder / original).open() as stream:
                    rows = list(csv.DictReader(stream))
                with (folder / name).open("w") as stream:
                    writer = csv.DictWriter(stream, fieldnames=list(rows[0]))
                    writer.writeheader()
                    for row in rows:
                        row[metric] = before if row[build] in ("Baseline", "1") else after
                        writer.writerow(row)
            result = report.report(folder)["results.md"]
            self.assertEqual(result.count("81.00 → 43.00"), 10)
            self.assertEqual(result.count("80.00 → 40.00"), 6)
            environment.write_text(json.dumps({**env, "baseline": "different"}))
            with self.assertRaisesRegex(ValueError, "Different navigation baseline"):
                report.report(folder)
            environment.write_text(json.dumps(env))
            path = folder / "navigation.csv"
            path.write_text("\n".join(path.read_text().splitlines()[:-1]))
            with self.assertRaisesRegex(ValueError, "Incomplete pairs"):
                report.report(folder)
            path.unlink()
            with self.assertRaisesRegex(ValueError, "Incomplete navigation rerun"):
                report.report(folder)

    def test_grid_rerun(self):
        source = Path(__file__).resolve().parents[1] / "docs/benchmarks/kde/panels"
        with tempfile.TemporaryDirectory() as scratch:
            folder = shutil.copytree(source, Path(scratch) / "report")
            for path in folder.glob("navigation*"):
                path.unlink()
            path = folder / "thumbnails.json"
            data = json.loads(path.read_text())
            for row in data["samples"]:
                row["cpu_ms"] = 71 if row["build"] == "baseline" else 45
            path.write_text(json.dumps(data))
            memory = folder / "thumbnail-memory.csv"
            with memory.open() as stream:
                samples = list(csv.DictReader(stream))
            with memory.open("w") as stream:
                writer = csv.DictWriter(stream, fieldnames=list(samples[0]))
                writer.writeheader()
                for row in samples:
                    row["uss_kib"] = 102400 if row["binary"] == "1" else 51200
                    writer.writerow(row)
            result = report.report(folder)["results.md"]
            scored, control = result.split("## Distinct-image control", 1)
            # Both original grids on each backend and the JPEG test.
            self.assertEqual(scored.count("71.00 → 45.00"), 5)
            self.assertEqual(control.count("71.00 → 45.00"), 2)
            self.assertEqual(scored.count("100.00 → 50.00"), 6)
            sample = next(r for r in data["samples"] if r["task"] == "distinct")
            sample["paints"] = 119
            path.write_text(json.dumps(data))
            with self.assertRaisesRegex(ValueError, "Incomplete input stream"):
                report.report(folder)
            data["samples"].remove(sample)
            path.write_text(json.dumps(data))
            with self.assertRaisesRegex(ValueError, "Incomplete pairs"):
                report.report(folder)
            memory.unlink()
            with self.assertRaisesRegex(ValueError, "Need both"):
                report.report(folder)

    def test_quick_rerun(self):
        source = Path(__file__).resolve().parents[1] / "docs/benchmarks/kde/panels"
        with tempfile.TemporaryDirectory() as scratch:
            folder = shutil.copytree(source, Path(scratch) / "report")
            path = folder / "rows.json"
            data = json.loads((folder / "quick.json").read_text())
            for row in data["samples"]:
                row["submitMs"] = 8 if row["build"] == "baseline" else 5
            path.write_text(json.dumps(data))
            result = report.report(folder)["results.md"]
            scored, earlier = result.split("## Progress toward the 30% goal", 1)
            self.assertEqual(scored.count("8.000 → 5.000"), 6)
            self.assertIn("Earlier Qt Quick frame submission", earlier)
            self.assertNotIn("8.000 → 5.000", earlier)
            data["samples"].pop()
            path.write_text(json.dumps(data))
            with self.assertRaisesRegex(ValueError, "Incomplete pairs"):
                report.report(folder)

    def test_video_rerun(self):
        # Use a private copy so changing the repeat cannot affect published data.
        source = Path(__file__).resolve().parents[1] / "docs/benchmarks/kde/panels"
        with tempfile.TemporaryDirectory() as scratch:
            folder = shutil.copytree(source, Path(scratch) / "report")
            path = folder / "previews.json"
            data = json.loads(path.read_text())
            for row in data["samples"]:
                row["frame-drop-count"] = 0
                row["cpu_ms"] = 1234 if row["build"] == "baseline" else 567
            path.write_text(json.dumps(data))
            result = report.report(folder)["results.md"]
            # The OpenGL follow-up also displays the current CPU median.
            scored = result.split("## Progress toward the 30% goal", 1)[0]
            self.assertEqual(scored.count("1234.00 → 567.00"), 3)
            self.assertIn("Earlier video timings", result)
            self.assertNotIn("Correctness warnings", result)

            candidate = next(r for r in data["samples"] if r["build"] == "candidate" and r["mode"] == "video")
            candidate["frame-drop-count"] = 1
            path.write_text(json.dumps(data))
            self.assertIn("frame-drop-count was nonzero in 1 candidate", report.report(folder)["results.md"])
            data["samples"].remove(candidate)
            path.write_text(json.dumps(data))
            with self.assertRaisesRegex(ValueError, "Incomplete pairs"):
                report.report(folder)

    def test_pacing_and_counters(self):
        cells = [
            (("grid", "on"), "Grid", "wall_ms", (2381, 2381)),
            (("video", "off"), "Video", "wall_ms", (5010, 5011)),
            (("files", "opengl"), "Files", "intervalMs", (16.67, 16.66)),
            (("files", "vulkan"), "Files", "intervalP95Ms", (17.4, 17.3)),
            (("video", "auto"), "Video", "frame-drop-count", (0, 0)),
            (("grid", "on"), "Grid", "paint_p95_ms", (10, 7)),
            (("video", "auto"), "Video", "cpu_ms", (100, 70)),
            (("files", "opengl"), "Files", "submitMs", (2, 1)),
            (("jpeg", "qt"), "Decode", "wall_ms", (100, 40)),
            (("files", "vulkan"), "Files", "idleFrames1s", (7, 0)),
        ]
        series = [(*cell, [cell[3][1]]) for cell in cells]
        summary = report.target_summary([("Example", series)], require_goal=True)
        self.assertIn("| Example | 5 | 0 | 0 | 5 |", summary)
        for task, label, metric, _ in cells[4:]:
            with self.subTest(metric=metric), self.assertRaisesRegex(SystemExit, metric):
                values = (0, 1) if metric == "frame-drop-count" else (10, 8)
                series = [(task, label, metric, values, [values[1]])]
                report.target_summary([("Example", series)], require_goal=True)

    def test_isolated_regression(self):
        for metric, old, outlier in (("decoder-frame-drop-count", 0, 1), ("idleFrames1s", 0, 3),
                                     ("intervalP95Ms", 16.67, 33.3)):
            cell = (("files", "vulkan"), "Trial", metric, (old, old), [old, outlier, old])
            series = [("Example", [cell])]
            with self.subTest(metric=metric):
                self.assertIn("Correctness warnings", report.target_summary(series, require_goal=False))
                with self.assertRaisesRegex(SystemExit, metric):
                    report.target_summary(series, require_goal=True)

    def test_near_miss(self):
        cell = ("clear", "Clear filter", "ready_ms", (3.4645, 2.4265), [2.4265])
        self.assertEqual(report.percentage(29.961), "29.96%")
        with self.assertRaisesRegex(SystemExit, "0 of 1"):
            report.target_summary([("Desktop", [cell])], require_goal=True)


if __name__ == "__main__":
    unittest.main()
