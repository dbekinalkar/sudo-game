"""Replay one Standard match through the local and connected terminals."""

import argparse
from contextlib import ExitStack
from pathlib import Path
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


if __name__ == "__main__":
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("executable", type=Path)
    options = parser.parse_args()
    executable = str(options.executable.resolve())
    local_logs = replay(executable, "standard")
    assert replay(executable, "standard", "connect") == local_logs
    assert replay(executable, "tui") == local_logs
    assert replay(executable, "tui", "connect-tui") == local_logs
    print("Both local and connected terminal interfaces reproduced the victory and seat logs.")
