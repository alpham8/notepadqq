#!/usr/bin/env python3
"""Tests of tools/github-ci.py against a simulated GitHub CLI; they need no network.

Run them with: python3 tools/test_github_ci.py
"""

import importlib.util
import io
import json
import subprocess
import unittest
from contextlib import redirect_stdout
from pathlib import Path
from typing import Any
from unittest import mock

_spec = importlib.util.spec_from_file_location("github_ci", Path(__file__).with_name("github-ci.py"))
assert _spec is not None and _spec.loader is not None
github_ci = importlib.util.module_from_spec(_spec)
_spec.loader.exec_module(github_ci)


class FakeGitHub(github_ci.GitHub):
    """Answers each kind of gh call with the next of its scripted answers and records every call."""

    def __init__(self, answers: dict[str, list[Any]]) -> None:
        """
        :param answers: For a call such as "pr checks", the JSON answers in the order the tool asks; the last one is
                        repeated once the others are used up.
        """
        super().__init__("owner/repo", sleep=lambda _seconds: None)
        self.answers = answers
        self.calls: list[tuple[str, ...]] = []

    def run(self, *args: str) -> subprocess.CompletedProcess[str]:
        """Records the call; answers with the next scripted JSON, or with an empty success."""
        self.calls.append(args)
        queue = self.answers.get(" ".join(args[:2]), [])
        answer = queue.pop(0) if len(queue) > 1 else (queue[0] if queue else "")
        stdout = answer if isinstance(answer, str) else json.dumps(answer)
        return subprocess.CompletedProcess(list(args), 0, stdout, "")

    def count(self, command: str) -> int:
        """How often a kind of call such as "run rerun" was made."""
        return sum(1 for call in self.calls if " ".join(call[:2]) == command)


def checks(**states: str) -> list[dict[str, str]]:
    """The answer of `gh pr checks` for checks with these states; macos_ci stands for the job "macos-15 / ci"."""
    return [{"name": name.replace("macos_", "macos-15 / "), "state": state} for name, state in states.items()]


def run_view(status: str, **conclusions: str) -> dict[str, Any]:
    """The answer of `gh run view` for a run with jobs of these conclusions."""
    jobs = [{"name": name.replace("macos_", "macOS / "), "conclusion": conclusion}
            for name, conclusion in conclusions.items()]
    return {"status": status, "jobs": jobs}


class JobStateTest(unittest.TestCase):
    """Which failures count as a missing macOS runner."""

    def test_only_cancelled_macos_jobs_count(self) -> None:
        """A cancelled macOS job is a missing runner; a failed one, or any other failed job, is a real failure."""
        self.assertTrue(github_ci.only_macos_cancelled([("macos-15 / ci", "CANCELLED"), ("build", "SUCCESS")]))
        self.assertFalse(github_ci.only_macos_cancelled([("macos-15 / ci", "FAILURE")]))
        self.assertFalse(github_ci.only_macos_cancelled([("macos-15 / ci", "CANCELLED"), ("linux", "FAILURE")]))
        self.assertFalse(github_ci.only_macos_cancelled([("linux", "CANCELLED")]))
        # Nothing failed at all: there is nothing to rerun.
        self.assertFalse(github_ci.only_macos_cancelled([("build", "SUCCESS"), ("lint", "SKIPPED")]))


class MergeTest(unittest.TestCase):
    """merge_when_green(): waiting, rerunning, merging."""

    def test_waits_reruns_and_merges(self) -> None:
        """Pending checks are waited for, a cancelled macOS job is rerun, and a green pull request is merged once GitHub
        knows that it can: the answer UNKNOWN right after another merge must not stop the tool."""
        github = FakeGitHub({
            "pr view": [{"state": "OPEN", "headRefName": "fix/x", "headRefOid": "aaa1", "mergeable": "UNKNOWN"}] * 3
                       + [{"state": "OPEN", "headRefName": "fix/x", "headRefOid": "aaa1", "mergeable": "MERGEABLE"},
                          {"state": "MERGED", "headRefName": "fix/x", "headRefOid": "aaa1", "mergeable": "UNKNOWN"}],
            "pr checks": [checks(build="IN_PROGRESS", macos_ci="QUEUED"),
                          checks(build="SUCCESS", macos_ci="CANCELLED"),
                          checks(build="SUCCESS", macos_ci="SUCCESS")],
            "run list": [[{"databaseId": 7}]],
        })
        with redirect_stdout(io.StringIO()) as output:
            github_ci.merge_when_green(github, 12, poll_seconds=0)
        self.assertEqual(github.count("run rerun"), 1)
        self.assertIn(("run", "rerun", "7", "--failed"), github.calls)
        self.assertEqual(github.count("pr merge"), 1)
        merge = next(call for call in github.calls if call[:2] == ("pr", "merge"))
        self.assertEqual(merge[merge.index("--match-head-commit") + 1], "aaa1")
        self.assertIn("#12 is merged", output.getvalue())

    def test_stops_when_new_commits_arrive(self) -> None:
        """Commits pushed while it waits are not merged unseen: it stops instead of merging their green checks."""
        github = FakeGitHub({
            "pr view": [{"state": "OPEN", "headRefName": "fix/x", "headRefOid": "aaa1", "mergeable": "MERGEABLE"},
                        {"state": "OPEN", "headRefName": "fix/x", "headRefOid": "bbb2", "mergeable": "MERGEABLE"}],
            "pr checks": [checks(build="IN_PROGRESS"), checks(build="SUCCESS")],
        })
        with self.assertRaisesRegex(github_ci.Failure, "new commits since aaa1"):
            github_ci.merge_when_green(github, 12, poll_seconds=0)
        self.assertEqual(github.count("pr merge"), 0)

    def test_stops_on_a_real_failure(self) -> None:
        """A failed check is left to a person: nothing is rerun or merged."""
        github = FakeGitHub({
            "pr view": [{"state": "OPEN", "headRefName": "fix/x", "headRefOid": "aaa1", "mergeable": "MERGEABLE"}],
            "pr checks": [checks(build="FAILURE", macos_ci="CANCELLED")],
        })
        with self.assertRaisesRegex(github_ci.Failure, "build=FAILURE"):
            github_ci.merge_when_green(github, 12, poll_seconds=0)
        self.assertEqual(github.count("run rerun") + github.count("pr merge"), 0)

    def test_stops_on_conflicts(self) -> None:
        """A green pull request with conflicts is not merged."""
        github = FakeGitHub({
            "pr view": [{"state": "OPEN", "headRefName": "fix/x", "headRefOid": "aaa1", "mergeable": "CONFLICTING"}],
            "pr checks": [checks(build="SUCCESS")],
        })
        with self.assertRaisesRegex(github_ci.Failure, "CONFLICTING"):
            github_ci.merge_when_green(github, 12, poll_seconds=0)


class RunTest(unittest.TestCase):
    """wait_for_run(): the release workflow and its dry run."""

    def test_reruns_cancelled_macos_until_it_passes(self) -> None:
        """A run is only looked at once it is completed; its cancelled macOS job is rerun until it passed."""
        github = FakeGitHub({"run view": [run_view("in_progress", linux="", macos_arm64=""),
                                          run_view("completed", linux="success", macos_arm64="cancelled"),
                                          run_view("completed", linux="success", macos_arm64="cancelled"),
                                          run_view("completed", linux="success", macos_arm64="success")]})
        with redirect_stdout(io.StringIO()):
            jobs = github_ci.wait_for_run(github, 99, poll_seconds=0)
        self.assertEqual(github.count("run rerun"), 2)
        self.assertEqual(jobs, [("linux", "SUCCESS"), ("macOS / arm64", "SUCCESS")])

    def test_a_crashed_macos_job_stops_it(self) -> None:
        """A macOS job that ran and failed, for example because a test crashed, is a real failure (#150)."""
        github = FakeGitHub({"run view": [run_view("completed", linux="success", macos_arm64="failure")]})
        with self.assertRaisesRegex(github_ci.Failure, "macOS / arm64=FAILURE"):
            github_ci.wait_for_run(github, 99, poll_seconds=0)
        self.assertEqual(github.count("run rerun"), 0)


class GitHubTest(unittest.TestCase):
    """GitHub.json(): network and API errors."""

    def test_tries_again_until_gh_answers(self) -> None:
        """An answer that is no JSON, as after a network error, is asked for again instead of ending the tool."""
        github = github_ci.GitHub("owner/repo", sleep=lambda _seconds: None)
        answers = [subprocess.CompletedProcess([], 1, "", "error connecting to api.github.com"),
                   subprocess.CompletedProcess([], 0, '{"state": "OPEN"}', "")]
        with mock.patch.object(github_ci.subprocess, "run", side_effect=answers), redirect_stdout(io.StringIO()):
            self.assertEqual(github.json("pr", "view", "1"), {"state": "OPEN"})


if __name__ == "__main__":
    unittest.main()
