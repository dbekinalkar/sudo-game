"""Check match records and reconnectable roles through the native clients."""

import argparse
from contextlib import ExitStack
import os
from pathlib import Path
import re
import subprocess
from tempfile import TemporaryDirectory

from terminal_victory import Terminal


def start_server(stack, executable, record, players=2, mode="serve-standard"):
    server = Terminal(stack, executable, "--record", str(record), mode, "0", "42")
    address = server.process.stdout.readline().strip()
    assert address.startswith("Listening on "), address
    port = address.rsplit(":", 1)[1]
    codes = {}
    for seat in range(1, players + 1):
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


def check_setup(executable, directory):
    configured = directory / "configured.sudo"
    command = [executable, "--record", str(configured), "setup"]
    choices = (
        "rules advanced\ndeck automation\nmap firewall\nopponent gnu\n"
        "seed 4242\nlandmarks 1\n"
    )
    setup = subprocess.run(
        command,
        input="deck unknown\nlandmarks 1\nstart\n" + choices + "start\nquit\n",
        text=True,
        capture_output=True,
        timeout=3,
        check=True,
    )
    assert "Invalid setup choice" in setup.stdout
    assert "Choose rules advanced or landmarks 0" in setup.stdout
    assert "automation deck" in setup.stdout.lower()

    flagged = directory / "flagged.sudo"
    subprocess.run(
        [
            executable, "--record", str(flagged), "--landmarks", "1",
            "--deck", "automation", "--map", "firewall", "gnu", "4242",
        ],
        input="quit\n",
        text=True,
        capture_output=True,
        timeout=3,
        check=True,
    )
    assert configured.read_bytes() == flagged.read_bytes()
    resumed = subprocess.run(
        command,
        input="quit\n",
        text=True,
        capture_output=True,
        timeout=3,
        check=True,
    )
    assert "SUDO match setup" not in resumed.stdout
    assert configured.read_bytes() == flagged.read_bytes()

    hosted = directory / "hosted-setup.sudo"
    with ExitStack() as stack:
        server = Terminal(stack, executable, "--record", str(hosted), "serve-setup", "0")
        assert "SUDO match setup" in server.read()
        server.process.stdin.write(choices + "start\n")
        server.process.stdin.flush()
        for line in server.process.stdout:
            if "Listening on " in line:
                port = line.strip().rsplit(":", 1)[1]
                break
        else:
            raise AssertionError("Configured server exited before listening.")
        seat_code = server.process.stdout.readline().strip()
        assert seat_code.startswith("Seat 1 code: ")
        second_code = server.process.stdout.readline().strip()
        assert second_code.startswith("Seat 2 code: ")
        assert hosted.read_bytes() == flagged.read_bytes()
        client = connect(stack, executable, port, 1, seat_code.rsplit(" ", 1)[1])
        lobby = client.command("view")
        assert "Seat 2 | Open" in lobby
        assert "automation deck" in lobby.lower()
        assert "Your hand" not in lobby
        assert "Seat 1 | Ready" in client.command("ready")
        second = connect(stack, executable, port, 2, second_code.rsplit(" ", 1)[1])
        assert "Seat 2 | Connected" in second.command("view")
        assert "Both seats are ready" in second.command("ready")
        game_view = client.command("view")
        assert "SUDO lobby" not in game_view and "landmark" in game_view.lower()


def check_four_seats(executable, directory):
    record = directory / "four-seats.sudo"
    setup = subprocess.run(
        [executable, "--record", str(record), "setup"],
        input="players 4\nfactions gnu microsoft ibm virus\nseed 53\nstart\nquit\n",
        text=True,
        capture_output=True,
        timeout=3,
        check=True,
    )
    assert "Reach 22 (recommended 21+)" in setup.stdout
    with ExitStack() as stack:
        port, codes = start_server(stack, executable, record, 4, "serve-setup")
        clients = {
            seat: connect(stack, executable, port, seat, codes[seat])
            for seat in range(1, 5)
        }
        assert "4 players | GNU / Microsoft / IBM / Virus" in clients[1].command("view")
        for seat in range(1, 4):
            lobby = clients[seat].command("ready")
            assert f"Seat {seat} | Ready" in lobby
            assert "Your hand" not in lobby
        game = clients[4].command("ready")
        assert "All seats are ready" in game
        assert "Score (seat 1 / seat 2 / seat 3 / seat 4): 0 / 0 / 0 / 0" in game
        first = int(re.search(r"Turn: seat ([1-4])", game)[1])
        clients[first].command("view")
        placements = {
            1: "setup-gnu",
            2: "setup-microsoft A1 A2 A1 B1",
            3: "setup-ibm D3 compiler",
            4: "setup-virus A3 Compute",
        }
        assert clients[first].command(placements[first]).startswith("OK.")
        fourth_log = clients[4].command("log")
        assert "Seat 4 drew a card" not in fourth_log
        assert "Seat 3 drew a card" in fourth_log
        assert "Seat 4 drew a card" in clients[3].command("log")
        assert "History controls" in clients[4].command("undo")

    with ExitStack() as stack:
        port, restored_codes = start_server(stack, executable, record, 4, "serve-setup")
        assert restored_codes == codes
        fourth = connect(stack, executable, port, 4, restored_codes[4], tui=True)
        screen = fourth.command("")
        assert "BOARD" in screen and "LOG  (your seat)" in screen and "COMMANDS" in screen
        assert "Score 0/0/0/0" in screen
        assert "Rev 1" in screen
        assert fourth_log.strip() in fourth.command("log")


def check_advanced_draft(executable, directory):
    draft = directory / "advanced-draft.sudo"
    setup = subprocess.run(
        [executable, "--record", str(draft), "setup"],
        input="draft 4 gnu virus worm\ndraft 3\nseed 73\nstart\nview\n\nquit\n",
        text=True,
        capture_output=True,
        timeout=3,
        check=True,
    )
    assert "Draft pools need a militant" in setup.stdout
    assert "3 players | Draft eligible Microsoft IBM GNU Worm Virus" in setup.stdout
    assert "chooses with draft FACTION" in setup.stdout
    assert "Hands: 5, 5, 5" in setup.stdout


def check_combat_reconnect(executable, directory):
    record = directory / "combat.sudo"
    subprocess.run(
        [executable, "--record", str(record), "setup", "278"],
        input="factions virus microsoft ibm worm\nstart\nquit\n",
        text=True,
        capture_output=True,
        timeout=3,
        check=True,
    )
    with ExitStack() as stack:
        port, codes = start_server(stack, executable, record, 4)
        clients = {
            seat: connect(stack, executable, port, seat, codes[seat])
            for seat in range(1, 5)
        }
        for seat, command in (
            (3, "setup-ibm D3 strike"),
            (4, "setup-worm ranger F1"),
            (2, "setup-microsoft A1 A2 A1 B1"),
            (1, "setup-virus D1 Compute"),
            (3, "submit 152 battle"),
            (3, "end"),
            (3, "end"),
            (3, "job 1 D3 D2 3"),
            (3, "target 1 job 1 D2"),
            (1, "interrupt 2"),
        ):
            clients[seat].command("view")
            assert clients[seat].command(command).startswith("OK."), (seat, command)
        pending = clients[3].command("view")
        assert "Battle at D2 | Waiting for seat 3" in pending
        assert "Seat 3 drew a card" in clients[4].command("log")

    with ExitStack() as stack:
        port, restored = start_server(stack, executable, record, 4)
        assert restored == codes
        ibm = connect(stack, executable, port, 3, restored[3], tui=True)
        view = ibm.command("view")
        ibm.command("")
        assert pending in view
        bystander = connect(stack, executable, port, 4, restored[4])
        assert "designated seat" in bystander.command("pass")
        assert "Seat 3 drew a card" in bystander.command("log")
        assert "History controls" in ibm.command("undo")
        assert "\nOK.\n" in ibm.command("pass")
        assert "Battle at D2 | Waiting for seat" not in bystander.command("view")


def check_private_keeps(executable, directory):
    record = directory / "starting-hands.sudo"
    subprocess.run(
        [executable, "--record", str(record), "setup", "56"],
        input="factions microsoft gnu worm virus\nrules advanced\nstart\nquit\n",
        text=True,
        capture_output=True,
        timeout=3,
        check=True,
    )

    def hand(view):
        section = view.split("Your hand:\n", 1)[1]
        return re.findall(r"^  (\d+)  ", section, re.MULTILINE)

    with ExitStack() as stack:
        port, codes = start_server(stack, executable, record, 4)
        clients = {
            seat: connect(stack, executable, port, seat, codes[seat])
            for seat in range(1, 5)
        }
        for seat, command in (
            (1, "setup-microsoft A1 A2 A1 B1"),
            (3, "setup-worm ranger F1"),
            (4, "setup-virus D3 Compute"),
            (2, "setup-gnu"),
        ):
            clients[seat].command("view")
            assert clients[seat].command(command).startswith("OK.")
        virus_hand = hand(clients[4].command("view"))
        observer_hand = hand(clients[2].command("view"))
        assert len(virus_hand) == len(observer_hand) == 5
        assert not set(virus_hand) & set(observer_hand)
        keep = virus_hand[:3]
        assert clients[4].command("keep " + " ".join(keep)).startswith("OK.")

    with ExitStack() as stack:
        port, restored = start_server(stack, executable, record, 4)
        assert restored == codes
        virus = connect(stack, executable, port, 4, restored[4])
        observer = connect(stack, executable, port, 2, restored[2])
        assert hand(virus.command("view")) == keep
        assert hand(observer.command("view")) == observer_hand
        log = observer.command("log")
        assert "Seat 4 drew a card" in log
        assert "Seat 4 selected a starting hand" in log


if __name__ == "__main__":
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("executable", type=Path)
    executable = str(parser.parse_args().executable.resolve())
    with TemporaryDirectory(prefix="sudo-game-check-") as temp:
        directory = Path(temp)
        check_local(executable, directory)
        check_server(executable, directory)
        check_setup(executable, directory)
        check_four_seats(executable, directory)
        check_advanced_draft(executable, directory)
        check_combat_reconnect(executable, directory)
        check_private_keeps(executable, directory)
    print("Setup matched launch flags. Local history and private seats survived a restart.")
