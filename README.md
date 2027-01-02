# Mehmet Linux

<p align="center"><a href="distros/mehmet-os/README.md"><img src="distros/mehmet-os/docs/images/splash.gif" alt="The start screen of Mehmet OS" width="760"></a></p>

<p align="center"><b><a href="distros/mehmet-os/README.md">Mehmet OS</a></b>: the finished system, with its own start screen. &nbsp;·&nbsp; <b><a href="distros/linux-by-hand/README.md">Linux by Hand</a></b>: the small system that you build in six articles.</p>

**Learn how a computer boots, from the first CPU instruction to a running 64-bit Linux system, by building every piece yourself.**

Everything runs in the **QEMU** emulator, so your own computer's disks and bootloader are never touched.

## What you will build

<table>
<tr>
<td width="50%" align="center" valign="top"><img src="articles/tiny-linux/part-1/images/03-boot-sector.png" alt="512 bytes, no operating system"><br><sub>512 bytes, no operating system</sub></td>
<td width="50%" align="center" valign="top"><img src="articles/tiny-linux/part-2/images/02-prompt.png" alt="Your own shell"><br><sub>Your own shell</sub></td>
</tr>
<tr>
<td width="50%" align="center" valign="top"><img src="articles/tiny-linux/part-4/images/03-grub-menu.png" alt="Your own boot menu"><br><sub>Your own boot menu</sub></td>
<td width="50%" align="center" valign="top"><img src="articles/tiny-linux/part-5/images/03-install.png" alt="Your own installer"><br><sub>Your own installer</sub></td>
</tr>
<tr>
<td width="50%" align="center" valign="top"><img src="distros/mehmet-linux/docs/images/menu.png" alt="Mehmet Linux: the graphical menu"><br><sub>Mehmet Linux: the graphical menu</sub></td>
<td width="50%" align="center" valign="top"><img src="articles/tiny-linux/part-6/images/02-splash.gif" alt="Linux by Hand: the start screen"><br><sub>Linux by Hand: the start screen</sub></td>
</tr>
</table>

## How it works

Four runners start a computer. Each one does a small job, then passes on.

```mermaid
flowchart LR
    B["BIOS<br/>in the PC"] --> G["GRUB<br/>bootloader"] --> K["Linux kernel<br/>we configure it"] --> I["/init, PID 1<br/>we write it"] --> S["shell and apps<br/>C, Go, Rust, Python"]
    style G fill:#fde68a,stroke:#92400e,color:#000
    style K fill:#bfdbfe,stroke:#1e40af,color:#000
    style I fill:#bbf7d0,stroke:#166534,color:#000
    style S fill:#bbf7d0,stroke:#166534,color:#000
```

And this is how the files on your PC become a system that starts:

```mermaid
flowchart LR
    subgraph you["You write"]
        C["C programs"]
        O["kernel options"]
        M["GRUB menus"]
    end
    subgraph build["The build"]
        P["static programs"]
        V["vmlinuz"]
        R["initramfs and<br/>disk images"]
    end
    C -- gcc --> P --> R
    O -- make --> V
    R --> ISO[("ISO file")]
    V --> ISO
    M -- grub-mkrescue --> ISO
    ISO --> Q["QEMU or a USB stick"]
    Q -- install --> D[("hard disk")]
```

## Two ways to learn

There are two main ways: write it yourself, or read finished code. Both systems boot from an ISO, install themselves on a hard disk and keep your files.

| | [Tiny Linux](distros/tiny-linux/README.md) | [Mehmet Linux](distros/mehmet-linux/README.md) |
|---|---|---|
| **How you learn** | You **write** every file yourself with vim, following one guide | You **read** finished code in lessons, and run each step with `make` |
| **Size** | about 500 lines | about 4,000 lines |
| **Covers** | boot sector, kernel, `/init` and shell, GRUB ISO, installer, Makefile | the same, plus your own 64-bit bootloader, a graphical boot menu, power button, live USB and automatic tests |
| **Time** | about 2 hours | about 6 hours, over 5 lessons |
| **Start here** | [distros/tiny-linux/README.md](distros/tiny-linux/README.md) | [Lesson 0: setup](distros/mehmet-linux/docs/00-setup.md) |

**New here?** The quickest start is the [Mehmet OS step-by-step guide](distros/mehmet-os/README.md): build a finished small system, install it, then add your own program. It takes about 45 minutes.

![Linux by Hand: installed, started from its own disk, running commands, and switched off](distros/linux-by-hand/demo.gif)

**Do you prefer articles?** Read the series "Linux by Hand" on Medium: [Part 1, Become Process Number 1](https://medium.com/@rabbi.cse.sust.bd/linux-by-hand-part-1-become-process-number-1-51fb10449de3), [Part 2, A Prompt That Listens](https://medium.com/@rabbi.cse.sust.bd/linux-by-hand-part-2-a-prompt-that-listens-4c376f844b3a), [Part 3, Apps in Go, Rust and Python](https://medium.com/@rabbi.cse.sust.bd/linux-by-hand-part-3-apps-in-go-rust-and-python-027ca1cf3e35), [Part 4, Boot It from a USB Stick](https://medium.com/@rabbi.cse.sust.bd/linux-by-hand-part-4-boot-it-from-a-usb-stick-9ee5c93b2719), [Part 5, Install It on a Disk](https://medium.com/@rabbi.cse.sust.bd/linux-by-hand-part-5-install-it-on-a-disk-3f287aa491bd), [Part 6, Add a Splash Screen](https://medium.com/@rabbi.cse.sust.bd/linux-by-hand-part-6-add-a-splash-screen-dfe1b6f77200). No Medium access? The same articles are in the [wiki](https://github.com/rabbicse/mehmet-linux/wiki), and the finished code is in [distros/linux-by-hand](distros/linux-by-hand).

The finished system of the series is in [distros/linux-by-hand](distros/linux-by-hand/README.md).

**Not sure?** Start with Tiny Linux to build it once with your own hands. Then read the Mehmet Linux lessons for the details of each piece.

## The articles

"Linux by Hand" builds one small system in six parts. Click a picture to read that part.

<table>
<tr>
<td width="50%"><a href="https://medium.com/@rabbi.cse.sust.bd/linux-by-hand-part-1-become-process-number-1-51fb10449de3"><img src="articles/tiny-linux/banners/part-1.png" alt="Linux by Hand, Part 1"></a></td>
<td width="50%"><a href="https://medium.com/@rabbi.cse.sust.bd/linux-by-hand-part-2-a-prompt-that-listens-4c376f844b3a"><img src="articles/tiny-linux/banners/part-2.png" alt="Linux by Hand, Part 2"></a></td>
</tr>
<tr>
<td width="50%"><a href="https://medium.com/@rabbi.cse.sust.bd/linux-by-hand-part-3-apps-in-go-rust-and-python-027ca1cf3e35"><img src="articles/tiny-linux/banners/part-3.png" alt="Linux by Hand, Part 3"></a></td>
<td width="50%"><a href="https://medium.com/@rabbi.cse.sust.bd/linux-by-hand-part-4-boot-it-from-a-usb-stick-9ee5c93b2719"><img src="articles/tiny-linux/banners/part-4.png" alt="Linux by Hand, Part 4"></a></td>
</tr>
<tr>
<td width="50%"><a href="https://medium.com/@rabbi.cse.sust.bd/linux-by-hand-part-5-install-it-on-a-disk-3f287aa491bd"><img src="articles/tiny-linux/banners/part-5.png" alt="Linux by Hand, Part 5"></a></td>
<td width="50%"><a href="https://medium.com/@rabbi.cse.sust.bd/linux-by-hand-part-6-add-a-splash-screen-dfe1b6f77200"><img src="articles/tiny-linux/banners/part-6.png" alt="Linux by Hand, Part 6"></a></td>
</tr>
</table>

## How the folders are related

```mermaid
flowchart LR
    T["tiny-linux<br/>the guide"] -->|"follow it by hand"| O["mehmet-os<br/>the result"]
    T -->|"told as six articles"| H["linux-by-hand<br/>the article code"]
    T -->|"more detail"| M["mehmet-linux<br/>the full project"]
```

- [tiny-linux](distros/tiny-linux/README.md) is the **guide**.
- [mehmet-os](distros/mehmet-os/README.md) is the **result**: a system built with that guide. It has parts 1 to 7, 10 and 11: partitions like Ubuntu, a live splash screen, and a live system to try before you install. It has its own guide for beginners.
- [linux-by-hand](distros/linux-by-hand/README.md) is the **code of the articles**, as it is after Part 6.
- [mehmet-linux](distros/mehmet-linux/README.md) is the **full project**. Its lessons explain the same topics in more detail.

Did a part of the guide, and want to know more? Read the lesson next to it:

| Tiny Linux guide | Topic | Mehmet Linux lesson |
|---|---|---|
| [Part 1](distros/tiny-linux/README.md#part-1-tools-and-folders) | Tools | [Lesson 0](distros/mehmet-linux/docs/00-setup.md) |
| [Part 2](distros/tiny-linux/README.md#part-2-a-program-with-no-operating-system) | Boot sector | [Lesson 1](distros/mehmet-linux/docs/01-boot-sector.md) |
| not in the guide | Your own 64-bit bootloader | [Lesson 2](distros/mehmet-linux/docs/02-bootloader-64bit.md) |
| [Parts 3 to 6](distros/tiny-linux/README.md#part-3-build-the-linux-kernel) | Kernel, `/init`, ISO | [Lesson 3](distros/mehmet-linux/docs/03-linux-kernel.md) |
| [Part 7](distros/tiny-linux/README.md#part-7-install-it-on-a-hard-disk) | Install on a disk | [Lesson 4](distros/mehmet-linux/docs/04-install-disk.md) |
| [Part 10](distros/tiny-linux/docs/10-disk-like-ubuntu.md) | GPT, `/boot`, swap | only in the guide |
| [Part 11](distros/tiny-linux/docs/11-splash-screen.md) | Splash screen | [Lesson 4](distros/mehmet-linux/docs/04-install-disk.md) |

What is finished and what comes next: [TODO.md](TODO.md).

## Get it

```bash
git clone https://github.com/rabbicse/mehmet-linux.git
```

```bash
cd mehmet-linux
```

You need Ubuntu (or another Linux) on a 64-bit PC. Each guide lists the packages to install.

## Layout

```text
mehmet-linux/
├── README.md               this page
├── TODO.md                 what is finished and what comes next
├── articles/               a series of articles about Tiny Linux, with the pictures
└── distros/
    ├── tiny-linux/         build it yourself: one guide, every file by hand
    ├── mehmet-os/          the result: a system built with that guide
    ├── linux-by-hand/      the finished code of the six articles
    └── mehmet-linux/       the full project: 5 lessons, make targets, tests
        ├── docs/              lessons 0 to 4, glossary, design
        └── ...                bootloader, kernel config, C programs, GRUB menus
```

Each distribution keeps its downloads (the Linux source) and its generated files (`build/`) inside its own folder. Git ignores them.

## License

Educational material. Code: MIT (see [distros/mehmet-linux/LICENSE](distros/mehmet-linux/LICENSE)). The Linux kernel and GRUB are downloaded separately and keep their own GPL licenses.
