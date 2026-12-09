# Chess-Engine

A UCI chess engine written in C++20.

## Building

```
mingw32-make          # Windows (MSYS2 UCRT64 / Git Bash)
make                  # Linux
```

This produces `engine.exe`. `mingw32-make debug` builds `engine-debug.exe` with assertions enabled.

## Commands

Besides the standard UCI commands, the engine understands:

| Command | Description |
|---|---|
| `bench [depth]` | Searches a fixed set of positions and prints `<nodes> nodes <nps> nps` |
| `perft <depth>` | Node count per root move for the current position |
| `perftsuite [file]` | Runs the perft suite (default `tests/perft.epd`) |
| `d` | Prints the board, FEN and hash key |
| `eval` | Static evaluation of the current position |

## Features

- Bitboards with magic move generation, fully legal move generator
- Negamax alpha-beta with iterative deepening and quiescence search
- Transposition table
- Tapered evaluation with PeSTO piece-square tables
- Repetition, 50-move and insufficient material detection
