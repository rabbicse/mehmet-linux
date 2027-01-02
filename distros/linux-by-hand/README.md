# Linux by Hand

![Linux by Hand: installed, started from its own disk, running commands, and switched off](demo.gif)


<p align="center"><img src="../../articles/tiny-linux/part-6/images/02-splash.gif" alt="The start screen of Linux by Hand" width="640"></p>
This is the finished system of the six articles "Linux by Hand". The articles are in [articles/tiny-linux](../../articles/tiny-linux). The files here are the files you have after Part 6.

Want to see a bigger system made in the same way? [Mehmet OS](../mehmet-os/README.md) has users, a live system and this start screen:

<p align="center"><a href="../mehmet-os/README.md"><img src="../mehmet-os/docs/images/splash.gif" alt="The start screen of Mehmet OS" width="480"></a></p>

## What it looks like

<table>
<tr>
<td width="50%" align="center" valign="top"><img src="../../articles/tiny-linux/part-1/images/03-boot-sector.png" alt="Part 1: 512 bytes of your own"><br><sub>Part 1: 512 bytes of your own</sub></td>
<td width="50%" align="center" valign="top"><img src="../../articles/tiny-linux/part-2/images/02-prompt.png" alt="Part 2: a prompt that listens"><br><sub>Part 2: a prompt that listens</sub></td>
</tr>
<tr>
<td width="50%" align="center" valign="top"><img src="../../articles/tiny-linux/part-3/images/03-four-apps.png" alt="Part 3: one app, four languages"><br><sub>Part 3: one app, four languages</sub></td>
<td width="50%" align="center" valign="top"><img src="../../articles/tiny-linux/part-4/images/03-grub-menu.png" alt="Part 4: your own boot menu"><br><sub>Part 4: your own boot menu</sub></td>
</tr>
<tr>
<td width="50%" align="center" valign="top"><img src="../../articles/tiny-linux/part-5/images/03-install.png" alt="Part 5: your own installer"><br><sub>Part 5: your own installer</sub></td>
<td width="50%" align="center" valign="top"><img src="../../articles/tiny-linux/part-6/images/04-power-off.png" alt="Part 6: the splash screen"><br><sub>Part 6: the splash screen</sub></td>
</tr>
</table>

## Architecture

**How the build works.** One folder, `system`, becomes both the live system and the installed system.

```mermaid
flowchart TB
    C["init.c, ls.c, hello.*, install.c, splash.c"] -- "gcc, go, rustc" --> S["system/"]
    PY["Python from Ubuntu"] -- python.sh --> S
    K["my.config"] -- build-kernel.sh --> V["vmlinuz"]
    S -- "cpio + gzip" --> R["initramfs.gz<br/>live system"]
    S -- mke2fs --> I["root.img and boot.img<br/>installed system"]
    V --> ISO[("linux-by-hand.iso")]
    R --> ISO
    I --> ISO
    G["grub.cfg"] --> ISO
```

**How it starts.** The live system and the installed system run the same `/init`.

```mermaid
flowchart LR
    B["BIOS"] --> G["GRUB"] --> K["kernel"]
    K -->|"live: from memory"| I["/init"]
    K -->|"installed: root= on the disk"| I
    I --> P["# prompt"]
    I -- "messages, through a pipe" --> SP["splash"] --> F["/dev/fb0, the screen"]
    P -->|"fork and exec"| A["programs in /bin"]
```

**The disk that the installer makes.**

```mermaid
flowchart LR
    M["sector 0<br/>GRUB stage 1<br/>+ GPT table"] --- G["grub<br/>1 MB"] --- B["boot<br/>32 MB"] --- S["swap<br/>128 MB"] --- R["root<br/>all the rest"]
```

## The six articles

1. **Become Process Number 1:** [on Medium](https://medium.com/@rabbi.cse.sust.bd/linux-by-hand-part-1-become-process-number-1-51fb10449de3) or [on GitHub](https://github.com/rabbicse/mehmet-linux/wiki/Part-1-Become-Process-Number-1)
2. **A Prompt That Listens:** [on Medium](https://medium.com/@rabbi.cse.sust.bd/linux-by-hand-part-2-a-prompt-that-listens-4c376f844b3a) or [on GitHub](https://github.com/rabbicse/mehmet-linux/wiki/Part-2-A-Prompt-That-Listens)
3. **Apps in Go, Rust and Python:** [on Medium](https://medium.com/@rabbi.cse.sust.bd/linux-by-hand-part-3-apps-in-go-rust-and-python-027ca1cf3e35) or [on GitHub](https://github.com/rabbicse/mehmet-linux/wiki/Part-3-Apps-in-Go-Rust-and-Python)
4. **Boot It from a USB Stick:** [on Medium](https://medium.com/@rabbi.cse.sust.bd/linux-by-hand-part-4-boot-it-from-a-usb-stick-9ee5c93b2719) or [on GitHub](https://github.com/rabbicse/mehmet-linux/wiki/Part-4-Boot-It-from-a-USB-Stick)
5. **Install It on a Disk:** [on Medium](https://medium.com/@rabbi.cse.sust.bd/linux-by-hand-part-5-install-it-on-a-disk-3f287aa491bd) or [on GitHub](https://github.com/rabbicse/mehmet-linux/wiki/Part-5-Install-It-on-a-Disk)
6. **Add a Splash Screen:** [on Medium](https://medium.com/@rabbi.cse.sust.bd/linux-by-hand-part-6-add-a-splash-screen-dfe1b6f77200) or [on GitHub](https://github.com/rabbicse/mehmet-linux/wiki/Part-6-Add-a-Splash-Screen)

No access to Medium? The GitHub pages have the same text and pictures.

## 1. Install the tools (Ubuntu)

```
sudo apt install -y build-essential nasm qemu-system-x86 bc bison flex libssl-dev libelf-dev cpio curl xxd golang-go rustc python3 grub-pc-bin grub-common xorriso mtools
```

## 2. Build everything

Open a terminal in this folder. The first time takes a while: the kernel is downloaded and compiled.

```
bash setup.sh
```

You should see `The ISO is ready: linux-by-hand.iso`.

After you change a program, this is enough:

```
bash build.sh
```

After you change `my.config`, run `bash build-kernel.sh` first.

## 3. Start it

Install it on the virtual disk. At the prompt, type `install vda`, then `yes`, then `poweroff`. This erases `disk.img`.

```
bash run.sh install
```

Start the installed system. You should see the splash screen and then the `#` prompt.

```
bash run.sh disk
```

Other ways to start it:

| Command | What starts | Article |
|---|---|---|
| `bash run.sh boot` | only the boot sector | Part 1 |
| `bash run.sh kernel` | the kernel and `initramfs.gz`, without GRUB | Parts 1 to 3 |
| `bash run.sh live` | the ISO as a CD | Part 4 |
| `bash run.sh usb` | the ISO as a USB stick | Part 4 |

## The files

| File | What it is | Article |
|---|---|---|
| `boot.asm` | 512 bytes that print a message | 1 |
| `my.config` | the kernel options | 1, 3, 4, 5, 6 |
| `init.c` | process number 1 and the prompt | 1, 2, 3, 5, 6 |
| `ls.c`, `hello.c` | two programs | 2 |
| `hello.go`, `hello.rs`, `hello.py`, `python.sh` | the same app in three more languages | 3 |
| `files.list`, `build.sh`, `build-kernel.sh` | pack and build | 2, 3 |
| `grub.cfg` | the menu of the ISO | 4 |
| `install.c`, `disks.c`, `fstab`, `early.cfg`, `installed.cfg` | install on a disk | 5 |
| `splash.c`, `screen.c` | the start screen | 6 |

## One difference from the articles

The articles work in `~/my-linux`. Here the scripts work in their own folder. `setup.sh` and `run.sh` are extra: they hold the commands that the articles type by hand.
