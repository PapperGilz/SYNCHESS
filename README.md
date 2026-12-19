# ♟️ SYNCHESS — 16-Bit Simultaneous Tactical Chess

![Platform](https://shields.io)
![Language](https://shields.io)
![License](https://shields.io)

**SYNCHESS** is a retro-styled simultaneous-turn tactical chess game written in pure C using native Win32 GDI, Winsock2, and procedural PCM audio synthesis.
<img width="778" height="629" alt="SYNCHESS" src="https://github.com/user-attachments/assets/097bd35e-19a9-4114-a867-aa4c9749a132" />


Unlike classical turn-based chess, **both players plan and execute their moves simultaneously** on the same tick — leading to mid-board collisions, trajectory interceptions, and mind-game predictions.

---

## ✨ Key Features

- **Simultaneous Turn Resolution:** Both Blue and Red move at the exact same time.
  - **Same-Square & Path Collisions:** When opposing pieces collide on a square or cross paths, the heavier piece survives (`King > Queen > Rook > Bishop > Knight > Pawn`); equal-weight pieces mutually annihilate (`*`).
  - **En Passant, Castling & Promotion:** Full chess rules adapted for simultaneous resolution, including discovered checks and simultaneous checks.
- **3 Game Modes:**
  - **1P vs AI:** Features a 2-Ply Simultaneous Maximin Tactical Engine (`TACTICAL` & `CASUAL` difficulties) that evaluates opponent counter-moves, interceptions, and endgame mop-up.
  - **2P Hot-Seat:** Local pass-and-play mode on a single PC with hidden move selection.
  - **2P Network (Direct IP):** Peer-to-peer LAN / Direct IP multiplayer over TCP (`Winsock2`).
- **Modular External Piece Sets (`sets/*.set`):**
  - Includes **6 pixel-art piece styles** out of the box (`CLASSIC 8-BIT`, `HEEFFER 16-BIT`, `ROYAL CROWN`, `CYBER RUNES`, `GOTHIC SPIRE`, `PIXEL CHIBI`).
  - Drop any custom `.set` file into the `sets/` folder to add new piece designs without recompiling.
- **Custom Visuals & Procedural Chiptune Audio:**
  - 10 side color palettes (including `WHITE VS BLACK`, `SNOW VS SLATE`, `COBALT VS CRIMSON`) and 6 board themes.
  - Built-in 16-bit procedural ambient soundtrack (`Music by K.RAMP`) and retro SFX with instant mute toggle.
- **Full Match Notation & Time-Travel Review:**
  - Simultaneous algebraic notation (`1.e2-e4/c7-c5`), clickable move history jump, undo (`Z`), and one-click clipboard export.

---

## 🚀 Quick Start (Players)

1. Download **`SYNCHESS-v1.0-win64.zip`** from the [Releases](https://github.comPapperGilz/SYNCHESS/releases) page.
2. Extract the archive (keep `SYNCHESS.exe` and the `sets/` folder together).
3. Run **`SYNCHESS.exe`**.

### Controls
- **Left Click:** Select piece / destination square / UI buttons
- **Right Click** or **`Z`:** Undo last turn (1P & Hot-Seat)
- **`M`:** Toggle background music ON/OFF
- **`ESC`:** Return to Main Menu

---

## 🛠️ Building from Source (Windows / MinGW-w64)

No external libraries or frameworks are required — only standard Windows API headers (`windows.h`, `winsock2.h`, `winmm.h`).

```bat
windres assets/synchess.rc -O coff -o synchess_res.o
gcc src/sync_chess.c synchess_res.o -o SYNCHESS.exe -mwindows -lws2_32 -lwinmm -O2 -s
```
Or simply run `build.bat`.

---

## 🎨 Creating Custom Piece Sets (`.set`)

Create a text file inside `sets/` (e.g. `sets/my_set.set`):
1. First non-comment line: Display name (e.g., `MY CUSTOM SET`).
2. Followed by 6 blocks of `16x16` ASCII art (`PAWN`, `KNIGHT`, `BISHOP`, `ROOK`, `QUEEN`, `KING`) using:
   - `.` transparent
   - `O` dark outline
   - `H` highlight
   - `X` main body color
   - `S` shadow

---

## 👤 Credits

- **Game Design, Engine & Pixel Art:** Papper
- **Music:** K.Ramp
(2026)
