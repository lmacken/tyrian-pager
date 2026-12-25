# The tests

`tests/run` answers one question without a Pager: does Tyrian still work? It takes about a
minute, longer when everything has to be built first.

    tools/get-data          # once: the game's data, into data/
    tests/setup             # once: the compiler and a container (podman or docker)
    tests/run               # everything
    tests/run demos sound   # some of it
    NEW_GOLDEN=1 tests/run demos    # how the demos go now is right from now on

It ends with status 0 when all is well, 1 when something is not, and 2 when the tests could
not run at all, for want of the data, the compiler or the container. That is not a pass.

`tests/run` goes into the container by itself. With `--here` it uses this machine's own
`gcc`, `make`, `python3`, `shellcheck` and `qemu-mipsel`.

## On GitHub

`.github/workflows/tests.yml` runs all of it for every push to `main` and for pull requests.
The game's data and its pictures never leave the runner; of a failed run it keeps what the
game printed.

## How a run works

The game is built with a second backend, `engine/pager/pager_headless.c`, in place of the
Pager's hardware. It has no panel, buttons or buzzer, and a clock of its own, so a run is
the same run every time, however slow the emulator is. What comes out of a run is
a hash of every so many pictures, and where the game was then.

There are three builds of that: for this machine, the same with the address and undefined
behaviour sanitizers, and for the Pager's processor, which runs in qemu.

## What is tested

| | |
|---|---|
| `demos` | the game's five demos go as they always did (`golden`), and the program for the Pager plays the first 45 seconds of each exactly like the one for this machine |
| `menus` | buttons lead through the title, the shop, saving, loading, a flight and its menu; the motor taps for the shield and buzzes for the armor. With the sanitizers |
| `levels` | a pilot that cannot die flies through the four episodes, in three runs. It leaves a level after a while, so most bosses and ends of levels are not seen. With the sanitizers |
| `sound` | in each of the four music modes there is music (or none, with it off) and there are effects, and the limiter at the end has little to do |
| `package` | the zip that `tools/package` makes has the program, the licences and `get-data` in it and nothing else, above all not the game's data |
| `device` | that very program, in the emulator, with files for its panel and motor: it draws, and stops when it is told to |
| `scripts`, `docs` | shellcheck on the shell scripts; what the two READMEs link to is there |

What only a Pager can tell: how fast it is, how it sounds, and how the buttons feel.
