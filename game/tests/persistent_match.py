"""Check match records and reconnectable roles through the native clients."""

import argparse
from contextlib import ExitStack
import os
from pathlib import Path
import subprocess
from tempfile import TemporaryDirectory

from terminal_victory import Terminal


def start_server(stack, executable, record):
    server = Terminal(stack, executable, "--record", str(record), "serve-standard", "0", "42")
    address = server.process.stdout.readline().strip()
    assert address.startswith("Listening on "), address
    port = address.rsplit(":", 1)[1]
    codes = {}
    for seat in (1, 2):
        line = server.process.stdout.readline().strip()
        assert line.startswith(f"Seat {seat} code: ")
        codes[seat] = line.rsplit(" ", 1)[1]
    return port, codes


def connect(stack, executable, port, seat, code, tui=False):
    client = Terminal(stack, executable, "connect-tui" if tui else "connect", port)
    initial = client.command(code)
    assert f"Seat {seat}" in initial, initial
    return client


def disconnect(client):
    client.process.stdin.write("quit\n")
    client.process.stdin.flush()
    assert client.process.wait(timeout=3) == 0


def reject(executable, port, code):
    attempt = subprocess.run(
        [executable, "connect", port],
        input=code + "\n",
        text=True,
        capture_output=True,
        timeout=3,
    )
    assert attempt.returncode == 1
    assert "Seat code rejected" in attempt.stderr
    assert "Your hand" not in attempt.stdout


def check_server(executable, directory):
    record = directory / "server.sudo"
    with ExitStack() as stack:
        port, codes = start_server(stack, executable, record)
        microsoft = connect(stack, executable, port, 1, codes[1])
        reject(executable, port, codes[1])
        reject(executable, port, "!" * 32)
        ibm = connect(stack, executable, port, 2, codes[2])
        assert microsoft.command("setup-microsoft A1 A2 A1 B1").startswith("OK.")
        ibm.command("view")
        assert ibm.command("setup-ibm D3 compiler").startswith("OK.")
        disconnect(ibm)

        resumed = connect(stack, executable, port, 2, codes[2], tui=True)
        assert "Seat 2 drew Firewall" in resumed.command("log")
        resumed.command("")
        assert "Seat 2 drew Firewall" not in microsoft.command("log")
        microsoft.command("view")
        assert microsoft.command("end").startswith("OK.")
        assert "History controls" in microsoft.command("undo")

    with ExitStack() as stack:
        port, restored_codes = start_server(stack, executable, record)
        assert restored_codes == codes
        microsoft = connect(stack, executable, port, 1, restored_codes[1])
        view = microsoft.command("view")
        assert "Phase: Run" in view and "Revision: 3" in view
        assert "Data Corruption" not in view
    if os.name == "posix":
        assert record.stat().st_mode & 0o077 == 0
        assert (directory / "server.sudo.seats").stat().st_mode & 0o077 == 0


def check_local(executable, directory):
    record = directory / "local.sudo"
    with ExitStack() as stack:
        terminal = Terminal(stack, executable, "--record", str(record), "local", "42")
        terminal.read()
        assert terminal.command("move A1 A2 1").startswith("OK.")
        assert terminal.command("undo").startswith("OK.")
        disconnect(terminal)

    with ExitStack() as stack:
        terminal = Terminal(stack, executable, "--record", str(record), "local", "999")
        assert "Revision: 2" in terminal.read()
        assert terminal.command("redo").startswith("OK.")
        assert "A2 Storage | 1 / 0" in terminal.command("board")
        competing = subprocess.run(
            [executable, "--record", str(record), "local", "42"],
            input="quit\n",
            text=True,
            capture_output=True,
            timeout=3,
        )
        assert competing.returncode == 1
        assert "match" in competing.stderr.lower()


if __name__ == "__main__":
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("executable", type=Path)
    executable = str(parser.parse_args().executable.resolve())
    with TemporaryDirectory(prefix="sudo-game-check-") as temp:
        directory = Path(temp)
        check_local(executable, directory)
        check_server(executable, directory)
    print("Local undo/redo and private connected seats survived a restart.")
