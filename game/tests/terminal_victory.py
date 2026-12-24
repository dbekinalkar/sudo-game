"""Replay one Standard match through the local and connected terminals."""

import argparse
from contextlib import ExitStack
from pathlib import Path
import re
import subprocess

SEED = "42"
ROUNDS = """
1 setup-microsoft A1 A2 A1 B1
2 setup-ibm D3 compiler
1 end|build license A2 A2|end|end
2 submit 8 move|end|end|job 1 D3|job 1 D3 C2 3|job 2 D3 C2 1|end|end
1 end|build license A3 A2 A2|issue 18 A3|build server B1 A3|end|end
2 submit 6 move|end|end|job 1 D3|job 1 C2 D3 1|job 2 D3 C2 1|job 3 D3 C2 1|end|end
1 end|build license B2 A2 A2 A3|issue 12 A3|build update B3 A3|end|end
2 submit 26 move|end|end|job 1 D3|job 1 C2 D3 1|job 2 D3 C2 1|job 3 D3 C2 1|job 4 C2 D3 1|end|end
1 end|build license B4 A2 A2 A3|issue 47 B4|build update B4 B2 B4|end|end
2 submit 22 move|end|end|job 1 D3|job 1 C2 D3 1|job 2 D3 C2 1|job 3 D3 C2 1|job 4 C2 D3 1|job 5 D3 C2 1|end|end
1 end|build license C1 A2 A2 A3 B2|issue 1 A3|build server C1 A3 B4|end|discard 36|end
2 submit 41 move|end|end|job 1 D3|job 1 C2 D3 2|job 2 D3 C2 1|job 3 D3 C2 1|job 4 C2 D3 1|job 5 D3 C2 1|job 6 D3 C2 1|end|end
1 end|build update D1 A2 A2 A3|build update D1 B2 B4 C1|issue 15 A2|end|discard 23|discard 39|end
2 submit 5 move|end|end|job 1 D3|job 1 C2 D3 2|job 2 D3 C2 1|job 3 D3 C2 1|job 4 C2 D3 1|job 5 D3 C2 1|job 6 D3 C2 1|job 7 C2 D3 1|end|end
1 end|build update D2 A2 A2 A2 A3
"""

THREE_SEAT_POINTS = """
1 setup-microsoft A1 A2 A1 B1
2 setup-gnu
3 setup-worm ranger F1
1 end|build license A2 A2|end|end
2 end|end|end|end
3 end|end|end
1 end|build license A3 A2 A2|end|end
2 end|end|end|end
3 end|end|end
1 end|build update B1 A2|build update B2 A2 A3|end|discard 22|discard 48|end
2 end|end|end|discard 45|end
3 end|end|discard 32|end
1 end|build update B3 A2 A2 A3|end|discard 8|discard 30|end
2 end|end|end|discard 35|end
3 end|end|discard 43|end
1 end|build update B4 A2 A2 A3|end|discard 38|discard 12|discard 151|end
2 end|end|end|discard 5|end
3 end|end|discard 39|end
1 end|build server B4 A2|build server C1 A2 A3|end|discard 46|discard 1|discard 37|end
2 end|end|end|discard 154|end
3 end|end|discard 6|end
1 end|build server C1 A2 A2 A3|end|discard 29|discard 153|discard 2|end
2 end|end|end|discard 27|end
3 end|end|discard 50|end
1 end|build server C2 A2 A2 A3|end|discard 28|discard 33|discard 17|end
2 end|end|end|discard 152|end
3 end|end|discard 20|end
1 end|build license C2 A2 A2 A3|end|discard 19|discard 11|discard 16|end
2 end|end|end|discard 18|end
3 end|end|discard 31|end
1 end|build update D1 A2 A2 A3 C2
"""

FOUR_SEAT_MONOPOLY = """
1 setup-microsoft A1 A2 A1 B1
3 setup-worm ranger F1
4 setup-virus D3 Compute
2 setup-gnu
1 end|build license A2 A2|end|end
3 end|end|end
4 end|end|end|end
2 end|end|end|end
1 end|build license A3 A2 A2|end|end
3 end|end|end
4 end|end|end|end
2 end|end|end|end
1 end|build update B1 A2|build update B2 A2 A3|end|discard 5|discard 21|end
3 end|end|discard 50|end
4 end|end|end|discard 28|end
2 end|end|end|discard 11|end
1 end|build update B3 A2 A2 A3|end|discard 44|discard 35|end
3 end|end|discard 47|end
4 end|end|end|discard 45|end
2 end|end|end|discard 38|end
1 end|build update B4 A2 A2 A3|activate-monopoly 154|end|discard 49|discard 27|end
3 end|end|discard 9|end
4 end|end|end|discard 39|end
2 end|end|end|discard 16|end
"""


class Terminal:
    def __init__(self, stack, executable, *args):
        self.process = stack.enter_context(
            subprocess.Popen(
                [executable, *args],
                stdin=subprocess.PIPE,
                stdout=subprocess.PIPE,
                text=True,
            )
        )
        stack.callback(self.process.terminate)

    def read(self):
        output = []
        previous = ""
        while True:
            char = self.process.stdout.read(1)
            if not char:
                raise RuntimeError("Terminal exited.\n" + "".join(output))
            if char == " " and previous == ">":
                return "".join(output[:-1])
            previous = char
            output.append(char)

    def command(self, command):
        self.process.stdin.write(command + "\n")
        self.process.stdin.flush()
        return self.read()


def replay(executable, local_mode, client_mode=None):
    tui = local_mode == "tui"

    def inspect(terminal, command):
        result = terminal.command(command)
        if not tui:
            return result
        terminal.command("")
        return result.removeprefix("\x1b[H\x1b[2J").removesuffix(
            "\nEnter to return\n"
        )

    with ExitStack() as stack:
        if client_mode:
            server = Terminal(stack, executable, "serve-standard", "0", SEED)
            address = server.process.stdout.readline().strip()
            assert address.startswith("Listening on "), address
            port = address.rsplit(":", 1)[1]
            terminals = {}
            for seat in ("1", "2"):
                terminal = Terminal(stack, executable, client_mode, port)
                first_screen = terminal.read()
                if tui:
                    assert "BOARD" in first_screen and "LOG  (your seat)" in first_screen
                    assert "COMMANDS" in first_screen
                terminals[seat] = terminal

            def select(seat):
                terminal = terminals[seat]
                terminal.command("" if tui else "view")
                return terminal

        else:
            terminal = Terminal(stack, executable, local_mode, SEED)
            terminal.read()

            def select(seat):
                terminal.command("seat " + seat)
                return terminal

        for row in ROUNDS.strip().splitlines():
            seat, stage = row.split(maxsplit=1)
            terminal = select(seat)
            for command in stage.split("|"):
                result = terminal.command(command)
                accepted = "\nOK.\n" in result if tui else result.startswith("OK.\n")
                assert accepted, (seat, command, result)

        logs = []
        for seat in ("1", "2"):
            terminal = select(seat)
            assert "Seat 1 won." in inspect(terminal, "view")
            assert "The match has a winner." in terminal.command("end")
            logs.append(inspect(terminal, "log"))
        assert "Seat 2 drew Firewall" not in logs[0]
        assert "Seat 2 drew Firewall" in logs[1]
        assert "Seat 1 drew Process Migration" in logs[0]
        assert "Seat 1 drew Process Migration" not in logs[1]
        return logs


def replay_multiplayer(executable, players, seed, rounds, connected=False):
    factions = "factions microsoft gnu worm" + (" virus" if players == 4 else "")
    with ExitStack() as stack:
        if connected:
            host = Terminal(stack, executable, "serve-setup", "0", seed)
            host.read()
            host.command(factions)
            host.process.stdin.write("start\n")
            host.process.stdin.flush()
            for line in host.process.stdout:
                if line.startswith("Listening on "):
                    port = line.strip().rsplit(":", 1)[1]
                    break
            else:
                raise AssertionError("Server exited before listening.")
            terminals = {}
            for seat in range(1, players + 1):
                terminal = Terminal(stack, executable, "connect-tui", port)
                assert f"Seat {seat} | SUDO lobby" in terminal.read()
                terminals[seat] = terminal
            for terminal in terminals.values():
                terminal.command("ready")
            assert "History controls belong to the host seat" in terminals[2].command("undo")

            def select(seat):
                terminal = terminals[seat]
                screen = terminal.command("")
                assert "BOARD" in screen and "COMMANDS" in screen
                return terminal

        else:
            local = Terminal(stack, executable, "setup", seed)
            local.read()
            local.command(factions)
            screen = local.command("start")
            assert "BOARD" in screen and "LOG  (your seat)" in screen

            def select(seat):
                local.command(f"seat {seat}")
                return local

        for index, row in enumerate(rounds.strip().splitlines()):
            seat, stage = row.split(maxsplit=1)
            terminal = select(int(seat))
            for command in stage.split("|"):
                response = terminal.command(command)
                assert "\nOK.\n" in response, (seat, command, response)
                if not connected and index == 2:
                    assert "\nOK.\n" in terminal.command("undo")
                    revision = re.compile(r"\bRev \d+\b")
                    assert revision.sub("Rev", terminal.command(command)) == revision.sub(
                        "Rev", response
                    )

        logs = []
        for seat in range(1, players + 1):
            terminal = select(seat)
            view = terminal.command("view")
            terminal.command("")
            assert "Seat 1 won." in view
            if players == 4:
                assert "Network Monopoly | Score marker removed" in view
            else:
                assert "Score (seat 1 / seat 2 / seat 3): 30 / 0 / 0" in view
            log = terminal.command("log")
            terminal.command("")
            assert f"Seat {seat} drew a card" not in log
            other = seat % players + 1
            assert f"Seat {other} drew a card" in log
            logs.append(log)
        return logs


if __name__ == "__main__":
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("executable", type=Path)
    options = parser.parse_args()
    executable = str(options.executable.resolve())
    local_logs = replay(executable, "standard")
    assert replay(executable, "standard", "connect") == local_logs
    assert replay(executable, "tui") == local_logs
    assert replay(executable, "tui", "connect-tui") == local_logs
    for players, seed, rounds in (
        (3, "53", THREE_SEAT_POINTS),
        (4, "56", FOUR_SEAT_MONOPOLY),
    ):
        logs = replay_multiplayer(executable, players, seed, rounds)
        assert replay_multiplayer(executable, players, seed, rounds, connected=True) == logs
    print("Local and connected terminals reproduced two-, three-, and four-seat victories.")
