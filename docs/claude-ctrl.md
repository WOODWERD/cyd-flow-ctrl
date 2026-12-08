# Claude Ctrl

**Beta x0.1.2.** A talk button for Claude on the same Cheap Yellow Display that Flow Ctrl uses.
The board pairs with your computer as a Bluetooth keyboard named "Claude Ctrl" and sends Claude's own
keys. It is a separate firmware from Flow Ctrl: a board runs one or the other.

!!! warning "Beta, not yet run on a board"
    Both builds compile and run in the simulator. Neither has been tried on hardware yet, so expect
    rough edges. The open points are listed [below](#known-open-points).

Unofficial. Not affiliated with, endorsed by or sponsored by Anthropic.

![Claude Ctrl in landscape: ready for the app, listening, and ready for the terminal](claude-ctrl-screens.png)

## What it does

A switch on the face chooses which Claude the board drives. The choice is kept through power-off.

- **App** is the Claude desktop app. Tap **Talk** to start dictation and tap again to stop.
- **Terminal** is Claude Code in a terminal. Hold **Talk** while you speak and let go to finish.

| Button | PC build | Mac build |
|---|---|---|
| Talk, App | `Ctrl+D`, tap and tap again | `Cmd+D`, tap and tap again |
| Talk, Terminal | `Alt+K`, held | `Opt+K`, held |
| Stop | `Esc` | `Esc` |
| Send | `Enter` | `Return` |
| Send now | `Ctrl+Enter` | `Cmd+Return` in the app, `Ctrl+Return` in a terminal |

The board cannot see Claude. "Listening" on the screen is what the board believes. If the two fall
out of step, press and hold **Talk** while it says Listening: the board resets and sends no key.

## Get it

Download the file for your computer from the
[beta release on GitHub](https://github.com/WOODWERD/cyd-flow-ctrl/releases/tag/claude-ctrl-x0.1.2).

| File | For |
|---|---|
| `claude-ctrl-x0.1.2-pc.bin` | A Windows PC. A new board, or one running something else. |
| `claude-ctrl-x0.1.2-mac.bin` | A Mac. A new board, or one running something else. |
| `claude-ctrl-x0.1.2-pc-update.bin`, `-mac-update.bin` | A board already running Claude Ctrl. Keeps the pairing. |

The files are for the **USB-C / 2-USB** Cheap Yellow Display (ESP32-2432S028R, ST7789 panel).

## Load it

1. Open [ESP Ctrl](https://woodwerd.github.io/esp-ctrl/) in Chrome or Edge.
2. Plug the board in with a USB data cable and connect.
3. Drop the `.bin` file in and click **Write flash**. ESP Ctrl places it at the right address.
4. When it restarts, the Monitor shows a line such as `Claude Ctrl x0.1.2 (PC build)`.

!!! warning "This replaces what is on the board"
    A full file (`-pc.bin` or `-mac.bin`) replaces the board's firmware and clears its Bluetooth
    pairing. A Flow Ctrl board stops being Flow Ctrl until Flow Ctrl is loaded again.

## Pair it

Open Bluetooth settings on the computer and add **Claude Ctrl**. The screen reads "Not paired" until
the link is up, then "Ready".

## Set the terminal talk key

Claude Code's own talk key is Space, which types a space everywhere else. So the board sends a
chord, and you bind that chord once in Claude Code's keybindings file, `~/.claude/keybindings.json`:

```json
{ "bindings": [ { "context": "Chat", "bindings": { "meta+k": "voice:pushToTalk" } } ] }
```

The App side needs no setup.

## The About page

Press and hold the status block, top left. It shows the version, both talk keys and the board's
Bluetooth address, and has **Portrait** / **Landscape**, **Flip**, and **Forget pairing**.

![Claude Ctrl in portrait: ready, listening, and the About page](claude-ctrl-screens-portrait.png)

## Known open points

- Neither build has run on a board yet.
- **PC:** `Ctrl+D` is assumed from the Mac's `Cmd+D`. Check "Toggle dictation" in the Windows app's
  shortcut list.
- **Terminal:** `Alt+K` / `Opt+K` is a stand-in and may change. On a Mac the terminal has to treat
  Option as Meta for it to arrive.
- **Send now** in the desktop app is unconfirmed.

Found something? [Open an issue](https://github.com/WOODWERD/cyd-flow-ctrl/issues) and say which
build, which computer and what the board's screen showed.

## More

- [Changelog](https://github.com/WOODWERD/cyd-flow-ctrl/blob/main/CHANGELOG-CLAUDE-CTRL.md)
- [Source](https://github.com/WOODWERD/cyd-flow-ctrl/blob/main/src/claude_ctrl.cpp)
- [Notices and licence](notices.md)
