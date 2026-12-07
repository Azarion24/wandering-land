# Wandering Land

[![CI](https://github.com/Azarion24/wandering-land/actions/workflows/ci.yml/badge.svg)](https://github.com/Azarion24/wandering-land/actions/workflows/ci.yml)
![C11](https://img.shields.io/badge/C-11-blue)
![raylib](https://img.shields.io/badge/raylib-5.x-black)
[![License: MIT](https://img.shields.io/badge/license-MIT-green)](LICENSE)

A dark 3D exploration game written in C with [raylib](https://www.raylib.com). You wander across a desert planet covered in dunes, where a ziggurat stands: a remnant of a civilization from the previous cycle. You can talk to **Waldemar**, the last witness of its destruction. His replies are generated live by an OpenAI model.

> The in-game dialogue is in Polish.

![Night over the dunes: the orb, torches and the two wisp NPCs](docs/screenshots/night-dunes.png)

![The ziggurat at night](docs/screenshots/ziggurat.png)

## Features

- **Procedural terrain**: dunes generated from a sum of sine waves, colored by height, rendered with a custom GLSL shader (directional sun, point lights, fog).
- **Real day/night cycle**: the sun position and moon phase are computed for Wrocław from the current date and time, including daylight saving time. Torches light up at night.
- **Two NPCs, both glowing wisps:**
  - one with a classic branching dialogue tree,
  - Waldemar, an energy anomaly you can chat with freely. He remembers facts about the player (e.g. your name), and the orb above him changes shape based on the emotions in your messages.
- **Chat UI with Polish characters**: UTF-8 input, word wrapping, scrolling.

## How it works

```
game.exe (C, raylib) ──HTTP──▶ gpt_server.py (127.0.0.1:8000) ──▶ OpenAI API
```

The game sends the player's message to a local Python server (`gpt_server.py`). The server adds the character prompt, the recent conversation and the player memory (`memory.txt`), queries the model, and returns a reply filtered to what the game font can draw. The game-side HTTP client (`gpt_client.c`) uses WinHTTP on a worker thread, so the game never freezes while waiting for a reply.

## Waldemar's memory

Waldemar has two kinds of memory:

| | Short-term | Long-term |
|---|---|---|
| What | the last 8 exchanges of the conversation | facts about the player |
| Where | in the server's memory | the `memory.txt` file |
| How long | until the conversation is reset or the game closes | across game sessions |

**Where the facts come from.** They are not extracted by the AI. A simple pattern matcher in `gpt_server.py` (`extract_facts`) looks for typical Polish phrases in your messages:

| You write… | `memory.txt` gets… |
|---|---|
| "mam na imię Mateusz" / "nazywam się…" (my name is…) | `Imie: mateusz` |
| "mieszkam we Wrocławiu" (I live in…) | `Miejsce: wroclawiu` |
| "jestem zmęczony" (I am…) | `Jestem: zmeczony` |
| "pracuję jako programista" (I work as…) | `Zawod: programista` |
| "lubię siłownię" / "nie lubię…" (I like / I don't like…) | `Lubi: silownie` / `Nie lubi: …` |
| "wolę…", "zawsze…", "zwykle…" (I prefer / always / usually…) | `Woli: …`, `Zawsze: …`, `Zwykle: …` |
| "moim celem jest…" (my goal is…) | `Cel: …` |

Facts are stored in lowercase, without Polish diacritics, up to 120 characters each.

**Overwriting.** Name, place, job, "I am" and goal hold a single value, so new information replaces the old one. Other facts (e.g. several things you like) accumulate, and duplicates are skipped.

**How Waldemar uses it.** Every request includes the whole long-term memory and the recent exchanges, so Waldemar can refer to what you told him earlier, even after a restart.

**Privacy.** `memory.txt` stays on your disk and is git-ignored, but its content is sent to OpenAI with every message.

**Reset.** Delete `memory.txt` to make Waldemar forget you.

## Requirements

Windows only for now.

- [MSYS2](https://www.msys2.org) with a compiler, make and raylib (in the *MSYS2 UCRT64* terminal):
  ```bash
  pacman -S mingw-w64-ucrt-x86_64-gcc mingw-w64-ucrt-x86_64-make mingw-w64-ucrt-x86_64-raylib
  ```
  with `C:\msys64\ucrt64\bin` added to `PATH`
- [CMake](https://cmake.org) 3.20+
- Python 3 with the OpenAI library:
  ```bash
  pip install -r requirements.txt
  ```
- An OpenAI API key: optional, needed only to talk to Waldemar

## Running

```bat
run.bat
```

The script builds the game, starts the GPT server in the background, launches the game, and stops the server when the game exits.

You can provide the API key in two ways:

1. copy `.env.example` to `.env` and set `OPENAI_API_KEY`, or
2. paste the key on the start screen when the game asks for it (or choose to play without it).

<img src="docs/screenshots/api-key-screen.png" alt="API key screen" width="480">

`.env` is git-ignored, so the key never ends up in the repository.

**Sound files** are not included. See [assets/audio/README.md](assets/audio/README.md). The game runs without them, just silently.

## Tests

The Python server has a pytest suite covering fact extraction, memory overwriting, prompt building and the HTTP endpoints:

```bash
pip install pytest
pytest
```

CI builds the game on Windows (MSYS2 UCRT64) and runs these tests on every push.

## Controls

| Key | Action |
|---|---|
| `W` `A` `S` `D` + mouse | walk and look around |
| `Space` | jump |
| `E` | talk to a nearby NPC |
| `↑` `↓` / `1`–`5` + `Enter` | pick a dialogue option |
| `Enter` | send a message to Waldemar |
| `PgUp` `PgDn` / `↑` `↓` | scroll the chat |
| `Esc` / `0` | close the dialogue |
| `Esc` | quit the game |

## Project structure

```
main.c          # game loop: camera, lighting, NPC dialogues, UI screens
terrain.c/h     # dune height field, terrain mesh, ziggurat
sky.c/h         # sun position, moon phase, Wrocław time zone with DST
text.c/h        # UI font with Polish letters, word wrapping, chat helpers
npc.c/h         # wisp rendering, orb reactions to the player's emotions
shader.c/h      # GLSL scene shader (sun, point lights, fog)
util.h          # small math helpers
gpt_client.c/h  # non-blocking HTTP client (WinHTTP) for the GPT server
gpt_server.py   # local server: character prompt, history, memory, OpenAI
run.bat         # build + run the game together with the server
tests/          # pytest tests for gpt_server.py
assets/audio/   # put the .ogg files here (see the README in that folder)
```

## License

Code: [MIT](LICENSE).
