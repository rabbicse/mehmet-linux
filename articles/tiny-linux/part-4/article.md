# Linux by Hand, Part 4: Boot It from a USB Stick

### Add GRUB, pack everything into one ISO file, and carry your own Linux in your pocket.

![Your own Linux on a USB stick](images/01-cover.png)

*Your own Linux on a USB stick*

When you install Ubuntu, you download one file, write it to a USB stick, and start a computer from it.

**What is inside that file?** And why can a computer start from a stick, although it knows nothing about Linux?

Until now, our small Linux had an easy life. QEMU took our kernel and put it into memory. No real computer does that for you. Today, we remove this help. By the end of this part, you will have:

- a real **bootloader**, GRUB, the same one that Ubuntu uses
- **one ISO file** with your whole system in it
- a virtual PC that starts from a **virtual USB stick**
- your own Linux on a **real USB stick**, if you want

You need the folder `~/my-linux` from Part 3, and about 40 minutes. New here? Start with [Part 1](https://medium.com/@rabbi.cse.sust.bd/linux-by-hand-part-1-become-process-number-1-51fb10449de3).

**Is it safe?** Steps 1 to 5 only use files and virtual PCs. Step 6 writes to a real USB stick, and **that erases everything on the stick**. Step 6 is optional, and you will not miss anything for the next parts if you skip it.

## The problem: who loads the kernel?

In Part 1, you saw the four runners who start a computer: the BIOS, the bootloader, the kernel and init. We wrote init and compiled the kernel. But QEMU played the bootloader for us.

You also saw the problem of every bootloader. The BIOS loads only 512 bytes, and that is not enough for a program that can read files. So GRUB starts in two stages: a tiny first stage that loads a bigger second stage. The second stage can read files, shows a menu, and loads the kernel.

Now we use it. An **ISO file** is an exact copy of a CD. Ours will contain all four runners:

![What is inside our ISO file](images/02-inside-the-iso.png)

*What is inside our ISO file*

And it knows a trick. The first 512 bytes of the file are a **boot sector**, like the one you wrote in Part 1. A CD does not need one there, but a disk and a USB stick do. So the same file works as a CD, as a disk and as a USB stick. This is called a **hybrid** ISO, and the ISO of Ubuntu is one, too.

## What you build today

Stay in the same folder as before. If your terminal is new, type `cd ~/my-linux` first.

```
my-linux/
├── my.config            you add lines      (Step 2)
├── grub.cfg             you type this      (Step 3)
├── build.sh             you add lines      (Step 3)
├── iso/                 everything that goes into the ISO file
├── linux-by-hand.iso    your whole Linux in one file
└── ...                  the other files from Parts 1 to 3
```

The line above each box tells you what to do with it: **📄 New file** means create it, **➕ Add to the end** means add the text at the end of a file that you have, **▶️ Run in the terminal** is for your Ubuntu, and **⌨️ Type in Linux by Hand** is for the QEMU window.

## Step 1: Install the tools

**▶️ Run in the terminal:**

```
sudo apt install -y grub-pc-bin grub-common xorriso mtools
```

`grub-pc-bin` is GRUB for PCs with a BIOS. `xorriso` makes ISO files. This does not change how your own computer starts. The tools only create files.

## Step 2: Teach the kernel about USB

The keyboard of an old PC had its own round plug, and QEMU pretends to have one like that. Your real keyboard uses USB, and our kernel has never heard of USB. **Without this step, your Linux could start on a real PC, but it might not hear a single letter that you type.**

**➕ Add to the end of: `~/my-linux/my.config`**

```
# USB: the four kinds of USB ports, from old to new
CONFIG_USB_SUPPORT=y
CONFIG_USB=y
CONFIG_USB_UHCI_HCD=y
CONFIG_USB_OHCI_HCD=y
CONFIG_USB_EHCI_HCD=y
CONFIG_USB_XHCI_HCD=y
# USB keyboards
CONFIG_INPUT=y
CONFIG_HID_SUPPORT=y
CONFIG_HID=y
CONFIG_HID_GENERIC=y
CONFIG_USB_HID=y
```

The four names with `HCD` are the chips behind the USB ports. `XHCI` is for the blue USB 3 ports of today, and the other three are for older PCs. `HID` means **human interface device**. That is the official name for keyboards and mice.

**▶️ Run in the terminal:**

```
bash build-kernel.sh
```

My kernel has 1.5 MB now. Four kinds of USB ports and a keyboard cost about 100 KB.

**Do we need a driver to read the USB stick?** Surprisingly, no. GRUB reads the kernel and the `initramfs` from the stick, with the help of the BIOS. When our kernel starts, everything is already in memory.

## Step 3: Write the menu and pack the ISO

GRUB reads a text file to know what to show.

**📄 New file: `~/my-linux/grub.cfg`**

```
set timeout=5
set default=0

menuentry "Linux by Hand" {
    linux  /boot/vmlinuz quiet
    initrd /boot/initramfs.gz
}

menuentry "Linux by Hand (show the messages of the kernel)" {
    linux  /boot/vmlinuz
    initrd /boot/initramfs.gz
}
```

Look at the words `linux` and `initrd`. They do exactly what the options `-kernel` and `-initrd` of QEMU did for us until now. **This is the bootloader's whole job:** put two files into memory, and jump to the kernel.

The second entry starts the same system without `quiet`. If something goes wrong on a real PC, the messages tell you how far the kernel came.

Now let the build script pack the ISO, too.

**➕ Add to the end of: `~/my-linux/build.sh`**

```

echo "3. Making the ISO"
mkdir -p iso/boot/grub
cp vmlinuz initramfs.gz iso/boot/
cp grub.cfg iso/boot/grub/
grub-mkrescue -o linux-by-hand.iso iso 2> iso.log

echo "The ISO is ready: linux-by-hand.iso"
```

The folder `iso` looks exactly like the inside of the CD. The tool `grub-mkrescue` adds GRUB, writes the boot sector, and makes one file from all of it. It talks a lot, so we send its messages to `iso.log`. If the script stops at step 3, look there.

**▶️ Run in the terminal:**

```
bash build.sh
ls -lh linux-by-hand.iso
```

**Mine has 18 MB.** The bootloader, the kernel, a shell, and apps in four languages, all in one file.

**✅ New in your folder:** `grub.cfg`, `iso`, `iso.log` and `linux-by-hand.iso`.

## Step 4: Start it from a CD

Look at this command. The options `-kernel` and `-initrd` are gone. QEMU now gets only a CD, and it must start from it like a real PC.

**▶️ Run in the terminal:**

```
qemu-system-x86_64 -m 512M -cdrom linux-by-hand.iso
```

![GRUB shows your own menu](images/03-grub-menu.png)

*GRUB shows your own menu*

**That is your own boot menu.** Press Enter, or wait five seconds. Then your prompt from Part 2 appears.

**⌨️ Type in Linux by Hand:**

```
hello-go
poweroff
```

## Step 5: Start it from a virtual USB stick

Before you use a real stick, test it with a virtual one. This command builds a PC with a USB 3 port, a USB keyboard, and a USB stick with your ISO on it.

**▶️ Run in the terminal:**

```
qemu-system-x86_64 -m 512M -device qemu-xhci -device usb-kbd \
  -drive if=none,id=stick,format=raw,file=linux-by-hand.iso \
  -device usb-storage,drive=stick,bootindex=1
```

The `\` at the end of a line means that the command goes on in the next line.

**⌨️ Type in Linux by Hand:**

```
hello
ls /sys/bus/usb/devices
poweroff
```

![Started from a USB stick, and typed on a USB keyboard](images/04-usb.png)

*Started from a USB stick, and typed on a USB keyboard*

Every letter came through your new USB driver. The last command shows what the kernel found on the USB ports. In my list, `1-1` and `2-2` are the stick and the keyboard.

**You now have a live system**, like the "Try Ubuntu" mode. It runs completely from memory, and it writes nothing to any disk.

## Step 6 (optional): Use a real USB stick

I tested everything up to here in QEMU. Real PCs are all different, so this step is an experiment, and it may take more than one try. Here is what you need to know.

**Your PC must be able to start in the old BIOS way.** Our ISO does not support UEFI, the newer way. In the settings of many PCs, the option is called **Legacy**, **CSM** or **Legacy Boot**. You may also have to switch off **Secure Boot**. Many new PCs cannot do this any more. An older PC or laptop is the best choice for this experiment.

**Write the ISO to the stick.** Everything on the stick will be erased, so use an empty one, and check twice that you choose the right device:

- **On Ubuntu:** open the program **Disks**. Choose your USB stick on the left side, open the menu with the three dots, and choose **Restore Disk Image**. Then choose `linux-by-hand.iso`.
- **On Windows:** the free program **Rufus** can do it. Choose the ISO, and if it asks, choose the mode **DD Image**. Your files from WSL are in the Explorer under **Linux**.

Do not just copy the ISO file onto the stick. Then the stick has a file, but no boot sector, and the BIOS finds nothing to start.

**Start the PC from the stick.** Switch it on, and press the key for the boot menu. It is often F12, F11, F9 or Esc. Choose the USB stick.

If you see your prompt on a real screen, try something nice: **pull out the stick.** The system should keep running, because everything is in memory. Then type `poweroff`.

**Do not worry about your hard disk.** This kernel has no drivers for disks yet, so it cannot even see it.

To use the stick for normal files again, format it with the same program.

## If something goes wrong

- **`grub-mkrescue: command not found`:** do Step 1 again.
- **The script stops at "3. Making the ISO":** look into `iso.log`. If it says something about `mformat`, install `mtools`.
- **QEMU says `Could not read from CDROM`, or finds nothing to boot:** GRUB for the BIOS is missing. Install `grub-pc-bin`, and run `bash build.sh` again.
- **The real PC does not show the stick in its boot menu:** switch on Legacy or CSM, and write the ISO again in the DD mode.
- **The menu appears, but then the screen stays black:** choose the second menu entry, and look at the last message.
- **The prompt is there, but the keyboard is dead:** try another USB port, best directly at the PC and without a hub.

## Four things to remember

- The bootloader's job is small and important: put the kernel and the first files into memory, and start the kernel.
- An ISO file is a copy of a CD. A hybrid ISO also has a boot sector, so it works on a USB stick.
- A live system runs from memory. It does not need a disk, and it forgets everything when you switch it off.
- **The kernel only knows the hardware that you teach it.** On a real PC, a missing driver looks like a broken keyboard.

## Your turn: change the menu

Write your own name into `grub.cfg`, build again, and start it. If you are brave enough for a real PC, **tell me in the comments** which one it was, and how far it came. Even "black screen after the menu" helps other readers.

## What comes next in this series

**Keep your `~/my-linux` folder.** Our Linux still forgets everything when you switch it off. Next time, we fix that.

- **Part 5: Install it on a disk.** You will write your own installer. It creates a modern partition table, like on Ubuntu, installs GRUB, and copies your system. After that, your files stay.
- **Part 6: Add a splash screen,** like Ubuntu.

Cannot wait? The complete guide and all the code are free on GitHub: https://github.com/rabbicse/mehmet-linux

## 📚 The whole series

- [Part 1: Become Process Number 1](https://medium.com/@rabbi.cse.sust.bd/linux-by-hand-part-1-become-process-number-1-51fb10449de3)
- [Part 2: A Prompt That Listens](https://medium.com/@rabbi.cse.sust.bd/linux-by-hand-part-2-a-prompt-that-listens-4c376f844b3a)
- [Part 3: Apps in Go, Rust and Python](https://medium.com/@rabbi.cse.sust.bd/linux-by-hand-part-3-apps-in-go-rust-and-python-027ca1cf3e35)
- Part 4: Boot It from a USB Stick (you are here)
- [Part 5: Install It on a Disk](https://medium.com/@rabbi.cse.sust.bd/linux-by-hand-part-5-install-it-on-a-disk-3f287aa491bd)
- [Part 6: Add a Splash Screen](https://medium.com/@rabbi.cse.sust.bd/linux-by-hand-part-6-add-a-splash-screen-dfe1b6f77200)

## 🙌 Thanks for Reading!

This article is part of the **"Linux by Hand"** series, where we build a small, complete Linux system from scratch: from the first 512 bytes to a system that installs itself on a disk.

If you enjoyed this article, **follow me** to get Part 5, and for more content on software architecture, AI, Machine Learning, Python, Java, .NET, Golang, DevOps and CI/CD, Linux, cloud-native development and event-driven systems.

Your 👏 claps, comments, and shares help keep this knowledge flowing to the community!

## 📌 Let's Connect

💼 [LinkedIn](https://www.linkedin.com/in/mehedicse/)

💻 [GitHub](https://github.com/rabbicse)

📰 Newsletter — Stay updated with fresh content & insights

🎥 [YouTube](https://www.youtube.com/@TechWithMehediHasan) — Tutorials & architecture deep dives

💬 **Have feedback, questions, or topic suggestions?** Drop a comment — I'd love to hear from you.

🚀 **Let's keep building, one small program at a time!**
