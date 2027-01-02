# Contributing to Blite
This is for those who want to build Blite, change it, or know how it is made. Using Blite is described in the
[manual](manual/README.md), which is also its help (Alt+H). Problems and ideas are welcome on
<https://github.com/archfrog/Blite/issues>.

## Building
Any C99 compiler and `make`. On Arch-based systems such as CachyOS: `sudo pacman -S base-devel git`.

    git clone https://github.com/archfrog/Blite blite
    cd blite
    make -j$(nproc)          # builds ./blite, one job per processor core
    sudo make install        # /usr/local/bin/blite, and the documentation in /usr/local/share/doc/blite
    make install PREFIX=~/.local     # or just for you

The syntax files are part of the executable, so there is nothing else to install.

**Cross-compiling** uses `zig cc` (`pip install ziglang`, or a zig from your package manager: `make ZIG="zig cc" ...`):

    make linux-x64           # static, runs on any x64 Linux distribution
    make linux-arm64         # static, e.g. Raspberry Pi 4/5 with a 64-bit OS
    make windows             # dist/blite-win-x64.exe and dist/blite-win-arm64.exe
    make release             # all four

On Windows itself it also builds with MinGW-w64 or clang (`cc -std=c99 -O2 -Isrc -o blite.exe <all .c files under src> -lshell32`).

`blite --check-syntax` reports any pattern in the syntax files it can't use, which is handy when you write your own `.nanorc`
files.

## Development
    make test        # regression tests: drive ./blite in a pseudo-terminal (Python 3 + pyte)
    make expected    # record the tests' new expected output after an intended change
    make style       # the layout (astyle, with .astylerc), the braces and the line width; needs astyle
    make format      # astyle fixes the layout
    make generate    # after changing a .nanorc file or manual/ (embeds them), or the number of tests (README.md gives it)

`tests/README.md` describes the tests, including a check of the regex engine against 161,000 results from .NET's regex engine.
GitHub Actions builds all four targets and runs the tests on every push; pushing a tag such as `v1.6.1` builds the release
archives and puts them in a draft release on GitHub, to be tried and then published by hand.

The rules for the code are in [CLAUDE.md](CLAUDE.md), which the AI that writes Blite follows too: C99, one "class" per `.c`/`.h`
pair, `self` for the instance, braces only around bodies of more than one line, `/* */` comments, lines of at most 131 characters,
and US English. Before a change is done, `make` must give no warnings, and `make test` and `make style` must pass. Some files are
generated: `make generate` after changing a `.nanorc` file, `manual/` or the number of tests, and `make unicode` for the Unicode
tables.

### Writing the manual
The manual (`manual/`) is also the help, so its sections must be easy to scan:

- A section with two or more keys starts with a synopsis table, `| Key | What it does |`, right below its `<!-- keys: -->`
  comment: one row per function, such as "Moves up one page" and "Moves down one page" on rows of their own, never "Moves up or
  down one page". Keys that do the same thing share a row (`Keypad +, Ctrl+Ins`).
- A section with one key names it in its first sentence: "Alt+G asks for a line number and goes there."
- Below the table, each paragraph is about one feature, and starts with its key or its subject where it can.
- Rows say what the key does, as "Moves", "Deletes" and "Toggles", and so do the tables of options and F10 commands. Every
  "What it does" cell ends with a period, also a short one, as a cell can wrap over several lines.

The screenshots in `images/` show the real Blite on its own source code, drawn cell by cell from the screen: they are taken with
`tools/screenshots.py` of the website's repository (<https://github.com/archfrog/brief-editor.org>), as the website's are.

## Testing on Windows in a virtual machine
The tests in `tests/` can't run on Windows, and Windows' console, paths and drives need a real Windows. A Windows 11 x64 virtual
machine (VM) under QEMU/KVM on a Linux machine is enough for most of it, without a second computer; an unactivated Windows does
for testing. These steps set one up with libvirt, and make it reachable over SSH, so that builds can be copied in and run from
the Linux side. The commands are for Arch Linux and its derivatives (CachyOS, Manjaro), with Debian and Ubuntu's where they
differ.

What it needs: a 64-bit processor with virtualization turned on in the firmware (`grep -cE 'vmx|svm' /proc/cpuinfo` gives more
than 0), 8 cores and 16 GB of memory to spare while the VM runs, and about 64 GB of disk (the VM's disk grows to at most 128 GB).

### 1. Install libvirt and QEMU
    sudo pacman -S --needed qemu-desktop libvirt virt-manager virt-install swtpm edk2-ovmf dnsmasq
    # Debian, Ubuntu: sudo apt install qemu-system-x86 libvirt-daemon-system virtinst virt-manager swtpm swtpm-tools ovmf
    sudo systemctl enable --now libvirtd.service
    sudo usermod -aG libvirt $USER

Restart the computer, so that your user is in the `libvirt` group in every program (`id -nG` lists it): logging out and in is not
always enough, as desktops started by systemd keep the user's services, and their groups, running. Then start the VMs' network, a
NAT network in which the VM reaches the internet and the Linux machine reaches the VM, and have it started with libvirt from now
on:

    virsh -c qemu:///system net-autostart default
    virsh -c qemu:///system net-start default

`virsh -c qemu:///system net-list` should show `default` as `active` (if `net-start` says it is active already, it is). On a
machine whose firewall is nftables, libvirt uses it, and with Arch's `iptables` package that.

But a firewall that drops what isn't allowed, such as ufw (on by default in CachyOS and Ubuntu's desktop), also drops the VM's
requests for an address and its traffic to the internet; Windows Setup then asks for a network connection and can't find one.
`sudo ufw status` tells whether ufw is on; if it is, let the VMs' bridge through:

    sudo ufw allow in on virbr0
    sudo ufw route allow in on virbr0
    sudo ufw route allow out on virbr0

(If the VM is already waiting for a network, Shift+F10 in Windows Setup opens a command prompt, where `ipconfig /renew` asks for
an address again at once.)

### 2. Get Windows 11
Download the Windows 11 x64 disc image (ISO) from Microsoft: <https://www.microsoft.com/software-download/windows11>, "Download
Windows 11 Disk Image (ISO) for x64 devices". Any language does; English (United States) matches the tests' messages. Its
name differs from one download to the next (`Win11_25H2_English_x64.iso`, `Windows11_Client_x64_en-us_26300_9457.iso`). Move
it to libvirt's folder for images, which the VM can read, as `win11.iso`, using the name of yours:

    sudo mv ~/Downloads/Windows11_Client_x64_en-us_26300_9457.iso /var/lib/libvirt/images/win11.iso

### 3. Create the VM
    virt-install --connect qemu:///system --name win11 --osinfo win11 \
        --memory 16384 --vcpus 8 --cpu host-passthrough \
        --boot uefi,firmware.feature0.name=secure-boot,firmware.feature0.enabled=yes \
        --tpm backend.type=emulator,backend.version=2.0,model=tpm-crb \
        --disk size=128,bus=sata,format=qcow2 \
        --network network=default,model=e1000e \
        --cdrom /var/lib/libvirt/images/win11.iso \
        --graphics spice --noautoconsole
    virt-manager --connect qemu:///system --show-domain-console win11

Windows 11 asks for UEFI firmware that can do Secure Boot, and a TPM 2.0: the `--boot` line gives it the former, and the `--tpm`
line a TPM, emulated by swtpm. Secure Boot itself stays off, which the tests don't need: Arch's firmware has no Microsoft keys
enrolled, so asking for them (`firmware.feature1.name=enrolled-keys`) gives "Unable to find 'efi' firmware". The disk is SATA and
the network card an Intel e1000e, as Windows has drivers for both. QEMU's virtio devices are faster, but Windows has no drivers for
them: its installation would need a second disc with them (`virtio-win.iso`), and newer versions of Setup can refuse to go on
without a network. For the tests, which copy small files and start small programs, SATA and e1000e are fast enough; virtio's
drivers can be installed later, from that disc in the running Windows, and the devices switched in virt-manager. The disk file,
`/var/lib/libvirt/images/win11.qcow2`, only takes the room that Windows uses.

The console window may show "Press any key to boot from CD or DVD" for a few seconds only: if it is gone and the VM is at a
firmware screen, send Ctrl+Alt+Del (in the window's "Send Key" menu) and press a key in time. At Setup's restarts the VM starts
from its disk, as `virt-install` changes the boot order after the first start; the disc stays in the drive, and `virsh -c
qemu:///system change-media win11 sdb --eject --config` takes it out when Windows is set up.

### 4. Install Windows
Follow Windows Setup in the console window: no product key ("I don't have a product key"), Windows 11 Pro (not "Pro for
Workstations", whose extras are for large servers), the whole disk. Keep the language English (United States), so that Windows'
error texts match the tests', but choose your own keyboard layout, and only one: the keys the tests press (key-sender, or `virsh
send-key` by hand) are key positions, which the layout turns into characters, so a layout with AltGr keys (Danish, German) lets
those be tested, and a second layout could be switched to by a stray Alt+Shift.

Setup then wants a Microsoft account. A local account is enough, but Microsoft keeps closing the ways to one during setup, so
these may or may not work in the version you install; try them in this order:

- In the Pro edition: "Set up for work or school" when asked how to set it up, then "Sign-in options" and "Domain join
  instead", which makes a local account and joins no domain (the option is only there after "Set up for work or school"). This
  worked in December 2026, with Windows 11 26H2 (build 26300).
- At the account screen, Shift+F10 opens a command prompt: `start ms-cxh:localonly` asks for a local account instead. Microsoft
  blocked it in 2025, but it is reported to work on some later versions.
- Otherwise sign in with a Microsoft account. That always works, and does no harm here: the account for the tests below is a
  local one in any case (and Settings, Accounts, Your info, "Sign in with a local account instead" turns your own into a local
  one later).

When Windows has started, let Windows Update finish (Settings, Windows Update), and restart it if asked.

Copy and paste between the Linux desktop and the VM's window don't work: they need SPICE's guest agent in Windows
(spice-guest-tools). Don't install it for testing: it makes Windows' clipboard the Linux desktop's, and Blite shares the scrap
with the clipboard, so a test in the VM would reach your real clipboard. Type the commands below instead.

### 5. Turn on SSH
In a PowerShell run as administrator (Start, type PowerShell, "Run as administrator"):

    Add-WindowsCapability -Online -Name OpenSSH.Server~~~~0.0.1.0
    Set-Service -Name sshd -StartupType Automatic
    Start-Service sshd
    Get-NetFirewallRule -Name OpenSSH-Server-In-TCP | Select-Object Name, Enabled

The last line should show `True`. If it shows nothing, let the SSH server through the firewall:

    New-NetFirewallRule -Name OpenSSH-Server-In-TCP -DisplayName 'OpenSSH Server (sshd)' -Enabled True `
        -Direction Inbound -Protocol TCP -Action Allow -LocalPort 22

Windows calls a new network Public, and its firewall then lets less through. The VM's network is reachable from the Linux
machine only, so make it Private (`Get-NetConnectionProfile` shows the network's name and category):

    Set-NetConnectionProfile -InterfaceAlias Ethernet -NetworkCategory Private

Then make the account for the tests: a standard user (not an administrator), so that a test can't change Windows itself. Choose
a password for it; it is only used once, below.

    net user tester * /add

### 6. Log in with a key
On the Linux machine, find the VM's address and its network card's MAC address, and make the address the VM's for good, so
that it can't change when the lease runs out (use your own MAC address and address, without the `/24`):

    virsh -c qemu:///system domifaddr win11        # such as 52:54:00:41:22:52 and 192.168.122.57/24
    virsh -c qemu:///system net-update default add ip-dhcp-host \
        "<host mac='52:54:00:41:22:52' name='win11' ip='192.168.122.57'/>" --live --config

The same command with `delete` for `add` undoes it. Then make a key for the VM, and give the VM a name in SSH's configuration:

    ssh-keygen -t ed25519 -f ~/.ssh/win11-vm -C win11-vm

Add this to `~/.ssh/config`, with the address that `domifaddr` gave (without the `/24`):

    Host win11-vm
        HostName 192.168.122.57
        User tester
        IdentityFile ~/.ssh/win11-vm
        WarnWeakCrypto no-pq-kex

The last line turns off one warning of OpenSSH 10 and later, for this VM only: that the connection doesn't use a post-quantum
key exchange, which Windows' OpenSSH doesn't have yet. On a network that only this machine reaches, it doesn't matter, and it
would come with every command. (An OpenSSH older than 10 doesn't know the line: leave it out there.)

The first login uses the password, and makes the user's folder on Windows; then the key goes in. The first `ssh` also asks
whether to trust the VM ("The authenticity of host ... can't be established"): answer `yes`, as the address is the VM's own.

    ssh win11-vm "mkdir .ssh"
    scp ~/.ssh/win11-vm.pub win11-vm:.ssh/authorized_keys
    ssh win11-vm "echo %USERNAME% %CD%"            # no password now: tester C:\Users\tester

### Using it
The Windows test programs, copied in and run over SSH:

    make windows windows-tests
    scp dist/blite-win-x64.exe dist/tests/*-win-x64.exe win11-vm:
    ssh win11-vm "save-test-win-x64.exe"
    ssh win11-vm "paste-test-win-x64.exe"

**Blite in Windows' pseudo-console.** An SSH session runs in Windows' pseudo-console (ConPTY), so `ssh -t win11-vm
blite-win-x64.exe` shows Blite as in a terminal, and `tests/harness.py` can drive it: give it, as `BL_BIN`, a script that runs
Blite in the VM instead, with the options of `BLITE_FLAGS` on its command line, as SSH doesn't pass the environment on:

    #!/bin/sh
    exec ssh -tt -o LogLevel=ERROR win11-vm blite-win-x64.exe $BLITE_FLAGS "$@"

Ordinary keys arrive as from a console window: letters, the F keys, the arrows and the keys above them, also with Shift, Ctrl
and Alt. But ConPTY turns the terminal's escape sequences into Windows' key events itself, and some it doesn't know: the keypad's
`+`, `-` and `*` (`ESC O k`, `m`, `j`) and xterm's Ctrl+Enter (`ESC [ 27 ; 5 ; 13 ~`) don't arrive at all. The suites don't run
this way as they are: they make their files on the Linux side and give Blite their paths.

**Blite in a real console window.** For keys as the keyboard sends them (the keypad, AltGr, your layout's letters), Blite runs in a
console window on the VM's desktop, and the tests press keys there with key-sender (below), from inside the VM, by their scan
codes, which Windows' keyboard layout turns into characters as it does a real keyboard's. By hand, on the machine the VM runs on,
`virsh send-key` presses keys on the VM's virtual keyboard, and `virsh screenshot` saves the screen as a PNG file. The test account
can't open windows on your desktop, so you start Blite there: make a folder for the tests that both accounts can use, in a
PowerShell run as administrator (the Public folders don't do, as an SSH login may not write in them):

    mkdir C:\BliteTest
    icacls C:\BliteTest /grant "tester:(OI)(CI)M"

Copy Blite and its files there (`scp dist/blite-win-x64.exe win11-vm:C:/BliteTest/`), then start it on the desktop with Win+R
and

    conhost.exe C:\BliteTest\blite-win-x64.exe C:\BliteTest\a.txt

(`conhost.exe` gives the classic console window; without it, Windows 11 opens Windows Terminal, which is a pseudo-console as
above.) Leave Blite's window with the focus, and close every other window first, above all a shell run as administrator: the keys
go to whichever window has the focus. Then, on the machine the VM runs on:

    virsh -c qemu:///system send-key win11 KEY_LEFTALT KEY_L        # Alt+L
    virsh -c qemu:///system send-key win11 KEY_KPPLUS               # keypad +
    virsh -c qemu:///system send-key win11 KEY_RIGHTALT KEY_2       # AltGr+2: @ on a Danish or German keyboard
    virsh -c qemu:///system screenshot win11 screen.png

Save the file in Blite and copy it back (`scp win11-vm:C:/BliteTest/a.txt .`) to check what was typed byte by byte.

**Without you at the desktop.** Windows can log the test account in to the desktop by itself at every start, so that Blite runs
in the test account's own desktop session and nobody has to start it there. Sysinternals Autologon, Microsoft's own tool, sets it
up and keeps the password encrypted (LSA secrets), not as plain text in the registry. In your administrator account in the VM:

1. Install it, in a terminal: `winget install --id Microsoft.Sysinternals.Autologon` (or download it from Microsoft's
   Sysinternals pages and unpack it).
2. Start `Autologon64` (Start menu, or `autologon64` in a new terminal), allow it to make changes, and accept its license (Agree;
   only the first time). Type `tester` as the Username, the VM's computer name as the Domain (`hostname` shows it), and tester's
   password, then press Enable.
3. Settings, System, Power, "Screen, sleep & hibernate timeouts": set the screen to Never, so that a screenshot never finds it
   turned off. There is no Sleep or Hibernate to set: the VM made by virt-install can't sleep (`powercfg /a` lists what it can).
4. Close every window and restart Windows. It logs `tester` in to the desktop; the first time takes a minute, as Windows sets up
   the account's profile. Your own account is reached with Ctrl+Alt+Del (in virt-manager: Send Key), Switch user.

Autologon's Disable button undoes it. Typing the password on Autologon's command line works too, but leaves it in the shell's
history.

A program started over SSH runs in the SSH session, not on the desktop, so the test account starts Blite there with a scheduled
task of its own, which it may create without a password or administrator rights. Put the command line in `C:\BliteTest\run.cmd`:

    @echo off
    start "Blite" conhost.exe C:\BliteTest\blite-win-x64.exe C:\BliteTest\a.txt

and create the task once (`/it`: it runs on the desktop, while the account is logged in there; the date only has to be in the
future, as the task is only started by hand):

    ssh win11-vm "schtasks /create /tn BliteConsole /tr C:\BliteTest\run.cmd /sc once /st 00:00 /sd 01/01/2030 /it /f"

Then each test copies its files and a new `run.cmd` in, starts Blite, sends keys, and stops Blite again (`taskkill` and
`tasklist` are refused over SSH, PowerShell is not):

    ssh win11-vm "schtasks /run /tn BliteConsole"
    ssh win11-vm "powershell -NoProfile -Command Stop-Process -Name blite-win-x64"

**Reading the console's screen.** `console-dump-win-x64.exe` (`tests/windows/console_dump.c`, built by `make windows-tests`)
writes what Blite's console window shows to a UTF-8 file: the size, the cursor, the text of every row, and with `--colors` each
cell's colors. It must run on the desktop too, so it gets a task of its own, which runs it directly: it opens no window, so the
keyboard's focus stays with Blite.

    scp dist/tests/console-dump-win-x64.exe win11-vm:C:/BliteTest/
    ssh win11-vm "schtasks /create /tn BliteDump /tr \"C:\BliteTest\console-dump-win-x64.exe --colors C:\BliteTest\screen.txt\" /sc once /st 00:00 /sd 01/01/2030 /it /f"

and then, while Blite runs:

    ssh win11-vm "del C:\BliteTest\screen.txt 2>nul & schtasks /run /tn BliteDump"
    scp win11-vm:C:/BliteTest/screen.txt .

`schtasks /run` doesn't wait for the task, so wait until the file is there (it is written whole, then renamed). It begins:

    console-dump 1
    size 120 30
    cursor 1 1 shown
    screen
    ╔═════════════ C:\BliteTest\b.txt ═════════════╗
    ║alpha                                         ║

The cursor's row and column count from 0. The colors are the console's 16, as its API gives no more, and a character beyond U+FFFF
(an emoji) reads as U+FFFD, though the window shows it. Errors go to the file too, as `error: ...`.

**Pressing keys.** `key-sender-win-x64.exe` (`tests/windows/key_sender.c`, built by `make windows-tests`) presses keys with
`SendInput`, as a keyboard would, in the window with the focus, so it too runs on the desktop, as the task BliteKeys. A task can't
be given new arguments for every run, so it reads the keys from a file: chords separated by spaces, each of keys joined by `+`, as
scan codes in hex (`e0` before an extended key's, `v` before a virtual-key code, for Pause), and writes `keys.txt.done`, `ok` or
`error: ...`, when they are pressed:

    ssh win11-vm "schtasks /create /tn BliteKeys /tr \"C:\BliteTest\key-sender-win-x64.exe C:\BliteTest\keys.txt\" /sc once /st 00:00 /sd 01/01/2030 /it /f"
    ssh win11-vm "echo 38+26 e038+03> C:\BliteTest\keys.txt & del C:\BliteTest\keys.txt.done 2>nul & schtasks /run /tn BliteKeys"

presses Alt+L, then AltGr+2 (`@` on a Danish or German layout). Windows treats the keys as a keyboard's: the AltGr tests pass with
them as with `virsh send-key`. With key-sender, the tests need nothing but SSH, so they can run in a Linux VM of their own beside
the Windows VM, on the same libvirt network, without reaching the host.

**Tests in the console window.** `tests/windows/vm_console.py` does all of the above from Python on the Linux side: it copies
Blite, console-dump, key-sender and the files in, creates the three tasks, starts Blite, presses keys, reads the screen until it
stays the same, and stops Blite. `tests/windows/vm_keypad.py` uses it to test the keypad's + − \*, which only a console window
passes on; `tests/windows/vm_altgr.py` typing with a Danish layout (AltGr, dead keys; it checks the layout first),
`tests/windows/vm_alt_keys.py` the Alt keys with it, `tests/windows/vm_console_input.py` a paste and a resized window,
`tests/windows/vm_recovery.py` Ctrl+Break and a closed window, `tests/windows/vm_clipboard.py` the scrap shared with the Windows
clipboard (which a session over SSH has none of), and `tests/windows/vm_share.py` Blite on a network share. `vm_altgr.py`,
`vm_alt_keys.py` and `vm_keypad.py` also run in Windows Terminal (`VM_TERMINAL=wt`), Windows 11's default terminal, whose keys
reach Blite through ConPTY. `vm_share.py` runs in the console window because a login with an SSH key has no password to reach a
share with, and it needs a share of the test folder, made once in an administrator's terminal (on the test account's desktop, Run
as administrator asks for an administrator's password, so the desktop stays as it is; `net share BliteShare /delete` removes it):

    net share BliteShare=C:\BliteTest /grant:tester,CHANGE

The share is then `\\win11\BliteShare` (the VM's computer name).

**Tests over SSH.** `tests/windows/vm_terminal.py` runs Blite in the VM over SSH and gives the harness's `Ed` for it, as the suites
have on Linux (`send()`, `screen.display`, `wait_status()`); faster than the console window, for what the pseudo-console passes on.
`tests/windows/vm_paths.py` uses it for Windows' paths: `\` and `/`, names in any case, completion and `..` at Alt+E, wildcards,
drives, a folder named with æøå, and the read-only attribute; `tests/windows/vm_run.py` F10 `run` and `cd` with cmd.exe,
`tests/windows/vm_saving.py` saving a hidden file, through a hard link, and one another program holds open,
`tests/windows/vm_code_page.py` that Blite puts the console's code page back as it found it, and `tests/windows/vm_reload.py` files
that another program changes, makes read-only or deletes while Blite has them open (Windows' change notifications), and
`tests/windows/vm_settings.py` the global `blite.cfg` under `%USERPROFILE%` and a project's session, with Windows' paths, and
`tests/windows/vm_long_paths.py` a file whose path is longer than 260 characters (it needs LongPathsEnabled, set in the VM; else it
is skipped), and `tests/windows/vm_unicode.py` characters beyond U+FFFF typed, and file names in Japanese, Greek and with an emoji,
and `tests/windows/vm_devices.py` that Windows' device names (`CON`, `aux.txt`) are refused wherever Blite asks for a file.
Windows' SSH server passes a command line on lossily (ø arrives as o), so a test types such names into Blite, and makes them with
`Vm.powershell()`, which sends its script as base64. The suites in `tests/` don't run this way: they read and write the files they
give Blite on the Linux side.

`make vm-tests` builds what they need and runs them all, each twice: with the code page Windows sets (437 in an English Windows)
and with UTF-8 (`chcp 65001`), which many set and Blite must work with (`VM_CODE_PAGE=65001` does the same for a test run alone;
`tests/windows/vm_tests.py`, which finds every `vm_*.py` test and first checks that the VM answers). One runs alone with `python3
tests/windows/vm_tests.py keypad`, or `python3 tests/windows/vm_keypad.py` after `make windows windows-tests`.

Each in the console window takes about half a minute, as every reading of the screen goes through SSH and a task. Nothing else may
be open on the test account's desktop meanwhile, as the keys go to the window with the focus.

A real Windows machine stays the last check before a release. `virsh -c qemu:///system start win11` starts the VM without a
window, and `virsh -c qemu:///system shutdown win11` shuts Windows down.

## Source map
The code follows the C# version's structure: one "class" per `.c`/`.h` pair, in folders by area. A class is a struct plus functions
prefixed with its name (`document_insert_text(document, ...)`); structs whose state is private are opaque (declared in the `.h`,
defined in the `.c`). Interfaces are structs of function pointers (`Terminal`, `DocumentHost`, `PopupColoring`), and commands are
`void command(void *context)` functions bound in the `Keymap`.

| Folder | What lives there |
|:--|:--|
| `src/main.c` | Entry point: parses the command line, opens the terminal, runs the editor |
| `application/` | `command_line` (options and BLITE_FLAGS), `editor_settings` (the options, and reading `[settings]`) |
| `configuration/` | `config_file` (reading `blite.cfg` and finding `.blite.cfg`), `user_folder` (`~/.config/blite`), `key_value_file` + `key_value_section` (reading the key = value format) and `key_value_writer` |
| `core/` | `editor` (owns everything, main loop, key dispatch), `document_list`, `wildcards`, `file_names` |
| `commands/` | The BRIEF commands in groups that bind their own keys: `cursor_commands`, `editing_commands`, `block_commands`, `search_commands` (+ `translate_session`), `file_commands` (+ `file_reloader`), `window_commands`, `macro_commands`, `bookmark_commands`, `general_commands`, `extended_commands` (F10), `paragraph_commands` (F10 `reform`), `navigation_commands` (Ctrl+G) |
| `documents/` | `document` (text as lines of code points, editing, load/save), `undo_history`, `document_kind`, `file_codec`, `line_ending`, positions and marks |
| `tiling/` | `editor_window`, `tile_node` (the split tree), `window_manager` |
| `rendering/` | `screen` (double-buffered cells), `editor_renderer`, `window_painter`, `window_borders`, `status_bar`; colors: `themes`, `theme`, `ui_color`, `xterm256_palette`, `rgb_color`, `color_depth` |
| `editing/` | `marked_block`, `line_sorter`, `paragraph_reader` + `paragraph` + `line_start` (reformatting), `word_stops`, `scrap`, `bookmark_table`, `keymap` |
| `searching/` | `brief_pattern_translator`, `compiled_pattern`, `document_searcher`, `replacement_builder` |
| `regex/` | The regular-expression engine: `regex_parser` (pattern to tree), `regex_program` (tree to instructions), `regex` (backtracking matcher with a step limit), `char_set` |
| `highlighting/` | `syntax_library` (reads nanorc files), `posix_regex` (nano's regex dialect), `syntax_highlighter`, `syntax_title`, `builtin_syntaxes`, `syntax_color_mapper`, `nano_color_names` |
| `dialogs/` | `prompter` (with `prompt_history_walk`: Up and Down), `popup_list`, `list_filter` (typing in the routine and buffer lists), `error_popup`, `completion_list`, `completion_popup`, `file_name_completer`, `help_browser` (Alt+H), `help_viewer` |
| `help/` | The manual as the help shows it: `manual` (the pages of `manual/`, embedded in `manual_files.c` by `tools/gen_manual.py`), `markdown_page` and `markdown_inline` (GitHub Markdown), `styled_text`, `help_layout` (lines at a width) |
| `navigation/` | `routine_finder`, `routine`, `routine_signature` (a declaration laid out name first), `routine_list_coloring` |
| `sessions/` | `session` (the session in the project file `.blite.cfg`), `session_entry`, `session_layout_node` (the remembered window tree), `session_bookmark`, `recovery_store` (recovery files) and `recovered_text` |
| `input/` | `input_queue`, `keystroke_recorder` |
| `terminals/` | `terminal` (the interface), key events and `paste_batch` (pasted text from key presses); `unix/` (termios, poll, escape-sequence parser) and `windows/` (console API, key decoding) |
| `characters/` | Unicode categories, case mapping and display widths (`unicode_tables.c` is generated by `tools/gen_unicode.py`) |
| `foundation/` | `string_builder`, `rune`, `rune_list`, `int_list`, `pointer_list`, `string_list`, `string_map`, `line_list`, `utf8`, `memory` |
| `platform/` | `file_system`, `process`, `helper_program`, `clipboard`, `file_watcher`, `clock`, `arguments` (POSIX and Windows), `system_errors`, `error_reason` (the reasons, alike on both), `wide_text` and `windows_path` (Windows: UTF-16, and the `\\?\` form of long paths), `leak_check` (sanitizer builds: the tests' leak check) |
| `resources/` | Not C: `blite.rc` and `blite.manifest`, compiled into `blite.exe` on Windows (the manifest makes it long-path aware) |

Conventions: C99, `-Wall -Wextra -pedantic` with no warnings, no global state outside the editor, and braces only around a body of
more than one line (and on every branch of an `if`/`else` chain where one needs them). `tools/gen_builtin.py` turns the `.nanorc`
files into C.

## History
I, Mikael Egevig, designed Blite, and Claude Opus 5.5, an AI model made by Anthropic, wrote it. Claude Opus 5.6, a newer model from
Anthropic, reviews the project now and then as a second opinion. I decide how Blite behaves, set the rules for the code, and test
it on real machines. I sometimes edit the documentation, but I haven't written a single line of the code: I wanted to see what
today's AI can and cannot do. I scorned AI for a long time, because I had only tried weaker models. If you feel the same way, try a
capable one before you decide.

Blite has been written in three languages:

* **Go**, because I forgot to say which language Claude should use. I don't use Go myself.
* **C#**, because I know it well, and I wanted to see whether a .NET console program is almost as fast as one in C. It is.
* **C99**, because it gives a small, static executable and code that is easy to port. In time, Blite will hopefully also run on
  macOS and the BSDs.

If you wonder why the C99 code is OOP-ish and why every "class" (structure) is in its own pair of `.c`/`.h` files, it is because
I asked Claude to translate the C# version into C99 using Poor Man's OOP (PMOOP) in C.  I have used PMOOP since 1991, shortly after
I learned to program in C++, and vehemently believe that "(Un)Structured Programming" (used for most C code) is about the worst
form of code that exists.  I spent some four years maintaining a complex, commercial product written as "Structured Code" in C and
I still get angry at the memory even three decades after it happened.

In time, when the dust settles a bit, we will perhaps spend quality time working on the code quality of Blite, but as Claude once
said, more or less, when porting the Go version to C#: "*The tests make it easy to port [and improve] the code.*" Claude is also
very good at writing lots of tests, much more thorough than any I would ever write.  So the task of "improving" the code quality,
for an OOP C99 project with 32 test suites, 172,833 regex tests, sanitizer runs, and GitHub CI on Linux and Windows (x64 and
ARM64), is not a high priority.  I want to see exactly how useful Claude is when Claude is the software developer and I am the
supervisor and the tester (of things that Claude cannot test).  I have never accomplished as much in less than ten days (not even
working every day) as I have with Claude's help.  The current code base works very well and I see no need for a big overhaul.

Vibe coding is, I now believe, much more than just asking AI to make something that can only be used by the vibe coder, or a mockup
that is meant to be thrown away.  Entire tools and libraries can easily be vibe coded if you know what you want and set clear rules
while providing ample friendly guidance to the agent.  Also, ask the agent to work as a senior developer who writes
production-quality code instead of leaving something so important to chance.

## C compared with C#
Blite was first written in Go, then in C# for .NET, then ported to C. The C version behaves the same: the same keys, screens,
colors, syntax files and session format (Blite 1.6's `.blite-session`; 2.0 changed both).

Measured on the same Linux machine (x64), C# as Native AOT:

| | C# 1.5.2 (AOT) | C 1.6.1 |
|:--|:--|:--|
| Linux x64 executable | 3.5 MB | 0.33 MB (static) |
| Windows x64 executable | 12 MB (single file) | 0.33 MB |
| Memory, small file open | 9.3 MB | 1.6 MB |
| Start-up to first screen | 12 ms | 8 ms |
| 18 MB, 200,000-line file: open | 0.23 s | 0.20 s |
| ... jump to the end (Ctrl+PgDn) | 1.70 s | 1.18 s |
| ... regex search to the last line | 0.20 s | 0.07 s |
| ... peak memory | 490 MB | 270 MB |
| Source lines | 13,200 in 124 files | 20,800 in 228 files* |

\* Each "class" is a `.c`/`.h` pair, and the C version includes things .NET provides: its own regular-expression engine (1,800
lines), lists, maps and string builders (1,100), Unicode tables and widths, and the terminal code. Generated files (Unicode tables,
built-in syntaxes, help text) are not counted.
