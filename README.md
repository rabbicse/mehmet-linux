# Mehmet Linux

**Learn how a computer boots, from the first CPU instruction to a running 64-bit Linux system, by building every piece yourself.**

Everything runs in the **QEMU** emulator, so your own computer's disks and bootloader are never touched.

## Two ways to learn

This repository holds two small Linux distributions. Both boot from an ISO, show a `mehmet#` prompt, install themselves on a hard disk and keep your files.

| | [Tiny Linux](distros/tiny-linux/README.md) | [Mehmet Linux](distros/mehmet-linux/README.md) |
|---|---|---|
| **How you learn** | You **write** every file yourself with vim, following one guide | You **read** finished code in lessons, and run each step with `make` |
| **Size** | about 500 lines | about 4,000 lines |
| **Covers** | boot sector, kernel, `/init` and shell, GRUB ISO, installer, Makefile | the same, plus your own 64-bit bootloader, a graphical boot menu, power button, live USB and automatic tests |
| **Time** | about 2 hours | about 6 hours, over 5 lessons |
| **Start here** | [distros/tiny-linux/README.md](distros/tiny-linux/README.md) | [Lesson 0: setup](distros/mehmet-linux/docs/00-setup.md) |

**Not sure?** Start with Tiny Linux to build it once with your own hands. Then read the Mehmet Linux lessons for the details of each piece.

```mermaid
flowchart LR
    B["BIOS"] --> G["GRUB"] --> K["Linux kernel"] --> I["/init<br/>(your program)"] --> P["mehmet# prompt"]
    P -->|"install vda"| D[("hard disk")]
    D -->|"next boot"| B
```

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
└── distros/
    ├── tiny-linux/         build it yourself: one guide, every file by hand
    └── mehmet-linux/       the full project: 5 lessons, make targets, tests
        ├── docs/              lessons 0 to 4, glossary, design
        └── ...                bootloader, kernel config, C programs, GRUB menus
```

Each distribution keeps its downloads (the Linux source) and its generated files (`build/`) inside its own folder. Git ignores them.

## License

Educational material. Code: MIT (see [distros/mehmet-linux/LICENSE](distros/mehmet-linux/LICENSE)). The Linux kernel and GRUB are downloaded separately and keep their own GPL licenses.
