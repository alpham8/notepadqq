#!/usr/bin/env python3
"""Waits out GitHub's scarce macOS runners for pull requests and releases.

GitHub often cancels the macOS jobs of a run after about 15 minutes because it has no runner free. This tool checks
every few minutes and reruns such jobs, as often as needed, until they ran. Any other failure stops it, so that a
person looks at it.

    merge PR [PR ...] [--dry-run-tag vX.Y.Z]
        Merges the pull requests one after the other, each only once all its checks passed. With --dry-run-tag it
        then runs the release workflow on master as a dry run for that tag and waits until it passed.

    release RUN TAG
        Follows a run of the release workflow until it passed, then checks that the release of TAG is published and
        lists its files.

It needs the GitHub CLI, logged in with write access to the repository. A run can take many hours; to keep it running
when the terminal closes, start it as a user service, for example:

    systemd-run --user --unit=nqq-merge --working-directory="$PWD" \\
        bash -lc 'tools/github-ci.py merge 150 151 >> github-ci.log 2>&1'

Exit status: 0 when everything passed, 1 when something failed for another reason than a missing macOS runner.
"""

import argparse
import json
import subprocess
import sys
import time
from typing import Any, Callable, Sequence

DEFAULT_REPO = "alpham8/notepadqq"
DEFAULT_POLL_SECONDS = 300
GH_RETRY_SECONDS = 60
MERGEABILITY_RETRY_SECONDS = 30

GREEN_STATES = frozenset({"SUCCESS", "SKIPPED", "NEUTRAL"})
PENDING_STATES = frozenset({"QUEUED", "IN_PROGRESS", "PENDING", "WAITING", "REQUESTED", "EXPECTED"})

JobStates = list[tuple[str, str]]
"""Name and state of each job or check, the state in upper case as `gh pr checks` reports it."""


class Failure(Exception):
    """A run or pull request failed for another reason than a missing macOS runner."""


class GitHub:
    """Calls the GitHub CLI for one repository and waits out network and API errors instead of failing."""

    def __init__(self, repo: str, sleep: Callable[[float], None] = time.sleep) -> None:
        """
        :param repo: Repository as owner/name.
        :param sleep: Waits the given seconds; tests pass one that returns at once.
        """
        self.repo = repo
        self.sleep = sleep

    def run(self, *args: str) -> subprocess.CompletedProcess[str]:
        """Runs `gh` with the arguments and the repository; the caller checks the result."""
        return subprocess.run(["gh", *args, "-R", self.repo], capture_output=True, text=True)

    def json(self, *args: str) -> Any:
        """Runs `gh` and returns its parsed JSON output, trying again until gh answers with JSON."""
        while True:
            result = self.run(*args)
            try:
                return json.loads(result.stdout)
            except json.JSONDecodeError:
                reason = (result.stderr.strip().splitlines() or ["no output"])[-1][:120]
                log(f"gh failed, trying again in a minute: {reason}")
                self.sleep(GH_RETRY_SECONDS)


def log(message: str) -> None:
    """Prints a line with the time, at once, so that a log file shows the progress."""
    print(time.strftime("%Y-%m-%d %H:%M ") + message, flush=True)


def not_green(states: JobStates) -> JobStates:
    """The jobs or checks that neither passed nor were skipped; empty if all of them did."""
    return [(name, state) for name, state in states if state not in GREEN_STATES]


def only_macos_cancelled(states: JobStates) -> bool:
    """Whether every job that did not pass is a macOS job that was cancelled, which GitHub does without a runner."""
    failed = not_green(states)
    return bool(failed) and all(state == "CANCELLED" and "macos" in name.lower() for name, state in failed)


def describe(states: JobStates) -> str:
    """The jobs and their states, for a log line."""
    return ", ".join(f"{name}={state}" for name, state in states)


def merge_when_green(github: GitHub, pr: int, poll_seconds: int) -> None:
    """
    Waits until all checks of a pull request passed, rerunning cancelled macOS jobs, and merges it with a merge commit.

    Only the commit the pull request has when this starts is merged: if new commits arrive, it stops, so that nothing
    is merged whose checks were not looked at.

    :param pr: Number of the pull request; one that is merged already returns at once.
    :param poll_seconds: Time between two looks at the checks.
    :raises Failure: A check failed for another reason, the pull request got new commits, or GitHub cannot merge it.
    """
    reruns = 0
    head = ""
    while True:
        info = github.json("pr", "view", str(pr), "--json", "state,headRefName,headRefOid,mergeable")
        if info["state"] == "MERGED":
            log(f"#{pr} is merged")
            return
        head = head or info["headRefOid"]
        if info["headRefOid"] != head:
            raise Failure(f"#{pr} got new commits since {head[:7]}; look at them before merging")
        checks = github.json("pr", "checks", str(pr), "--json", "name,state")
        states = [(check["name"], check["state"]) for check in checks]
        if not states or any(state in PENDING_STATES for _, state in states):
            github.sleep(poll_seconds)
        elif not not_green(states):
            merge_green(github, pr, head, info["mergeable"], poll_seconds)
        elif only_macos_cancelled(states):
            reruns += 1
            rerun_latest_quality_run(github, info["headRefName"])
            log(f"#{pr}: macOS cancelled for lack of a runner, rerun {reruns}")
            github.sleep(poll_seconds)
        else:
            raise Failure(f"#{pr} has failures: {describe(not_green(states))}")


def merge_green(github: GitHub, pr: int, head: str, mergeable: str, poll_seconds: int) -> None:
    """
    Merges a pull request whose checks all passed, or waits while GitHub still computes whether it can.

    :param head: The commit whose checks passed; GitHub refuses the merge if the pull request has another one by then.
    :param mergeable: GitHub's answer for the pull request: MERGEABLE, UNKNOWN or CONFLICTING.
    :raises Failure: The pull request has conflicts.
    """
    if mergeable == "UNKNOWN":
        # GitHub computes it anew after every merge into the base branch.
        github.sleep(MERGEABILITY_RETRY_SECONDS)
    elif mergeable != "MERGEABLE":
        raise Failure(f"#{pr} passed all checks but is {mergeable}")
    else:
        merged = github.run("pr", "merge", str(pr), "--merge", "--delete-branch", "--match-head-commit", head)
        if merged.returncode != 0:
            log(f"#{pr}: merging failed, trying again: {merged.stderr.strip()[:160]}")
            github.sleep(poll_seconds)


def rerun_latest_quality_run(github: GitHub, branch: str) -> None:
    """Reruns the failed and cancelled jobs of the newest Quality Pipeline run of a branch."""
    runs = github.json("run", "list", "--branch", branch, "--workflow", "quality.yml", "--limit", "1",
                       "--json", "databaseId")
    github.run("run", "rerun", str(runs[0]["databaseId"]), "--failed")


def wait_for_run(github: GitHub, run_id: int, poll_seconds: int) -> JobStates:
    """
    Waits until a workflow run passed, rerunning its cancelled macOS jobs.

    :param run_id: ID of the run, as `gh run list` shows it.
    :return: Name and state of each of its jobs.
    :raises Failure: A job failed for another reason.
    """
    reruns = 0
    while True:
        github.sleep(poll_seconds)
        run = github.json("run", "view", str(run_id), "--json", "status,jobs")
        if run["status"] != "completed":
            continue
        jobs = [(job["name"], (job["conclusion"] or "").upper()) for job in run["jobs"]]
        if not not_green(jobs):
            return jobs
        if not only_macos_cancelled(jobs):
            raise Failure(f"run {run_id} failed: {describe(not_green(jobs))}")
        reruns += 1
        github.run("run", "rerun", str(run_id), "--failed")
        log(f"run {run_id}: macOS cancelled for lack of a runner, rerun {reruns}")


def dry_run(github: GitHub, tag: str, poll_seconds: int) -> None:
    """Runs the release workflow on master as a dry run for a tag and waits until it passed."""
    github.run("workflow", "run", "release.yml", "--ref", "master", "-f", f"tag={tag}", "-f", "dry_run=true")
    # The new run takes a moment to show up in the list.
    github.sleep(MERGEABILITY_RETRY_SECONDS)
    run_id = github.json("run", "list", "--workflow", "release.yml", "--limit", "1", "--json", "databaseId")[0][
        "databaseId"]
    log(f"dry run {run_id} for {tag} started")
    jobs = wait_for_run(github, run_id, poll_seconds)
    log(f"dry run {run_id} passed: {describe(jobs)}")


def follow_release(github: GitHub, run_id: int, tag: str, poll_seconds: int) -> None:
    """Waits until a release run passed, then checks that the release is published and lists its files."""
    wait_for_run(github, run_id, poll_seconds)
    release = github.json("release", "view", tag, "--json", "isDraft,url,assets")
    log(f"release run {run_id} passed; draft={release['isDraft']} {release['url']}")
    for asset in release["assets"]:
        log(f"  {asset['name']}  {asset['size'] // 1024} KiB")
    if release["isDraft"]:
        raise Failure(f"the release of {tag} is still a draft")


def parse_arguments(arguments: Sequence[str]) -> argparse.Namespace:
    """Reads the command line; see the module's documentation."""
    parser = argparse.ArgumentParser(description=__doc__.splitlines()[0])
    parser.add_argument("--repo", default=DEFAULT_REPO, help=f"owner/name of the repository (default {DEFAULT_REPO})")
    parser.add_argument("--poll", type=int, default=DEFAULT_POLL_SECONDS, help="seconds between two looks")
    commands = parser.add_subparsers(dest="command", required=True)
    merge = commands.add_parser("merge", help="merge pull requests in order once their checks passed")
    merge.add_argument("prs", type=int, nargs="+", metavar="PR")
    merge.add_argument("--dry-run-tag", metavar="TAG", help="afterwards dry-run the release workflow for this tag")
    release = commands.add_parser("release", help="follow a release run until the release is published")
    release.add_argument("run", type=int, metavar="RUN")
    release.add_argument("tag", metavar="TAG")
    return parser.parse_args(arguments)


def main(arguments: Sequence[str]) -> int:
    """Runs the command; returns the exit status."""
    options = parse_arguments(arguments)
    github = GitHub(options.repo)
    try:
        if options.command == "merge":
            for pr in options.prs:
                merge_when_green(github, pr, options.poll)
            if options.dry_run_tag:
                dry_run(github, options.dry_run_tag, options.poll)
        else:
            follow_release(github, options.run, options.tag, options.poll)
    except Failure as failure:
        log(f"stopping: {failure}")
        return 1
    return 0


if __name__ == "__main__":
    sys.exit(main(sys.argv[1:]))
