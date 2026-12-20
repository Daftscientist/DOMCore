"""Report successful generated binding calls only after a green wheel suite."""
import csv
from pathlib import Path

import pytest
from domcore import _web

baseline = Path(__file__).resolve().parents[2] / "docs" / "binding-tests.csv"
calls = {key: set() for key in _web.operations}


def pytest_addoption(parser):
    parser.addoption("--binding-report", choices=["check", "write"])


@pytest.fixture(autouse=True)
def trace_operations(request, monkeypatch):
    if not request.config.getoption("--binding-report"):
        return
    original = _web.invoke

    def trace(ctx, obj, owner, name, values, role=""):
        value = original(ctx, obj, owner, name, values, role)
        calls[owner, name, role].add(request.node.path.name + "::" + request.node.name)
        return value

    monkeypatch.setattr(_web, "invoke", trace)


def pytest_sessionfinish(session, exitstatus):
    mode = session.config.getoption("--binding-report")
    if exitstatus or not mode:
        return
    rows = [[*key, " | ".join(sorted(tests))] for key, tests in sorted(calls.items())]
    covered = sum(bool(row[-1]) for row in rows)
    print(f"\n{covered}/{len(rows)} distinct generated operations returned in tests")
    if mode == "write":
        with baseline.open("w", newline="") as stream:
            writer = csv.writer(stream, lineterminator="\n")
            writer.writerow(["Interface", "Member", "Accessor", "Successful calls in tests"])
            writer.writerows(rows)
    else:
        with baseline.open(newline="") as stream:
            expected = list(csv.reader(stream))[1:]
        if rows != expected:
            print("Binding coverage changed. Review the diff after running --binding-report=write.")
            session.exitstatus = pytest.ExitCode.TESTS_FAILED
