"""Exercise the bundled extension against isolated repositories, without network access."""

import json
import os
import subprocess
import tempfile
import unittest
from pathlib import Path
from urllib.parse import quote


PLUGIN = Path(__file__).resolve().parents[1] / "plugins" / "bundled" / "git-companion.py"


class Companion(unittest.TestCase):
    def setUp(self):
        root = tempfile.TemporaryDirectory()
        self.addCleanup(root.cleanup)
        self.repo = Path(root.name) / "repo"
        self.repo.mkdir()
        self.env = {k: v for k, v in os.environ.items() if not k.startswith("GIT_")}
        self.env.update(HOME=root.name, XDG_CONFIG_HOME=root.name, GIT_CONFIG_NOSYSTEM="1")
        self.git("init", "-q", "-b", "main")
        self.git("config", "user.name", "Demo")
        self.git("config", "user.email", "demo@example.org")
        self.git("remote", "add", "origin", "git@github.com:example/project.git")
        self.sub = self.repo / "sub dir"
        self.sub.mkdir()
        self.name = "--test $x #?% + café\n.txt"
        (self.sub / self.name).write_text("before\n")
        (self.sub / "*.md").write_text("literal wildcard\n")
        (self.sub / "notes.md").write_text("unrelated\n")
        (self.sub / ":(exclude)foo").write_text("literal magic\n")
        (self.repo / "other").write_text("no\n")
        self.commit("Initial files")
        self.git("tag", "v1")
        (self.repo / "other").write_text("yes\n")
        self.commit("Unrelated change")
        (self.sub / self.name).write_text("after\n")
        self.commit("Update selected file")

    def git(self, *args):
        return subprocess.check_output(["git", *args], cwd=self.repo, env=self.env, text=True).strip()

    def commit(self, subject):
        self.git("add", "--all")
        self.git("commit", "-q", "-m", subject)

    def invoke(self, command, *paths, cwd=None, fail=False, **kwargs):
        req = dict(version=1, directory=str(cwd or self.sub), selection=paths, command=command, **kwargs)
        env = dict(self.env, GIT_DIR="/invalid", GIT_EXTERNAL_DIFF="false")
        result = subprocess.run([PLUGIN], env=env, input=json.dumps(req), capture_output=True,
                                text=True, timeout=6)
        self.assertEqual(result.returncode, int(fail), result.stderr)
        if fail:
            self.assertFalse(result.stdout)
            self.assertNotIn("Traceback", result.stderr)
            self.assertTrue(result.stderr)
            return result.stderr
        self.assertFalse(result.stderr)
        return result.stdout

    def test_manifest(self):
        meta = json.loads(Path(str(PLUGIN) + ".json").read_text())
        self.assertEqual(meta["name"], "Git Companion")
        commands = {cmd["id"]: cmd for cmd in meta["commands"]}
        self.assertEqual(commands.keys(), {"history", "compare", "permalink"})
        self.assertTrue(all(cmd["repository"] for cmd in commands.values()))
        self.assertEqual(commands["permalink"]["result"], "clipboard")
        self.assertEqual([f["default"] for f in commands["compare"]["inputs"]], ["HEAD~1", "HEAD"])

    def test_github_permalink_remote_and_literal_paths(self):
        sha = self.git("rev-parse", "HEAD")
        names = [self.name, "*.md", ":(exclude)foo"]
        expected = "\n".join(f"https://github.com/example/project/blob/{sha}/sub%20dir/{quote(s)}" for s in names)
        for remote in ("git@github.com:example/project.git", "ssh://git@github.com:22/example/project",
                       "ssh://git@ssh.github.com:443/example/project.git",
                       "https://token:PRIVATE@github.com/example/project.git?secret=HIDDEN"):
            with self.subTest(remote=remote):
                self.git("remote", "set-url", "origin", remote)
                self.assertEqual(self.invoke("permalink", *names), expected)
        self.assertEqual(self.invoke("permalink", "sub dir/" + self.name, cwd=self.repo), expected.splitlines()[0])

    def test_private_remote_and_untracked(self):
        self.git("remote", "set-url", "origin", "https://PRIVATE@github.com.example.org/demo/repo")
        self.assertNotIn("PRIVATE", self.invoke("permalink", self.name, fail=True))
        self.git("remote", "remove", "origin")
        self.git("remote", "add", "upstream", "https://github.com/example/project.git")
        self.assertIn("/example/project/blob/", self.invoke("permalink", self.name))
        (self.sub / "new").touch()
        self.git("add", "--", "sub dir/new")
        self.invoke("permalink", self.name, "new", fail=True)
        self.invoke("permalink", fail=True)
        self.invoke("permalink", "sub dir", cwd=self.repo, fail=True)

    def test_history_and_diff_scopes(self):
        self.assertIn("Unrelated change", self.invoke("history"))
        history = self.invoke("history", self.name)
        self.assertIn("Update selected file", history)
        self.assertNotIn("Unrelated change", history)
        self.assertIn("Initial files", self.invoke("history", "*.md"))
        self.assertNotIn("Unrelated change", self.invoke("history", "sub dir", cwd=self.repo))
        patch = self.invoke("compare", self.name)
        self.assertIn("-before", patch)
        self.assertIn("+after", patch)
        self.assertIn("No changes", self.invoke("compare", "*.md"))
        before = dict(inputs={"from": "v1", "to": "main"})
        self.assertIn("+yes", self.invoke("compare", **before))
        self.assertNotIn("+yes", self.invoke("compare", self.name, **before))
        self.assertIn("-yes", self.invoke("compare", inputs={"from": "main", "to": "HEAD~2"}))

    def test_follow_rename_and_ignore_uncommitted_changes(self):
        renamed = self.sub / "renamed.txt"
        (self.sub / self.name).rename(renamed)
        self.commit("Rename selected file")
        renamed.write_text("private uncommitted edit\n")
        self.git("add", "--", "sub dir/renamed.txt")
        history = self.invoke("history", renamed.name)
        self.assertIn("Rename selected file", history)
        self.assertIn("Update selected file", history)
        self.assertNotIn("private uncommitted edit", self.invoke("compare", renamed.name))
        self.assertEqual(renamed.read_text(), "private uncommitted edit\n")

    def test_disallow_helpers_and_unsafe_arguments(self):
        marker = self.repo / "invoked"
        helper = f"touch '{marker}'"
        self.git("config", "diff.external", helper)
        self.git("config", "diff.demo.textconv", helper)
        self.git("config", "core.fsmonitor", helper)
        self.git("config", "log.showSignature", "true")
        self.git("config", "gpg.program", helper)
        (self.repo / ".gitattributes").write_text("* diff=demo\n")
        self.assertIn("+after", self.invoke("compare"))
        self.assertIn("Initial files", self.invoke("history"))
        for rev in ("--help", "--output=invoked", "HEAD..main", "bad-ref", None):
            self.invoke("compare", inputs={"from": rev}, fail=True)
        for name in ("", "/tmp/file", "../outside", "foo/../other", "hello\0world"):
            self.invoke("history", name, fail=True)
        self.invoke("history", cwd=self.repo.parent, fail=True)
        self.assertFalse(marker.exists())

    def test_limit_large_diffs(self):
        (self.repo / "large").write_bytes(b"z" * (4 * 1024 * 1024))
        self.commit("Large text file")
        self.assertIn("4 MiB", self.invoke("compare", fail=True))


if __name__ == "__main__":
    unittest.main()
