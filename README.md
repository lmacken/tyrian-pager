<div align="center">

# 🚀 Tyrian for the WiFi Pineapple Pager 🍍

**The 1995 shoot 'em up, full speed, in your pocket. With its music. On a buzzer.** 🎶

<img src="img/hero.gif" width="640" alt="Tyrian on a WiFi Pineapple Pager: the title, then a zeppelin over water, gun towers, giant bugs, hot dogs over a waterfall, a boss over lava, and a pipe works full of explosions">

**[🚀 Get playing](#-get-playing)** ·
**[🎮 Buttons](#-buttons)** ·
**[💡 Tips](#-tips)** ·
**[🎵 The music](#-music-on-a-buzzer)** ·
**[🧠 How it works](#-how-it-works)** ·
**[🧪 Tests](#-tests)**

[![tests](https://github.com/lmacken/tyrian-pager/actions/workflows/tests.yml/badge.svg)](https://github.com/lmacken/tyrian-pager/actions/workflows/tests.yml)

</div>

Tyrian (1995) on the Hak5 WiFi Pineapple Pager:
[OpenTyrian](https://github.com/opentyrian/opentyrian), with a new layer underneath that
speaks to the Pager's screen, buttons, buzzer and motor. The game has been **freeware**
since 2004, so there is nothing to buy: download it, copy it over USB, and fly.

## 💥 What you get

- ⚡ **Full speed.** 34.8 frames a second, measured on a Pager. That is as fast as the
  game itself goes, and the processor is three quarters idle
- 🖥️ **Every pixel as it was drawn**: 320×200, one to one, no scaling, no smearing
- 🎵 **The soundtrack**, all 41 songs, squeezed through a piezo buzzer
- 💥 **Sound effects** on top of it, and the voices too
- 📳 **It shakes when you are hit**: a tap for the shield, a buzz for the armor
- 🌍 **The whole game**: four episodes, the shop, the data cubes, the secrets
- 💾 **Saved games**, with a name ready so that you need not spell one with a D-pad
- 🎄 **Christmas**, every December

## 🎬 In action

| | |
|:---:|:---:|
| ![A grey zeppelin with a red face flies over a harbour, firing](img/zeppelins.gif)<br>🎈 Zeppelins with faces | ![Twin lasers and homing missiles against a big machine over lava, lit by a cone of light](img/boss.gif)<br>🔥 Lights on, boss |
| ![A dense formation of robots between pipes is blown up by missiles and blue shots](img/gryphon.gif)<br>🏭 Industrial accident | ![Hot dogs and bananas are fired at tanks and turrets beside a waterfall](img/hotdogs.gif)<br>🌭 Yes, those are hot dogs |
| ![Huge red and blue bugs fly at a ship that spits fireballs](img/bugs.gif)<br>🐛 Pest control | ![Missiles with smoke trails fly between asteroids and mines](img/mines.gif)<br>💣 Mind the mines |
| ![The shop: each gun fires in a window while it is chosen, and its power goes up](img/shop.gif)<br>🛒 Try before you buy | ![Snow falls on the question whether to activate Christmas](img/christmas.gif)<br>🎄 It detects Christmas |

These come from the port itself, dot for dot and at its real speed. A program was flying,
and some of its ships had guns, armor and money that you will have to earn.

## 🚀 Get playing

**You need** a computer with `curl`, `unzip` and `python3` (Linux, a Mac, or Windows with
WSL), and on the Pager firmware 2.1.0 or later.

### 1️⃣ Get it 📥

```bash
curl -LO https://github.com/lmacken/tyrian-pager/releases/latest/download/tyrian-pager.zip
unzip -o tyrian-pager.zip
tyrian/get-data tyrian/data      # the game's data, freeware, from the web
```

### 2️⃣ Copy it to the Pager 🔌

Connect the Pager by USB, then:

```bash
ssh root@172.16.52.1 mkdir -p /root/payloads/user/games
scp -O -r tyrian root@172.16.52.1:/root/payloads/user/games/
```

The same again updates it later. Your saved games stay.

### 3️⃣ Fly 🕹️

On the Pager: **Payloads → Games → Tyrian**, and press any button.

### 🔨 Or build it yourself

With `git` and [Podman](https://podman.io) or Docker on Linux (or WSL) as well:

```bash
git clone https://github.com/lmacken/tyrian-pager
cd tyrian-pager
tools/get-data      # the game's data, into data/
tools/package       # the program and the data, into build/package/tyrian/
```

☕ The first time, this downloads OpenWrt's compiler: 700 MB. Then copy
`build/package/tyrian` to the Pager as above.

## 🎮 Buttons

![What every button does](img/buttons.svg)

| | Press | To |
|:---:|---|---|
| 🛸 | D-pad | fly |
| 🔫 | 🔴 Red, held | fire both guns, and every sidekick that needs no ammunition |
| 🤖 | 🟢 Green | fire the sidekicks that do |
| 🔀 | ⚡ Power, tapped | the rear gun's other way of firing |
| ⏸️ | ⚡ Power, held | menu and pause: volume, detail, speed, quit |

In menus, the D-pad chooses, 🟢 is **OK** and 🔴 is **back**. For a name, up and down change
the letter, right goes on, left takes one back.

A USB keyboard works too, if it is plugged in before the start.

## 💡 Tips

- 🛒 **In the shop, left and right change a gun's power.** More power for a good gun often
  beats a new one.
- 🔋 **Watch the yellow bar.** Guns and shield live off the same generator. If it runs
  empty while you fire, buy a better one before you buy a bigger gun.
- 🔀 **Tap Power** when enemies come from behind or the side: many rear guns have a second
  way of firing.
- 🟢 **Green for the good stuff.** Sidekicks with ammunition wait for you to press it.
- 📖 **Read the data cubes** (Game Menu → Data). The story is in there, and so are hints.
- 🎧 **Just want the tunes?** Setup → Jukebox plays them all.
- 🤫 **On the train?** Setup → Sound turns the music, the volume and the vibration down
  or off.
- 🎄 **Not feeling festive?** Say no: it asks each time in December, and in no other month.
- ⏱️ **How fast is it?** Put an empty file called `fpslog` in the game's folder on the
  Pager. After you quit, `fps.log` is next to it.

## 🎵 Music on a buzzer

The Pager has no speaker. It has a piezo buzzer, made to go *beep*, which hardly plays
anything below 1000 Hz. Tyrian's music was made for the Sound Blaster's OPL2 chip, bass
line and all. To get from one to the other, on every song and as it plays:

1. 🎹 The OPL2 chip is **computed in full**, by DOSBox's emulation of it.
2. ✂️ What the buzzer cannot play is **cut away**, so that no loudness is wasted on it.
3. 📈 The rest is **driven hard**, by an amount fitted to each of the 41 songs: the
   quietest needs five times as much as the loudest.
4. 🥁 The **drums are swapped** for ones that a buzzer can play. The songs themselves say
   which drum is which.
5. 🎚️ When something explodes, the music **makes room** for it, and half as much for a voice.

Hi-fi it is not, but for a thing made to beep it sounds pretty good. Setup → Sound → Music
also has plain beeps, beeps with drums, and off.

## 🧠 How it works

The Pager is a small machine: a 580 MHz MIPS processor without floating point, and a
screen that is mounted sideways behind a slow bus.

| | |
|---|---|
| 🎮 **The game** | [OpenTyrian](https://github.com/opentyrian/opentyrian), the open source port of Tyrian by its Development Team, nearly untouched: [`engine/UPSTREAM`](engine/UPSTREAM) lists what was changed. |
| 🧩 **In place of SDL** | A few hundred lines with the few functions of it that the game calls, in [`engine/pager/`](engine/pager). |
| 🖥️ **The screen** | A whole picture takes 38 ms to send, but the game makes one every 28.7. So only the rows that the game uses are sent, in 27 ms, by a second thread while the game goes on. |
| 🎵 **The sound chip** | DOSBox's OPL2 by way of [Chocolate Doom](https://github.com/chocolate-doom/chocolate-doom), as in the [DOOM port](https://github.com/lmacken/doom-pager) for the Pager, where the buzzer was measured. |

**Why isn't the picture wider?** The panel has 480×222 pixels and the game 320×200. One to
one, it fits with a black border. Stretched by 1.11 to fill the height, some pixels would
come out twice as big as others, and you would not see any more of the level.

## 🧪 Tests

Every push to `main` is tested on GitHub, without a Pager:

- 📼 **The game's own five demos** are played by the Pager's code, in an emulator of its
  processor, and have to look the same as on a PC.
- 🤖 **A pilot that aims and dodges** flies through the levels of all four episodes while the
  compiler's memory checkers watch.
- 🛒 **Buttons** lead through the menus, the shop, saving and a flight, and the motor has to
  shake at the right moments.
- 🎵 **Music and effects** are both there, in every mode, and do not drown each other.
- 📦 **The package** has the program and the licences in it, and none of the game's data.

To run them yourself:

```bash
tools/get-data
tests/setup         # once: the compiler and a container
tests/run           # about a minute
```

[tests/README.md](tests/README.md) says more.

## 🚧 Not done yet

- 👥 **Two players** need a second set of buttons, so that entry in the menu is grey, and so
  is the network game.
- 👾 **Nobody has finished the game on a Pager yet**, as far as we know, and the tests do not
  see every boss either. If you get there, or if something breaks on the way, please open
  an issue!

## 🔧 Hacking on it

| | |
|---|---|
| 🎮 `engine/src/` | OpenTyrian |
| 📟 `engine/pager/` | everything that is the Pager's: screen, buttons, music, sound, motor |
| 📦 `payloads/` | the payload |
| 🛠️ `tools/` | getting the data, packaging |
| 🧪 `tests/` | the tests |

`engine/Makefile.pager` also builds the game for your own computer and without a screen:
it then takes its buttons from the command line, or flies by itself, and writes pictures to
files. That is how the scenes above were made.
[`pager_headless.c`](engine/pager/pager_headless.c) lists the options.

**More for your Pager:** [DOOM](https://github.com/lmacken/doom-pager),
[Duke Nukem 3D](https://github.com/lmacken/duke-pager) and
[Redneck Rampage](https://github.com/lmacken/redneck-pager).

## 📜 Licence

- **The program**, with the tests and the tools: GNU GPL, [version 2](engine/COPYING) or
  later. What you build is yours to pass on, under the same terms.
- **The game's data** is not in this repository. Tyrian was developed by Eclipse Software
  and published by Epic MegaGames. In 2004, Jason Emery released it as freeware: *"Feel free
  to play it all you want and share it with friends."*
- **The pictures of the game** in `img/` are here to show what this is, and are not under
  the GPL.

[LICENSE.txt](LICENSE.txt) says where each licence is, and [NOTICE.txt](NOTICE.txt) names
everybody whose work is in this.

Made by a fan, for nothing. Tyrian and WiFi Pineapple are trademarks of their owners, who
have nothing to do with it. 🍍
