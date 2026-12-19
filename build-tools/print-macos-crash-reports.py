#!/usr/bin/env python3
"""Prints the crash reports macOS wrote for crashed test processes, so that a CI log shows where they crashed.

Qt Test prints no stack trace on Apple silicon: it leaves crashes to macOS, whose ReportCrash service writes a report
with the stack of every thread to ~/Library/Logs/DiagnosticReports. A CI job runs on a fresh machine, so every report
there belongs to it.

    print-macos-crash-reports.py [--copy-to DIR] [PROCESS ...]

Prints the faulting thread and the beginning of the other threads of each report whose process is one of PROCESS
(default: ui-tests, cpp-correctness-tests, notepadqq, QtWebEngineProcess). With --copy-to it also copies the reports
there, for uploading them as an artifact. It always exits with 0: it only adds information to a job that failed.
"""

import argparse
import json
import shutil
import sys
from pathlib import Path
from typing import Any, Sequence

REPORT_DIRECTORIES = (Path.home() / "Library/Logs/DiagnosticReports", Path("/Library/Logs/DiagnosticReports"))
DEFAULT_PROCESSES = ("ui-tests", "cpp-correctness-tests", "notepadqq", "QtWebEngineProcess")
OTHER_THREAD_FRAMES = 6
"""How many frames of the threads that did not crash are printed; they rarely matter beyond their top."""


def find_reports(processes: Sequence[str]) -> list[Path]:
    """The crash reports of the given processes, oldest first; .ips is the format of macOS 12 and later."""
    reports = [path for directory in REPORT_DIRECTORIES if directory.is_dir()
               for path in directory.iterdir()
               if path.suffix in (".ips", ".crash") and any(path.name.startswith(f"{name}-") for name in processes)]
    return sorted(reports, key=lambda path: path.stat().st_mtime)


def read_report(path: Path) -> tuple[dict[str, Any], dict[str, Any]]:
    """
    Reads an .ips report: a line of JSON with the header, then the report itself as JSON.

    :return: Header and report; both empty if the file is in another format, such as the old .crash text.
    """
    header_line, _, body = path.read_text(encoding="utf-8", errors="replace").partition("\n")
    try:
        return json.loads(header_line), json.loads(body)
    except json.JSONDecodeError:
        return {}, {}


def describe_frame(frame: dict[str, Any], images: list[dict[str, Any]]) -> str:
    """One frame of a stack: library, function with offset, and source file and line when the report has them."""
    image = images[frame["imageIndex"]] if 0 <= frame.get("imageIndex", -1) < len(images) else {}
    text = f"{image.get('name', '?'):<28} "
    if "symbol" in frame:
        text += f"{frame['symbol']} + {frame.get('symbolLocation', 0)}"
    else:
        text += f"+ 0x{frame.get('imageOffset', 0):x}"
    if "sourceFile" in frame:
        text += f"  ({frame['sourceFile']}:{frame.get('sourceLine', '?')})"
    return text


def print_report(path: Path) -> None:
    """Prints the exception, the faulting thread in full and the top of the other threads of a report."""
    header, report = read_report(path)
    print(f"\n=== Crash report {path.name} ===")
    if not report:
        print(path.read_text(encoding="utf-8", errors="replace"))
        return
    exception = report.get("exception", {})
    print(f"Process: {report.get('procName', header.get('app_name', '?'))}, "
          f"exception {exception.get('type', '?')} {exception.get('signal', '')} {exception.get('subtype', '')}")
    images = report.get("usedImages", [])
    faulting = report.get("faultingThread", -1)
    for index, thread in enumerate(report.get("threads", [])):
        crashed = index == faulting or thread.get("triggered", False)
        name = thread.get("name") or thread.get("queue") or ""
        print(f"\nThread {index}{' (crashed)' if crashed else ''} {name}")
        frames = thread.get("frames", [])
        for number, frame in enumerate(frames if crashed else frames[:OTHER_THREAD_FRAMES]):
            print(f"  {number:3} {describe_frame(frame, images)}")
    print(f"=== End of crash report {path.name} ===")


def main(arguments: Sequence[str]) -> int:
    """Prints and copies the reports; see the module's documentation."""
    parser = argparse.ArgumentParser(description=__doc__.splitlines()[0])
    parser.add_argument("--copy-to", type=Path, help="also copy the reports into this directory")
    parser.add_argument("processes", nargs="*", default=list(DEFAULT_PROCESSES), metavar="PROCESS")
    options = parser.parse_args(arguments)

    reports = find_reports(options.processes)
    if not reports:
        print(f"No crash reports of {', '.join(options.processes)} in "
              f"{' or '.join(str(directory) for directory in REPORT_DIRECTORIES)}.")
    for path in reports:
        print_report(path)
        if options.copy_to:
            options.copy_to.mkdir(parents=True, exist_ok=True)
            shutil.copy2(path, options.copy_to / path.name)
    return 0


if __name__ == "__main__":
    sys.exit(main(sys.argv[1:]))
