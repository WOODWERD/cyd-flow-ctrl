# Claude Ctrl changelog

Claude Ctrl is built from this repo beside Flow Ctrl (`src/claude_ctrl.cpp`, builds `claude-cyd2usb-mac` and `claude-cyd2usb-win`).
Unofficial. Not affiliated with Anthropic.

## x0.1.2 — 2026-12-02
First public beta, with a PC build. Both builds compile and run in the simulator; neither has been tried on a board yet. Expect rough edges.

- New build `claude-cyd2usb-win` for a Windows PC. App talk key `Ctrl+D`, terminal talk key `Alt+K`,
  Send now `Ctrl+Enter`; the face and About page say Ctrl, Alt, Enter and PC.
- `Ctrl+D` is assumed from the Mac's `Cmd+D` and still has to be checked against the Windows app's
  own shortcut list.
- The Mac build is unchanged apart from the version number.

## x0.1.1 — 2026-12-01
Restyled. Compiles and runs in the simulator; not yet flashed to a board.

- Round corners, as Flow Ctrl: 12 px on buttons, a full pill for Talk, and the switch is a lozenge with a knob.
- Claude's orange (`#D97757`) is the accent: the mark beside the name, Talk's edge, a touch, and a solid
  orange Talk while Claude is listening. It replaces the gold mark and the cream fill.
- In landscape the long Talk hints take two lines so they clear the words.

## x0.1.0 — 2026-12-01
First build. Compiles and runs in the simulator; not yet flashed to a board.

- A switch on the face chooses which Claude the board drives: **App** (the Claude desktop app) or
  **Terminal** (Claude Code). The choice is remembered through power-off and updates.
- **Talk.** App: a tap sends `Cmd+D` (Toggle dictation), a second tap stops. Terminal: the talk chord is
  held while your finger is down. The chord is a stand-in, `Opt+K`, to be settled at the bench.
- **Stop** sends Esc and reads Cancel while the app is listening. **Send** sends Return.
  **Send now** sends `Cmd+Return` in the app (not confirmed yet) and `Ctrl+Return` in the terminal.
- While listening, the switch, Send and Send now are off. A long press on Talk resets the board's
  state without sending a key.
- Pairs as a Bluetooth keyboard named **Claude Ctrl**, so it can sit beside a Flow Ctrl.
- About (long-press the name): version, both talk keys, the Bluetooth address, Portrait, Flip, Forget pairing.
- The face follows WOODWERD Digital: Dark, square (changed in x0.1.1), 80 px rows, 64 px targets. Inter at weight 500 and
  JetBrains Mono, made by the new `tools/make_fonts.py`. `-DTHEME_LIGHT` builds the Light face.
- `tools/sim/run_claude.sh` renders every screen on the desktop, Dark and Light.
- Flow Ctrl is unchanged. Its build now leaves `claude_ctrl.cpp` out, and `ble_kbd.h` gains two key codes.
