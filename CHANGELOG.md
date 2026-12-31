# Changelog

## Unreleased

### Added
- Newer computers: the picture may be above 4 GiB, the timer in the CPU takes over when the PIT is switched off, and a missing serial port no longer costs time. The ISO also starts through UEFI when it is built on a computer with GRUB's UEFI files (`grub-efi-amd64-bin` on Ubuntu). Secure Boot has to be off.
- The PS/2 mouse driver and the PCI scan also exist in Temvryn (`drivers/mouse.tvn`, `drivers/pci.tvn`). `make TVN=temvryn` builds the system with them; without `TVN`, the C files are used as before. If a check in a Temvryn driver fails, a red screen shows the file and line.
- USB in Temvryn (`drivers/usb.tvn`, `drivers/usb_input.tvn`, `drivers/uhci.tvn`), also chosen with `make TVN=temvryn`: keyboards, mice and the QEMU tablet, also several at once and behind a hub, on all UHCI controllers and next to a USB 2 controller. The keyboard also works on the panic screens. The C driver still has one mouse or tablet. USB 2 controllers (EHCI, `drivers/ehci.tvn`) that do not share their plugs, as in PCs of about 2009 to 2015, and USB 3 controllers (xHCI, `drivers/xhci.tvn`) work as well, for devices up to USB 2: faster ones such as disks have no driver. Devices can be plugged in and pulled out while the system runs, also behind a hub and in the desktop. A mouse is asked how it reports movement (`drivers/hid.tvn`), so gaming mice that ignore the simple BIOS mode work too.
- Desktop: windows have a minimize button, and the taskbar works: clicking a window's button shows it, brings it to the front, or minimizes it when it is already active.
- `display scale <show|auto|1|2|3>` enlarges text and desktop. `auto` (the default) doubles everything from 1600x900 on, so that 1080p is readable.
- `wget` takes an address such as `example.com/page` or `http://10.0.2.2:8080/`, looks up names with DNS, and prints the whole response. The old form `wget <host> <port> [path]` still works. https is not supported.

### Changed
- The desktop moved from `kernel/terminal.c` to `kernel/gui.c`; what the two share is in `include/terminal_internal.h`.

### Fixed
- Desktop: the arrow keys, Home, End and Delete work on the command line of terminal windows; before, they typed digits. Up and down go through earlier commands, also those from the text console. A command can now be longer than a row.
- Desktop: scripts and BASIC programs opened from Files keep their colors, and show up to 32 KB of output instead of 4.
- Desktop: text in menus and title bars is readable in all themes. Neon Orange had black text on dark gray.
- The PS/2 mouse, in C and in Temvryn: an old key press or a late answer could be taken for the mouse's settings or movements, so the pointer jumped or stood still. The driver now restarts the mouse with everything else quiet, drops what nobody asked for, and finds the start of a packet again after a pause. Keyboard and mouse interrupts check whose byte is waiting.
- TCP lost data: it confirmed bytes that did not fit into its 4 KB buffer. It now confirms only what it keeps, tells the sender how much room is left, sends lost packets again, and handles missing, repeated and damaged packets.
- New tasks started with interrupts off, so the timer stood still while a shell command ran and timeouts in the network code never ended. Task switches can no longer be interrupted halfway.
- Clicking a window brings it to the front, windows can no longer be moved behind the taskbar, long titles stay inside their buttons, new windows do not open exactly over others, and closing a window gives the keyboard to the next visible one.
- Window contents no longer draw outside a window that was made smaller, and the prompt stays visible.
- Opening Paint again shows the open picture instead of wiping it.
- The taskbar clock follows US daylight saving time instead of always using UTC-4.
- GUI terminals show up to 32 KB of output from one command instead of 4 KB.
- A USB keyboard is no longer used as a mouse.
- Framebuffer flashing: drawing now goes to a back buffer in RAM and reaches the screen in one copy per GUI frame, so the desktop no longer shows half-drawn windows. Text-mode scrolling moves pixels instead of redrawing every cell.
- Text console output (theme, display, clear and similar commands) no longer paints over the GUI desktop.
- GUI terminal: `color text` and `theme` recolour the window straight away, and command output keeps its colours (for example `color preview`).
- Paint: strokes stay joined when the mouse leaves and re-enters the canvas, strokes and fills stay inside the visible canvas, flood fill can no longer stop early on complex shapes, and Line/Rect show a live preview while dragging. Brush strokes redraw only the Paint window.
- Panic screens: the reboot/power-off text is always shown, even when the fault happens inside the GUI or a pipe. F11/F12 work as before; R and P also work for consoles (such as noVNC in a browser) that keep F11/F12 for themselves. Mouse bytes are ignored so they cannot trigger a reboot.
- GUI theme submenu no longer runs off the bottom of the screen, and the Start menu hover highlight follows the mouse.

## 0.0.8 - 2026-04-03

### Added
- Minimal user-mode heap growth via `SYS_BRK` (`12`) with per-`exec` heap window management and cleanup on return to the kernel.
- Bundled `/brk.elf` user-mode smoke test that expands its heap, writes into the new page, shrinks the heap, and exits.

### Changed
- `exec` now initializes a heap region after the loaded ELF image and before the fixed user stack window.
- README updated with the new ELF smoke-test workflow and `SYS_BRK` notes.

### Fixed
- Reduced pressure on hardcoded user-memory layout by giving user ELFs a syscall path to request heap space instead of relying only on loader-time mappings.

## 0.0.7 - 2026-03-19

### Added
- Framebuffer boot path with a working framebuffer text terminal.
- `display fb` framebuffer text mode switching.
- `fbfont` font controls with switchable styles, size presets, custom glyph editing, and RAMFS profile save/load.
- `color preview [text|prompt]` palette and current-attribute preview support.
- Bundled RAMFS demo content under `/scripts` including shell and Tiny BASIC examples.

### Changed
- README updated for framebuffer terminal usage and bundled demos.
- Version bumped to `v0.0.7`.

### Fixed
- Framebuffer boot stability issues caused by early page mapping limits.
- Framebuffer cursor trail and lowercase/punctuation glyph rendering.
- Framebuffer editor layout issues caused by hardcoded 80-column assumptions.

## 0.0.6 - 2026-03-18

### Added
- Theme commands and bundled prompt/text theme presets.
- `ramfs2fat` for copying RAMFS content to the mounted FAT volume.
- Dual-drive ATA/block-device support with `fatmount [0|1]` drive selection.
- Expanded help coverage with command paging via `help commands [page]`.
- `fatattr` for inspecting FAT file attributes.
- Serial terminal quality-of-life options including serial input, mirror toggles, compact mode, and RX echo control.
- VGA 80x50 display mode support.

### Changed
- QEMU run targets now use larger default display sizing for easier terminal use.
- Terminal input handling improved for arrow, `Home`, and `End` navigation.
- FAT/RAMFS workflows were expanded to better support copying and multi-disk setups.

### Fixed
- Serial responsiveness and shell interaction issues during interactive use.
- VGA 80x50 font clipping and related text rendering problems.

## 0.0.5 - 2026-03-17

### Added
- Tiny BASIC interpreter (`basic <path>`) for direct text program execution.
- Initial BASIC statements: `PRINT`, `LET`, `ADD`, `IF ... THEN`, `GOTO`, `END`, `REM`.
- Sample BASIC program: [scripts/demo.bas](scripts/demo.bas).
- Shell script runner command: `run [-x] <path>`.
- Script conditionals: `if`, `elif`, `else`, `fi`.
- Script loop syntax: `foreach` / `for` one-line form (`... do <cmd>`).
- Command substitution support via `$(...)` (including `$(version)`, `$(pwd)`, `$(cat <path>)`).
- Terminal editor command: `edit <path>` with `F10` save+exit, `Esc` cancel, `Ctrl+S` save.
- Demo shell script: [scripts/demo.sh](scripts/demo.sh).

### Changed
- `run -x` now traces executed script lines.
- Editor now has cursor-aware editing and navigation (`Left/Right/Up/Down`, `Home`, `End`).
- Editor now shows a live `[modified]` indicator in header.

### Fixed
- QEMU boot target handling improved via explicit `-boot` mode in run targets.
- FAT mount workflow/documentation updated for reliable ISO+data-disk runs.
- Editor redraw now clears stale characters after deletes.
- Reverted unstable low-level keyboard typematic programming that could block input in some VM setups.

## 0.0.4 - 2026-03-17

### Added
- `version` command in shell.
- Centralized OS version string via `TG11_OS_VERSION`.
- FAT32 path-based APIs for:
  - list directory
  - read/write file
  - create file
  - create directory
  - remove file/empty directory
- FAT cwd tracking in terminal.
- Help pagination by topic (`help`, `help fs`, `help disk`).

### Changed
- Terminal startup banner now reads version from a single source.
- Generic filesystem commands (`pwd`, `ls`, `cd`, `mkdir`, `touch`, `write`, `cat`, `rm`, `cp`, `mv`) route to FAT when mounted.
- `fatcat`, `fattouch`, `fatwrite`, `fatrm` now accept path arguments.
- Makefile run targets now force explicit boot device:
  - `run` / `run-debug`: `-boot d`
  - `run-disk` / `run-disk-debug`: `-boot c`

### Fixed
- FAT mount failures caused by running with boot image as primary non-FAT disk in some run modes.

## 0.0.3 - 2026-03-17

### Added
- ATA PIO storage driver and block device abstraction.
- FAT32 mount/list/read support and FAT shell commands (`fatmount`, `fatls`, `fatcat`).
- Writable FAT root operations (`fattouch`, `fatwrite`, `fatrm`).
- Disk-image workflows in Makefile (`run`, `run-disk`, data disk preparation/format targets).

### Changed
- Generic shell `ls`/`cat` behavior began preferring FAT after successful mount.

## 0.0.2 - 2026-03-16

### Added
- Improved terminal UX:
  - Shift/CapsLock support
  - line editing + arrow navigation
  - command history + tab completion
  - colored prompt + hardware cursor syncing
- Diagnostics and utility commands (`memmap`, `hexdump`, ATA sector helpers).
- RAM filesystem with shell commands (`pwd`, `ls`, `cd`, `mkdir`, `touch`, `write`, `cat`, `rm`, `cp`, `mv`).

## 0.0.1 - 2026-03-15

### Added
- Initial 64-bit kernel boot path with GRUB multiboot2.
- Basic VGA terminal and command loop.
- Early shell commands (`help`, `echo`, `clear`, `shutdown`) and reboot flow.
- Interrupt foundation (IDT/PIC) and keyboard input handling.